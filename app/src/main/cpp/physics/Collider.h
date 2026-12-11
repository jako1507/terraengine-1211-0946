#pragma once
#include <cstdint>
#include "math/TerraMath.h"

namespace terra {
enum class ShapeType : uint8_t { Sphere = 0, Box = 1 };

struct AABB {
    Vec3 mn{1e30f, 1e30f, 1e30f};
    Vec3 mx{-1e30f, -1e30f, -1e30f};
    AABB() = default;
    AABB(Vec3 a, Vec3 b) : mn(a), mx(b) {}
    static AABB centerHalf(Vec3 c, Vec3 h) { return AABB(c - h, c + h); }
    Vec3 center() const { return (mn + mx) * 0.5f; }
    Vec3 half() const { return (mx - mn) * 0.5f; }
    void expand(Vec3 p) { mn = math::vmin(mn, p); mx = math::vmax(mx, p); }
    void expand(const AABB& o) { mn = math::vmin(mn, o.mn); mx = math::vmax(mx, o.mx); }
    bool overlaps(const AABB& o) const {
        return mn.x <= o.mx.x && mx.x >= o.mn.x &&
               mn.y <= o.mx.y && mx.y >= o.mn.y &&
               mn.z <= o.mx.z && mx.z >= o.mn.z;
    }
    bool contains(Vec3 p) const {
        return p.x >= mn.x && p.x <= mx.x && p.y >= mn.y && p.y <= mx.y && p.z >= mn.z && p.z <= mx.z;
    }
};

struct SphereCollider {
    float radius = 0.5f;
    AABB bounds(Vec3 c) const { return AABB::centerHalf(c, Vec3(radius)); }
};

struct OBB {
    Vec3 center{0, 0, 0};
    Vec3 half{0.5f, 0.5f, 0.5f};
    Quat rot{};
    Vec3 axis(int i) const {
        Vec3 u(i == 0 ? 1.0f : 0.0f, i == 1 ? 1.0f : 0.0f, i == 2 ? 1.0f : 0.0f);
        return rotate(rot, u);
    }
    Vec3 support(Vec3 dir) const { return math::obbSupport(center, rot, half, dir); }
    AABB bounds() const {
        Vec3 e = math::vabs(axis(0)) * half.x + math::vabs(axis(1)) * half.y + math::vabs(axis(2)) * half.z;
        return AABB::centerHalf(center, e);
    }
};

struct Collider {
    ShapeType type = ShapeType::Sphere;
    float radius = 0.5f;
    Vec3 half{0.5f, 0.5f, 0.5f};
    Vec3 offset{0, 0, 0};
};
}
