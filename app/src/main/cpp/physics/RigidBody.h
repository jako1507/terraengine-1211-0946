#pragma once
#include "math/TerraMath.h"

namespace terra {
struct RigidBody {
    float mass = 1.0f;
    float invMass = 1.0f;
    Vec3 velocity{0, 0, 0};
    Vec3 acceleration{0, 0, 0};
    Vec3 force{0, 0, 0};
    Vec3 angularVelocity{0, 0, 0};
    Vec3 localInvInertia{1.0f, 1.0f, 1.0f};
    float restitution = 0.3f;
    float friction = 0.5f;
    float linearDamping = 0.02f;
    float angularDamping = 0.06f;
    bool useGravity = true;
    bool isStatic = false;

    void setMass(float m) {
        mass = m;
        invMass = m > 1e-6f ? 1.0f / m : 0.0f;
        if (invMass == 0.0f) isStatic = true;
    }
    void addForce(Vec3 f) { force += f; }
    void addImpulse(Vec3 j) { if (invMass > 0.0f) velocity += j * invMass; }
    void addImpulseAt(Vec3 j, Vec3 worldPoint, Vec3 center) {
        addImpulse(j);
        if (invMass > 0.0f) angularVelocity += cross(worldPoint - center, j) * (invMass * 0.5f);
    }
};
}
