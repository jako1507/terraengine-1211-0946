#pragma once
#include <vector>
#include <utility>
#include "core/JobSystem.h"
#include "ecs/ECS.h"
#include "physics/Collider.h"
#include "physics/RigidBody.h"
#include "physics/Raycast.h"

namespace terra {
struct Body {
    Entity entity = kInvalidEntity;
    int index = 0;
    Vec3 pos{0, 0, 0}, vel{0, 0, 0}, omega{0, 0, 0}, force{0, 0, 0};
    Quat rot{};
    Mat3 invI = Mat3::zero();
    Vec3 half{0.5f, 0.5f, 0.5f};
    AABB bounds;
    float invMass = 0.0f, radius = 0.5f;
    float restitution = 0.3f, friction = 0.5f, linDamp = 0.02f, angDamp = 0.06f;
    uint8_t shape = 0, useGravity = 1, isStatic = 0, pad = 0;
};

struct Contact {
    int a = 0, b = 0;
    Vec3 n{0, 1, 0}, point{0, 0, 0}, rA{0, 0, 0}, rB{0, 0, 0};
    float depth = 0.0f, jn = 0.0f, jt = 0.0f, massN = 0.0f, bias = 0.0f, mu = 0.5f;
};

class PhysicsWorld {
public:
    void init(Registry* reg, JobSystem* jobs);
    void setGravity(Vec3 g) { gravity_ = g; }
    void setIterations(int n) { iterations_ = n < 1 ? 1 : n; }
    void step(float dt);
    void syncFromECS();
    void syncToECS();
    bool raycast(const Ray& r, RaycastHit& out, float maxDist = 1e6f);
    void applyImpulse(Entity e, Vec3 impulse, Vec3 worldPoint);
    size_t bodyCount() const { return bodies_.size(); }
    size_t contactCount() const { return contacts_.size(); }
    std::vector<Body>& bodies() { return bodies_; }
private:
    void integrateForces(float dt);
    void broadPhase();
    void narrowPhase();
    void prestep(float dt);
    void solve();
    void integratePositions(float dt);

    Registry* reg_ = nullptr;
    JobSystem* jobs_ = nullptr;
    Vec3 gravity_{0, -9.81f, 0};
    std::vector<Body> bodies_;
    std::vector<int> order_;
    std::vector<std::pair<int, int>> pairs_;
    std::vector<std::vector<Contact>> buckets_;
    std::vector<Contact> contacts_;
    int iterations_ = 8;
    int grain_ = 32;
};
}
