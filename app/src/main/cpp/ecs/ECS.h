#pragma once
#include <cstdint>
#include <atomic>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>
#include "math/TerraMath.h"

namespace terra {
using Entity = uint32_t;
constexpr Entity kInvalidEntity = 0xFFFFFFFFu;
constexpr uint32_t kEntityIndexBits = 20;
constexpr uint32_t kEntityIndexMask = (1u << kEntityIndexBits) - 1u;

namespace detail {
inline uint32_t nextTypeId() { static std::atomic<uint32_t> c{0}; return c.fetch_add(1); }
template <class T> uint32_t typeId() { static const uint32_t id = nextTypeId(); return id; }
struct IPool {
    virtual ~IPool() = default;
    virtual void erase(Entity e) = 0;
    virtual bool has(Entity e) const = 0;
    virtual size_t size() const = 0;
};
}

template <class T> struct Pool final : detail::IPool {
    std::vector<T> data;
    std::vector<Entity> owner;
    std::vector<int32_t> sparse;
    int32_t pos(Entity e) const {
        uint32_t i = e & kEntityIndexMask;
        return i < sparse.size() ? sparse[i] : -1;
    }
    bool has(Entity e) const override { return pos(e) >= 0; }
    size_t size() const override { return data.size(); }
    void erase(Entity e) override {
        int32_t p = pos(e);
        if (p < 0) return;
        size_t last = data.size() - 1;
        if (static_cast<size_t>(p) != last) {
            data[p] = std::move(data[last]);
            owner[p] = owner[last];
            sparse[owner[p] & kEntityIndexMask] = p;
        }
        data.pop_back();
        owner.pop_back();
        sparse[e & kEntityIndexMask] = -1;
    }
    T& add(Entity e, const T& v) {
        uint32_t i = e & kEntityIndexMask;
        if (i >= sparse.size()) sparse.resize(i + 1, -1);
        int32_t p = sparse[i];
        if (p >= 0) { data[p] = v; return data[p]; }
        sparse[i] = static_cast<int32_t>(data.size());
        data.push_back(v);
        owner.push_back(e);
        return data.back();
    }
    T* get(Entity e) { int32_t p = pos(e); return p >= 0 ? &data[p] : nullptr; }
};

class Registry {
public:
    Entity create() {
        uint32_t idx;
        if (!free_.empty()) { idx = free_.back(); free_.pop_back(); }
        else {
            idx = static_cast<uint32_t>(gen_.size());
            gen_.push_back(1);
            alive_.push_back(0);
        }
        alive_[idx] = 1;
        ++aliveCount_;
        return (gen_[idx] << kEntityIndexBits) | idx;
    }
    bool valid(Entity e) const {
        if (e == kInvalidEntity) return false;
        uint32_t i = e & kEntityIndexMask;
        return i < gen_.size() && alive_[i] && gen_[i] == (e >> kEntityIndexBits);
    }
    void destroy(Entity e) {
        if (!valid(e)) return;
        uint32_t i = e & kEntityIndexMask;
        for (auto& kv : pools_) kv.second->erase(e);
        alive_[i] = 0;
        ++gen_[i];
        if (gen_[i] >= (1u << (32 - kEntityIndexBits))) gen_[i] = 1;
        free_.push_back(i);
        --aliveCount_;
    }
    size_t alive() const { return aliveCount_; }

    template <class T> Pool<T>* tryPool() {
        auto it = pools_.find(detail::typeId<T>());
        return it == pools_.end() ? nullptr : static_cast<Pool<T>*>(it->second.get());
    }
    template <class T> Pool<T>& pool() {
        uint32_t id = detail::typeId<T>();
        auto it = pools_.find(id);
        if (it == pools_.end()) {
            auto p = std::make_unique<Pool<T>>();
            Pool<T>* raw = p.get();
            pools_.emplace(id, std::move(p));
            return *raw;
        }
        return *static_cast<Pool<T>*>(it->second.get());
    }
    template <class T> T& add(Entity e, const T& value = T{}) { return pool<T>().add(e, value); }
    template <class T> T* get(Entity e) { Pool<T>* p = tryPool<T>(); return p ? p->get(e) : nullptr; }
    template <class T> bool has(Entity e) { Pool<T>* p = tryPool<T>(); return p && p->has(e); }
    template <class T> void remove(Entity e) { Pool<T>* p = tryPool<T>(); if (p) p->erase(e); }
    template <class T> size_t count() { Pool<T>* p = tryPool<T>(); return p ? p->data.size() : 0; }
    template <class T, class F> void each(F&& f) {
        Pool<T>* p = tryPool<T>();
        if (!p) return;
        for (size_t i = 0; i < p->data.size(); ++i) f(p->owner[i], p->data[i]);
    }
    template <class A, class B, class F> void view(F&& f) {
        Pool<A>* pa = tryPool<A>();
        if (!pa) return;
        for (size_t i = 0; i < pa->data.size(); ++i) {
            Entity e = pa->owner[i];
            B* b = get<B>(e);
            if (b) f(e, pa->data[i], *b);
        }
    }
private:
    std::unordered_map<uint32_t, std::unique_ptr<detail::IPool>> pools_;
    std::vector<uint32_t> gen_;
    std::vector<uint8_t> alive_;
    std::vector<uint32_t> free_;
    size_t aliveCount_ = 0;
};

struct Transform {
    Vec3 position{0, 0, 0};
    Quat rotation{};
    Vec3 scale{1, 1, 1};
};
}
