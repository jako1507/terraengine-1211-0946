#include "physics/PhysicsWorld.h"
#include "core/Logger.h"
#include <algorithm>
#include <cmath>

namespace terra {
static void applyBodyImpulse(Body& b, Vec3 j, Vec3 r) {
    if (b.invMass <= 0.0f) return;
    b.vel += j * b.invMass;
    b.omega += b.invI * cross(r, j);
}

static bool sphereSphere(const Body& A, const Body& B, Contact& c) {
    Vec3 d = B.pos - A.pos;
    float r = A.radius + B.radius;
    float d2 = lengthSq(d);
    if (d2 >= r * r) return false;
    float dist = std::sqrt(d2);
    Vec3 n = dist > 1e-6f ? d * (1.0f / dist) : Vec3(0, 1, 0);
    c.a = A.index; c.b = B.index;
    c.n = n;
    c.depth = r - dist;
    c.point = A.pos + n * (A.radius - c.depth * 0.5f);
    return true;
}

static bool sphereOBB(const Body& S, const Body& X, Contact& c, bool flipped) {
    Vec3 local = rotate(conjugate(X.rot), S.pos - X.pos);
    Vec3 cl(clampf(local.x, -X.half.x, X.half.x),
            clampf(local.y, -X.half.y, X.half.y),
            clampf(local.z, -X.half.z, X.half.z));
    Vec3 diff = local - cl;
    float d2 = lengthSq(diff);
    Vec3 nLocal;
    float depth;
    if (d2 > 1e-12f) {
        float dist = std::sqrt(d2);
        if (dist >= S.radius) return false;
        nLocal = diff * (1.0f / dist);
        depth = S.radius - dist;
    } else {
        float px = X.half.x - std::fabs(local.x);
        float py = X.half.y - std::fabs(local.y);
        float pz = X.half.z - std::fabs(local.z);
        if (px <= py && px <= pz) { nLocal = Vec3(local.x >= 0 ? 1.0f : -1.0f, 0, 0); depth = px + S.radius; }
        else if (py <= pz) { nLocal = Vec3(0, local.y >= 0 ? 1.0f : -1.0f, 0); depth = py + S.radius; }
        else { nLocal = Vec3(0, 0, local.z >= 0 ? 1.0f : -1.0f); depth = pz + S.radius; }
        cl = local;
    }
    Vec3 nWorld = rotate(X.rot, nLocal);
    c.a = flipped ? X.index : S.index;
    c.b = flipped ? S.index : X.index;
    c.n = flipped ? nWorld : -nWorld;
    c.depth = depth;
    c.point = X.pos + rotate(X.rot, cl);
    return true;
}

static bool boxBox(const Body& A, const Body& B, std::vector<Contact>& out) {
    Vec3 aA[3] = {rotate(A.rot, Vec3(1, 0, 0)), rotate(A.rot, Vec3(0, 1, 0)), rotate(A.rot, Vec3(0, 0, 1))};
    Vec3 aB[3] = {rotate(B.rot, Vec3(1, 0, 0)), rotate(B.rot, Vec3(0, 1, 0)), rotate(B.rot, Vec3(0, 0, 1))};
    float ha[3] = {A.half.x, A.half.y, A.half.z};
    float hb[3] = {B.half.x, B.half.y, B.half.z};
    Vec3 t = B.pos - A.pos;
    float best = 1e30f;
    Vec3 bestN(0, 1, 0);
    auto test = [&](Vec3 L) -> bool {
        float l2 = lengthSq(L);
        if (l2 < 1e-8f) return true;
        L = L * (1.0f / std::sqrt(l2));
        float ra = std::fabs(dot(aA[0], L)) * ha[0] + std::fabs(dot(aA[1], L)) * ha[1] + std::fabs(dot(aA[2], L)) * ha[2];
        float rb = std::fabs(dot(aB[0], L)) * hb[0] + std::fabs(dot(aB[1], L)) * hb[1] + std::fabs(dot(aB[2], L)) * hb[2];
        float dl = dot(t, L);
        float ov = ra + rb - std::fabs(dl);
        if (ov <= 0.0f) return false;
        if (ov < best) { best = ov; bestN = dl < 0.0f ? -L : L; }
        return true;
    };
    for (int i = 0; i < 3; ++i) if (!test(aA[i])) return false;
    for (int i = 0; i < 3; ++i) if (!test(aB[i])) return false;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            if (!test(cross(aA[i], aB[j]))) return false;

    Vec3 n = bestN;
    Vec3 supA = math::obbSupport(A.pos, A.rot, A.half, n);
    Vec3 supB = math::obbSupport(B.pos, B.rot, B.half, -n);
    Vec3 pts[8];
    float deps[8];
    int np = 0;
    auto gather = [&](const Body& X, const Body& Y, bool xIsA) {
        Quat inv = conjugate(Y.rot);
        for (int s = 0; s < 8 && np < 8; ++s) {
            Vec3 lv((s & 1) ? X.half.x : -X.half.x, (s & 2) ? X.half.y : -X.half.y, (s & 4) ? X.half.z : -X.half.z);
            Vec3 w = X.pos + rotate(X.rot, lv);
            Vec3 ly = rotate(inv, w - Y.pos);
            if (std::fabs(ly.x) <= Y.half.x + 1e-3f && std::fabs(ly.y) <= Y.half.y + 1e-3f && std::fabs(ly.z) <= Y.half.z + 1e-3f) {
                float dep = xIsA ? dot(supB - w, n) : dot(supA - w, n);
                if (dep > 0.0f) { pts[np] = w; deps[np] = std::min(dep, best); ++np; }
            }
        }
    };
    gather(A, B, true);
    gather(B, A, false);
    if (np == 0) {
        Contact c;
        c.a = A.index; c.b = B.index; c.n = n;
        c.point = (supA + supB) * 0.5f;
        c.depth = best;
        out.push_back(c);
        return true;
    }
    for (int i = 1; i < np; ++i) {
        Vec3 p = pts[i]; float d = deps[i];
        int j = i - 1;
        while (j >= 0 && deps[j] < d) { deps[j + 1] = deps[j]; pts[j + 1] = pts[j]; --j; }
        deps[j + 1] = d; pts[j + 1] = p;
    }
    int count = np < 4 ? np : 4;
    for (int i = 0; i < count; ++i) {
        Contact c;
        c.a = A.index; c.b = B.index; c.n = n;
        c.point = pts[i];
        c.depth = deps[i];
        out.push_back(c);
    }
    return true;
}

void PhysicsWorld::init(Registry* reg, JobSystem* jobs) {
    reg_ = reg;
    jobs_ = jobs;
    reg_->pool<Transform>();
    reg_->pool<RigidBody>();
    reg_->pool<Collider>();
    bodies_.reserve(1024);
    contacts_.reserve(4096);
    LOGI("PhysicsWorld tayyor (iteratsiya=%d, grain=%d)", iterations_, grain_);
}

void PhysicsWorld::syncFromECS() {
    bodies_.clear();
    Pool<RigidBody>* rp = reg_->tryPool<RigidBody>();
    if (!rp) return;
    int n = static_cast<int>(rp->data.size());
    bodies_.resize(n);
    jobs_->parallelFor(n, grain_, [&](int b, int e) {
        for (int i = b; i < e; ++i) {
            Entity en = rp->owner[i];
            RigidBody& rb = rp->data[i];
            Transform* tr = reg_->get<Transform>(en);
            Collider* co = reg_->get<Collider>(en);
            Body& d = bodies_[i];
            d.entity = en;
            d.index = i;
            d.pos = tr ? tr->position + rotate(tr->rotation, co ? co->offset : Vec3(0, 0, 0)) : Vec3(0, 0, 0);
            d.rot = tr ? tr->rotation : Quat();
            d.vel = rb.velocity;
            d.omega = rb.angularVelocity;
            d.force = rb.force + rb.acceleration * rb.mass;
            d.invMass = rb.isStatic ? 0.0f : rb.invMass;
            d.isStatic = (rb.isStatic || d.invMass <= 0.0f) ? 1 : 0;
            d.useGravity = rb.useGravity ? 1 : 0;
            d.restitution = rb.restitution;
            d.friction = rb.friction;
            d.linDamp = rb.linearDamping;
            d.angDamp = rb.angularDamping;
            d.shape = co ? static_cast<uint8_t>(co->type) : 0;
            d.radius = co ? co->radius : 0.5f;
            d.half = co ? co->half : Vec3(0.5f);
            float m = d.invMass > 0.0f ? 1.0f / d.invMass : 0.0f;
            Vec3 li(0, 0, 0);
            if (m > 0.0f) {
                if (d.shape == 0) {
                    float I = 0.4f * m * d.radius * d.radius;
                    li = Vec3(I > 1e-8f ? 1.0f / I : 0.0f);
                } else {
                    float ix = m / 3.0f * (d.half.y * d.half.y + d.half.z * d.half.z);
                    float iy = m / 3.0f * (d.half.x * d.half.x + d.half.z * d.half.z);
                    float iz = m / 3.0f * (d.half.x * d.half.x + d.half.y * d.half.y);
                    li = Vec3(ix > 1e-8f ? 1.0f / ix : 0.0f, iy > 1e-8f ? 1.0f / iy : 0.0f, iz > 1e-8f ? 1.0f / iz : 0.0f);
                }
            }
            Mat3 R = math::toMat3(d.rot);
            d.invI = R * Mat3::diag(li.x, li.y, li.z) * transpose(R);
            if (d.shape == 0) {
                d.bounds = AABB::centerHalf(d.pos, Vec3(d.radius));
            } else {
                Vec3 e0 = math::vabs(rotate(d.rot, Vec3(1, 0, 0))) * d.half.x;
                Vec3 e1 = math::vabs(rotate(d.rot, Vec3(0, 1, 0))) * d.half.y;
                Vec3 e2 = math::vabs(rotate(d.rot, Vec3(0, 0, 1))) * d.half.z;
                d.bounds = AABB::centerHalf(d.pos, e0 + e1 + e2);
            }
        }
    });
}

void PhysicsWorld::integrateForces(float dt) {
    int n = static_cast<int>(bodies_.size());
    jobs_->parallelFor(n, grain_, [&](int b, int e) {
        for (int i = b; i < e; ++i) {
            Body& d = bodies_[i];
            if (d.isStatic) continue;
            Vec3 a = d.force * d.invMass;
            if (d.useGravity) a += gravity_;
            d.vel += a * dt;
            d.vel *= 1.0f / (1.0f + d.linDamp * dt);
            d.omega *= 1.0f / (1.0f + d.angDamp * dt);
            float sp = length(d.vel);
            if (sp > 200.0f) d.vel *= 200.0f / sp;
            float sw = length(d.omega);
            if (sw > 60.0f) d.omega *= 60.0f / sw;
            d.force = Vec3(0, 0, 0);
        }
    });
}

void PhysicsWorld::broadPhase() {
    pairs_.clear();
    int n = static_cast<int>(bodies_.size());
    order_.resize(n);
    for (int i = 0; i < n; ++i) order_[i] = i;
    std::sort(order_.begin(), order_.end(), [&](int a, int b) { return bodies_[a].bounds.mn.x < bodies_[b].bounds.mn.x; });
    for (int i = 0; i < n; ++i) {
        int ai = order_[i];
        const Body& A = bodies_[ai];
        float maxX = A.bounds.mx.x;
        for (int j = i + 1; j < n; ++j) {
            int bi = order_[j];
            const Body& B = bodies_[bi];
            if (B.bounds.mn.x > maxX) break;
            if (A.isStatic && B.isStatic) continue;
            if (A.bounds.mn.y > B.bounds.mx.y || A.bounds.mx.y < B.bounds.mn.y) continue;
            if (A.bounds.mn.z > B.bounds.mx.z || A.bounds.mx.z < B.bounds.mn.z) continue;
            pairs_.emplace_back(ai, bi);
        }
    }
}

void PhysicsWorld::narrowPhase() {
    contacts_.clear();
    int np = static_cast<int>(pairs_.size());
    if (np == 0) return;
    int grain = 64;
    int tasks = (np + grain - 1) / grain;
    buckets_.clear();
    buckets_.resize(tasks);
    jobs_->parallelFor(np, grain, [&](int b, int e) {
        std::vector<Contact>& out = buckets_[b / grain];
        for (int i = b; i < e; ++i) {
            const Body& A = bodies_[pairs_[i].first];
            const Body& B = bodies_[pairs_[i].second];
            Contact c;
            if (A.shape == 0 && B.shape == 0) {
                if (sphereSphere(A, B, c)) out.push_back(c);
            } else if (A.shape == 0 && B.shape == 1) {
                if (sphereOBB(A, B, c, false)) out.push_back(c);
            } else if (A.shape == 1 && B.shape == 0) {
                if (sphereOBB(B, A, c, true)) out.push_back(c);
            } else {
                boxBox(A, B, out);
            }
        }
    });
    size_t total = 0;
    for (auto& v : buckets_) total += v.size();
    contacts_.reserve(total);
    for (auto& v : buckets_) contacts_.insert(contacts_.end(), v.begin(), v.end());
}

void PhysicsWorld::prestep(float dt) {
    float invDt = dt > 1e-8f ? 1.0f / dt : 0.0f;
    for (auto& c : contacts_) {
        Body& A = bodies_[c.a];
        Body& B = bodies_[c.b];
        c.rA = c.point - A.pos;
        c.rB = c.point - B.pos;
        Vec3 rnA = cross(c.rA, c.n), rnB = cross(c.rB, c.n);
        float kn = A.invMass + B.invMass + dot(c.n, cross(A.invI * rnA, c.rA)) + dot(c.n, cross(B.invI * rnB, c.rB));
        c.massN = kn > 1e-8f ? 1.0f / kn : 0.0f;
        Vec3 rv = (B.vel + cross(B.omega, c.rB)) - (A.vel + cross(A.omega, c.rA));
        float vn = dot(rv, c.n);
        float e = std::min(A.restitution, B.restitution);
        float rest = vn < -1.0f ? -e * vn : 0.0f;
        float pos = 0.2f * invDt * std::max(0.0f, c.depth - 0.005f);
        c.bias = std::max(rest, std::min(pos, 4.0f));
        c.mu = std::sqrt(A.friction * B.friction);
        c.jn = 0.0f;
        c.jt = 0.0f;
    }
}

void PhysicsWorld::solve() {
    for (int it = 0; it < iterations_; ++it) {
        for (auto& c : contacts_) {
            Body& A = bodies_[c.a];
            Body& B = bodies_[c.b];
            Vec3 rv = (B.vel + cross(B.omega, c.rB)) - (A.vel + cross(A.omega, c.rA));
            float vn = dot(rv, c.n);
            float dj = (c.bias - vn) * c.massN;
            float old = c.jn;
            c.jn = std::max(0.0f, old + dj);
            dj = c.jn - old;
            Vec3 imp = c.n * dj;
            applyBodyImpulse(A, -imp, c.rA);
            applyBodyImpulse(B, imp, c.rB);

            rv = (B.vel + cross(B.omega, c.rB)) - (A.vel + cross(A.omega, c.rA));
            Vec3 t = rv - c.n * dot(rv, c.n);
            float tl = length(t);
            if (tl > 1e-5f) {
                t = t * (1.0f / tl);
                Vec3 rtA = cross(c.rA, t), rtB = cross(c.rB, t);
                float kt = A.invMass + B.invMass + dot(t, cross(A.invI * rtA, c.rA)) + dot(t, cross(B.invI * rtB, c.rB));
                float mt = kt > 1e-8f ? 1.0f / kt : 0.0f;
                float djt = -dot(rv, t) * mt;
                float maxF = c.mu * c.jn;
                float oldT = c.jt;
                c.jt = clampf(oldT + djt, -maxF, maxF);
                djt = c.jt - oldT;
                Vec3 fi = t * djt;
                applyBodyImpulse(A, -fi, c.rA);
                applyBodyImpulse(B, fi, c.rB);
            }
        }
    }
}

void PhysicsWorld::integratePositions(float dt) {
    int n = static_cast<int>(bodies_.size());
    jobs_->parallelFor(n, grain_, [&](int b, int e) {
        for (int i = b; i < e; ++i) {
            Body& d = bodies_[i];
            if (d.isStatic) continue;
            d.pos += d.vel * dt;
            d.rot = math::integrate(d.rot, d.omega, dt);
        }
    });
}

void PhysicsWorld::syncToECS() {
    int n = static_cast<int>(bodies_.size());
    jobs_->parallelFor(n, grain_, [&](int b, int e) {
        for (int i = b; i < e; ++i) {
            Body& d = bodies_[i];
            Transform* tr = reg_->get<Transform>(d.entity);
            RigidBody* rb = reg_->get<RigidBody>(d.entity);
            Collider* co = reg_->get<Collider>(d.entity);
            if (tr) {
                tr->position = co ? d.pos - rotate(d.rot, co->offset) : d.pos;
                tr->rotation = d.rot;
            }
            if (rb) {
                rb->velocity = d.vel;
                rb->angularVelocity = d.omega;
                rb->force = Vec3(0, 0, 0);
                rb->acceleration = Vec3(0, 0, 0);
            }
        }
    });
}

void PhysicsWorld::step(float dt) {
    if (dt <= 0.0f || !reg_ || !jobs_) return;
    syncFromECS();
    if (bodies_.empty()) return;
    integrateForces(dt);
    broadPhase();
    narrowPhase();
    prestep(dt);
    solve();
    integratePositions(dt);
    syncToECS();
}

bool PhysicsWorld::raycast(const Ray& r, RaycastHit& out, float maxDist) {
    syncFromECS();
    float bestT = maxDist;
    bool found = false;
    for (const Body& b : bodies_) {
        float t; Vec3 n;
        bool hit = false;
        if (b.shape == 0) hit = raySphere(r, b.pos, b.radius, t, n);
        else {
            OBB box;
            box.center = b.pos; box.half = b.half; box.rot = b.rot;
            hit = rayOBB(r, box, t, n);
        }
        if (hit && t < bestT && t >= 0.0f) {
            bestT = t;
            found = true;
            out.hit = true;
            out.entity = b.entity;
            out.distance = t;
            out.point = r.pointAt(t);
            out.normal = n;
        }
    }
    if (!found) out.hit = false;
    return found;
}

void PhysicsWorld::applyImpulse(Entity e, Vec3 impulse, Vec3 worldPoint) {
    RigidBody* rb = reg_->get<RigidBody>(e);
    Transform* tr = reg_->get<Transform>(e);
    if (!rb || !tr || rb->isStatic) return;
    rb->velocity += impulse * rb->invMass;
    Vec3 r = worldPoint - tr->position;
    Mat3 R = math::toMat3(tr->rotation);
    Vec3 li = rb->localInvInertia;
    Collider* co = reg_->get<Collider>(e);
    if (co) {
        float m = rb->mass;
        if (co->type == ShapeType::Sphere) {
            float I = 0.4f * m * co->radius * co->radius;
            li = Vec3(I > 1e-8f ? 1.0f / I : 0.0f);
        } else {
            float ix = m / 3.0f * (co->half.y * co->half.y + co->half.z * co->half.z);
            float iy = m / 3.0f * (co->half.x * co->half.x + co->half.z * co->half.z);
            float iz = m / 3.0f * (co->half.x * co->half.x + co->half.y * co->half.y);
            li = Vec3(ix > 1e-8f ? 1.0f / ix : 0.0f, iy > 1e-8f ? 1.0f / iy : 0.0f, iz > 1e-8f ? 1.0f / iz : 0.0f);
        }
        rb->localInvInertia = li;
    }
    Mat3 invI = R * Mat3::diag(li.x, li.y, li.z) * transpose(R);
    rb->angularVelocity += invI * cross(r, impulse);
}
}
