#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <utility>
#include "core/Logger.h"

namespace terra {
class LinearAllocator {
public:
    explicit LinearAllocator(size_t capacity = 8u * 1024u * 1024u) : cap_(capacity), used_(0) {
        size_t bytes = ((capacity + 15u) / 16u) * 16u;
        void* p = nullptr;
        if (posix_memalign(&p, 64, bytes) != 0) p = nullptr;
        base_ = static_cast<uint8_t*>(p);
        if (!base_) { cap_ = 0; LOGE("LinearAllocator: %zu bayt ajratib bo'lmadi", bytes); }
    }
    ~LinearAllocator() { std::free(base_); }
    LinearAllocator(const LinearAllocator&) = delete;
    LinearAllocator& operator=(const LinearAllocator&) = delete;

    void* allocate(size_t size, size_t align = 16) {
        if (!base_ || size == 0) return nullptr;
        uintptr_t cur = reinterpret_cast<uintptr_t>(base_ + used_);
        uintptr_t aligned = (cur + (align - 1)) & ~static_cast<uintptr_t>(align - 1);
        size_t off = static_cast<size_t>(aligned - reinterpret_cast<uintptr_t>(base_));
        if (off + size > cap_) { LOGE("LinearAllocator to'ldi: %zu/%zu", off + size, cap_); return nullptr; }
        used_ = off + size;
        return reinterpret_cast<void*>(aligned);
    }
    template <class T, class... A> T* create(A&&... a) {
        void* m = allocate(sizeof(T), alignof(T));
        return m ? new (m) T(std::forward<A>(a)...) : nullptr;
    }
    template <class T> T* array(size_t n) {
        return static_cast<T*>(allocate(sizeof(T) * n, alignof(T)));
    }
    size_t mark() const { return used_; }
    void rewind(size_t m) { if (m <= used_) used_ = m; }
    void reset() { used_ = 0; }
    size_t used() const { return used_; }
    size_t capacity() const { return cap_; }
private:
    uint8_t* base_ = nullptr;
    size_t cap_, used_;
};

struct FrameScope {
    LinearAllocator& a;
    size_t m;
    explicit FrameScope(LinearAllocator& al) : a(al), m(al.mark()) {}
    ~FrameScope() { a.rewind(m); }
};
}
