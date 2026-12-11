#pragma once
#include "math/TerraMath.h"
#include "physics/Collider.h"
#include "ecs/ECS.h"

namespace terra {
struct Ray {
    Vec3 origin{0, 0, 0};
    Vec3 dir{0, 0, -1};
    Vec3 pointAt(float t) const { return origin + dir * t; }
};

struct RaycastHit {
    bool hit = false;
    Entity entity = kInvalidEntity;
    float distance = 0.0f;
    Vec3 point{0, 0, 0};
    Vec3 normal{0, 1, 0};
};

inline bool raySphere(const Ray& r, Vec3 c, float radius, float& tOut, Vec3& nOut) {
    Vec3 oc = r.origin - c;
    float b = dot(oc, r.dir);
    float cc = dot(oc, oc) - radius * radius;
    float disc = b * b - cc;
    if (disc < 0.0f) return false;
    float s = std::sqrt(disc);
    float t = -b - s;
    if (t < 0.0f) t = -b + s;
    if (t < 0.0f) return false;
    tOut = t;
    nOut = normalize(r.pointAt(t) - c);
    return true;
}

inline bool rayAABB(const Ray& r, const AABB& b, float& tOut, Vec3& nOut) {
    float tmin = 0.0f, tmax = 1e30f;
    int axis = 0;
    float sign = -1.0f;
    for (int i = 0; i < 3; ++i) {
        float o = r.origin[i], d = r.dir[i];
        if (std::fabs(d) < 1e-8f) {
            if (o < b.mn[i] || o > b.mx[i]) return false;
            continue;
        }
        float inv = 1.0f / d;
        float t1 = (b.mn[i] - o) * inv;
        float t2 = (b.mx[i] - o) * inv;
        float s = -1.0f;
        if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; s = 1.0f; }
        if (t1 > tmin) { tmin = t1; axis = i; sign = s; }
        if (t2 < tmax) tmax = t2;
        if (tmin > tmax) return false;
    }
    tOut = tmin;
    nOut = Vec3(axis == 0 ? sign : 0.0f, axis == 1 ? sign : 0.0f, axis == 2 ? sign : 0.0f);
    return true;
}

inline bool rayOBB(const Ray& r, const OBB& box, float& tOut, Vec3& nOut) {
    Quat inv = conjugate(box.rot);
    Ray local;
    local.origin = rotate(inv, r.origin - box.center);
    local.dir = rotate(inv, r.dir);
    AABB lb = AABB::centerHalf(Vec3(0, 0, 0), box.half);
    float t; Vec3 n;
    if (!rayAABB(local, lb, t, n)) return false;
    tOut = t;
    nOut = rotate(box.rot, n);
    return true;
}

inline Ray screenRay(float px, float py, float screenW, float screenH, const Mat4& invViewProj) {
    float ndcX = (2.0f * px) / screenW - 1.0f;
    float ndcY = 1.0f - (2.0f * py) / screenH;
    Vec3 p0 = transformPoint(invViewProj, Vec3(ndcX, ndcY, -1.0f));
    Vec3 p1 = transformPoint(invViewProj, Vec3(ndcX, ndcY, 1.0f));
    Ray r;
    r.origin = p0;
    r.dir = normalize(p1 - p0);
    return r;
}
}
