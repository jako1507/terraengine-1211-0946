#pragma once
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
#define TERRA_NEON 1
#else
#define TERRA_NEON 0
#endif

namespace terra { namespace math {
constexpr float PI = 3.1415926535897932f;
inline float rad(float d) { return d * 0.0174532925199433f; }
inline float deg(float r) { return r * 57.29577951308232f; }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float saturate(float v) { return clampf(v, 0.0f, 1.0f); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float randf(float a, float b) { return a + (b - a) * (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)); }

struct alignas(16) Vec3 {
    float x, y, z, w;
    Vec3() : x(0), y(0), z(0), w(0) {}
    Vec3(float X, float Y, float Z) : x(X), y(Y), z(Z), w(0) {}
    explicit Vec3(float s) : x(s), y(s), z(s), w(0) {}
    float& operator[](int i) { return (&x)[i]; }
    const float& operator[](int i) const { return (&x)[i]; }
#if TERRA_NEON
    float32x4_t n() const { return vld1q_f32(&x); }
    static Vec3 from(float32x4_t v) { Vec3 r; vst1q_f32(&r.x, v); r.w = 0.0f; return r; }
#endif
};

#if TERRA_NEON
inline Vec3 operator+(Vec3 a, Vec3 b) { return Vec3::from(vaddq_f32(a.n(), b.n())); }
inline Vec3 operator-(Vec3 a, Vec3 b) { return Vec3::from(vsubq_f32(a.n(), b.n())); }
inline Vec3 operator-(Vec3 a) { return Vec3::from(vnegq_f32(a.n())); }
inline Vec3 operator*(Vec3 a, Vec3 b) { return Vec3::from(vmulq_f32(a.n(), b.n())); }
inline Vec3 operator*(Vec3 a, float s) { return Vec3::from(vmulq_n_f32(a.n(), s)); }
inline Vec3 operator/(Vec3 a, float s) { return Vec3::from(vmulq_n_f32(a.n(), 1.0f / s)); }
inline Vec3 vmin(Vec3 a, Vec3 b) { return Vec3::from(vminq_f32(a.n(), b.n())); }
inline Vec3 vmax(Vec3 a, Vec3 b) { return Vec3::from(vmaxq_f32(a.n(), b.n())); }
inline Vec3 vabs(Vec3 a) { return Vec3::from(vabsq_f32(a.n())); }
inline float dot(Vec3 a, Vec3 b) {
    float32x4_t m = vmulq_f32(a.n(), b.n());
#if defined(__aarch64__)
    return vaddvq_f32(m);
#else
    float32x2_t s = vadd_f32(vget_low_f32(m), vget_high_f32(m));
    return vget_lane_f32(vpadd_f32(s, s), 0);
#endif
}
inline Vec3 cross(Vec3 a, Vec3 b) {
    float32x4_t A = a.n(), B = b.n();
    float32x4_t t = vmulq_f32(vextq_f32(A, A, 1), vextq_f32(B, B, 2));
    t = vmlsq_f32(t, vextq_f32(A, A, 2), vextq_f32(B, B, 1));
    return Vec3::from(vsetq_lane_f32(0.0f, t, 3));
}
#else
inline Vec3 operator+(Vec3 a, Vec3 b) { return Vec3(a.x + b.x, a.y + b.y, a.z + b.z); }
inline Vec3 operator-(Vec3 a, Vec3 b) { return Vec3(a.x - b.x, a.y - b.y, a.z - b.z); }
inline Vec3 operator-(Vec3 a) { return Vec3(-a.x, -a.y, -a.z); }
inline Vec3 operator*(Vec3 a, Vec3 b) { return Vec3(a.x * b.x, a.y * b.y, a.z * b.z); }
inline Vec3 operator*(Vec3 a, float s) { return Vec3(a.x * s, a.y * s, a.z * s); }
inline Vec3 operator/(Vec3 a, float s) { return a * (1.0f / s); }
inline Vec3 vmin(Vec3 a, Vec3 b) { return Vec3(std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)); }
inline Vec3 vmax(Vec3 a, Vec3 b) { return Vec3(std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)); }
inline Vec3 vabs(Vec3 a) { return Vec3(std::fabs(a.x), std::fabs(a.y), std::fabs(a.z)); }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return Vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
#endif

inline Vec3 operator*(float s, Vec3 a) { return a * s; }
inline Vec3& operator+=(Vec3& a, Vec3 b) { a = a + b; return a; }
inline Vec3& operator-=(Vec3& a, Vec3 b) { a = a - b; return a; }
inline Vec3& operator*=(Vec3& a, float s) { a = a * s; return a; }
inline bool operator==(Vec3 a, Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
inline float lengthSq(Vec3 a) { return dot(a, a); }
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
inline float distance(Vec3 a, Vec3 b) { return length(b - a); }
inline Vec3 normalize(Vec3 a) { float l = length(a); return l > 1e-8f ? a * (1.0f / l) : Vec3(0, 0, 0); }
inline Vec3 lerp(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
inline Vec3 reflect(Vec3 i, Vec3 n) { return i - n * (2.0f * dot(i, n)); }

struct alignas(16) Vec4 {
    float x, y, z, w;
    Vec4() : x(0), y(0), z(0), w(0) {}
    Vec4(float X, float Y, float Z, float W) : x(X), y(Y), z(Z), w(W) {}
    Vec4(Vec3 v, float W) : x(v.x), y(v.y), z(v.z), w(W) {}
    Vec3 xyz() const { return Vec3(x, y, z); }
#if TERRA_NEON
    float32x4_t n() const { return vld1q_f32(&x); }
    static Vec4 from(float32x4_t v) { Vec4 r; vst1q_f32(&r.x, v); return r; }
#endif
};
#if TERRA_NEON
inline Vec4 operator+(Vec4 a, Vec4 b) { return Vec4::from(vaddq_f32(a.n(), b.n())); }
inline Vec4 operator-(Vec4 a, Vec4 b) { return Vec4::from(vsubq_f32(a.n(), b.n())); }
inline Vec4 operator*(Vec4 a, float s) { return Vec4::from(vmulq_n_f32(a.n(), s)); }
inline float dot(Vec4 a, Vec4 b) {
    float32x4_t m = vmulq_f32(a.n(), b.n());
#if defined(__aarch64__)
    return vaddvq_f32(m);
#else
    float32x2_t s = vadd_f32(vget_low_f32(m), vget_high_f32(m));
    return vget_lane_f32(vpadd_f32(s, s), 0);
#endif
}
#else
inline Vec4 operator+(Vec4 a, Vec4 b) { return Vec4(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w); }
inline Vec4 operator-(Vec4 a, Vec4 b) { return Vec4(a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w); }
inline Vec4 operator*(Vec4 a, float s) { return Vec4(a.x * s, a.y * s, a.z * s, a.w * s); }
inline float dot(Vec4 a, Vec4 b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
#endif

struct Quat {
    float x, y, z, w;
    Quat() : x(0), y(0), z(0), w(1) {}
    Quat(float X, float Y, float Z, float W) : x(X), y(Y), z(Z), w(W) {}
    static Quat axisAngle(Vec3 axis, float angle) {
        Vec3 a = normalize(axis);
        float h = angle * 0.5f, s = std::sin(h);
        return Quat(a.x * s, a.y * s, a.z * s, std::cos(h));
    }
};
inline Quat operator*(const Quat& a, const Quat& b) {
    return Quat(a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
                a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
                a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z);
}
inline Quat conjugate(const Quat& q) { return Quat(-q.x, -q.y, -q.z, q.w); }
inline float dot(const Quat& a, const Quat& b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
inline Quat normalize(const Quat& q) {
    float l = std::sqrt(dot(q, q));
    if (l < 1e-8f) return Quat();
    float i = 1.0f / l;
    return Quat(q.x * i, q.y * i, q.z * i, q.w * i);
}
inline Vec3 rotate(const Quat& q, Vec3 v) {
    Vec3 u(q.x, q.y, q.z);
    Vec3 t = cross(u, v) * 2.0f;
    return v + t * q.w + cross(u, t);
}
inline Quat nlerp(const Quat& a, const Quat& b, float t) {
    float s = dot(a, b) < 0.0f ? -1.0f : 1.0f;
    return normalize(Quat(a.x + (b.x * s - a.x) * t, a.y + (b.y * s - a.y) * t,
                          a.z + (b.z * s - a.z) * t, a.w + (b.w * s - a.w) * t));
}
inline Quat integrate(const Quat& q, Vec3 omega, float dt) {
    Quat w(omega.x * dt * 0.5f, omega.y * dt * 0.5f, omega.z * dt * 0.5f, 0.0f);
    Quat d = w * q;
    return normalize(Quat(q.x + d.x, q.y + d.y, q.z + d.z, q.w + d.w));
}

struct Mat3 {
    float m[9];
    Mat3() { std::memset(m, 0, sizeof(m)); m[0] = m[4] = m[8] = 1.0f; }
    static Mat3 zero() { Mat3 r; std::memset(r.m, 0, sizeof(r.m)); return r; }
    static Mat3 diag(float a, float b, float c) { Mat3 r = zero(); r.m[0] = a; r.m[4] = b; r.m[8] = c; return r; }
};
inline Vec3 operator*(const Mat3& a, Vec3 v) {
    return Vec3(a.m[0] * v.x + a.m[3] * v.y + a.m[6] * v.z,
                a.m[1] * v.x + a.m[4] * v.y + a.m[7] * v.z,
                a.m[2] * v.x + a.m[5] * v.y + a.m[8] * v.z);
}
inline Mat3 operator*(const Mat3& a, const Mat3& b) {
    Mat3 r = Mat3::zero();
    for (int c = 0; c < 3; ++c)
        for (int i = 0; i < 3; ++i) {
            float s = 0.0f;
            for (int k = 0; k < 3; ++k) s += a.m[k * 3 + i] * b.m[c * 3 + k];
            r.m[c * 3 + i] = s;
        }
    return r;
}
inline Mat3 transpose(const Mat3& a) {
    Mat3 r;
    for (int c = 0; c < 3; ++c) for (int i = 0; i < 3; ++i) r.m[c * 3 + i] = a.m[i * 3 + c];
    return r;
}
inline Mat3 toMat3(const Quat& q) {
    float x = q.x, y = q.y, z = q.z, w = q.w;
    float x2 = x + x, y2 = y + y, z2 = z + z;
    float xx = x * x2, xy = x * y2, xz = x * z2, yy = y * y2, yz = y * z2, zz = z * z2;
    float wx = w * x2, wy = w * y2, wz = w * z2;
    Mat3 r;
    r.m[0] = 1 - (yy + zz); r.m[1] = xy + wz;       r.m[2] = xz - wy;
    r.m[3] = xy - wz;       r.m[4] = 1 - (xx + zz); r.m[5] = yz + wx;
    r.m[6] = xz + wy;       r.m[7] = yz - wx;       r.m[8] = 1 - (xx + yy);
    return r;
}

struct alignas(16) Mat4 {
    float m[16];
    Mat4() { std::memset(m, 0, sizeof(m)); m[0] = m[5] = m[10] = m[15] = 1.0f; }
    static Mat4 zero() { Mat4 r; std::memset(r.m, 0, sizeof(r.m)); return r; }
    float& at(int col, int row) { return m[col * 4 + row]; }
    float at(int col, int row) const { return m[col * 4 + row]; }
};
#if TERRA_NEON
inline Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int j = 0; j < 4; ++j) {
        float32x4_t B = vld1q_f32(b.m + j * 4);
        float32x4_t acc = vmulq_laneq_f32(vld1q_f32(a.m), B, 0);
        acc = vmlaq_laneq_f32(acc, vld1q_f32(a.m + 4), B, 1);
        acc = vmlaq_laneq_f32(acc, vld1q_f32(a.m + 8), B, 2);
        acc = vmlaq_laneq_f32(acc, vld1q_f32(a.m + 12), B, 3);
        vst1q_f32(r.m + j * 4, acc);
    }
    return r;
}
inline Vec4 operator*(const Mat4& a, Vec4 v) {
    float32x4_t V = v.n();
    float32x4_t acc = vmulq_laneq_f32(vld1q_f32(a.m), V, 0);
    acc = vmlaq_laneq_f32(acc, vld1q_f32(a.m + 4), V, 1);
    acc = vmlaq_laneq_f32(acc, vld1q_f32(a.m + 8), V, 2);
    acc = vmlaq_laneq_f32(acc, vld1q_f32(a.m + 12), V, 3);
    return Vec4::from(acc);
}
#else
inline Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 r = Mat4::zero();
    for (int c = 0; c < 4; ++c)
        for (int i = 0; i < 4; ++i) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) s += a.m[k * 4 + i] * b.m[c * 4 + k];
            r.m[c * 4 + i] = s;
        }
    return r;
}
inline Vec4 operator*(const Mat4& a, Vec4 v) {
    return Vec4(a.m[0] * v.x + a.m[4] * v.y + a.m[8] * v.z + a.m[12] * v.w,
                a.m[1] * v.x + a.m[5] * v.y + a.m[9] * v.z + a.m[13] * v.w,
                a.m[2] * v.x + a.m[6] * v.y + a.m[10] * v.z + a.m[14] * v.w,
                a.m[3] * v.x + a.m[7] * v.y + a.m[11] * v.z + a.m[15] * v.w);
}
#endif
inline Mat4 toMat4(const Quat& q) {
    Mat3 r = toMat3(q);
    Mat4 o;
    for (int c = 0; c < 3; ++c) for (int i = 0; i < 3; ++i) o.m[c * 4 + i] = r.m[c * 3 + i];
    return o;
}
inline Mat4 translation(Vec3 t) { Mat4 r; r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z; return r; }
inline Mat4 scaling(Vec3 s) { Mat4 r = Mat4::zero(); r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z; r.m[15] = 1.0f; return r; }
inline Mat4 compose(Vec3 pos, const Quat& q, Vec3 s) {
    Mat4 r = toMat4(q);
    r.m[0] *= s.x; r.m[1] *= s.x; r.m[2] *= s.x;
    r.m[4] *= s.y; r.m[5] *= s.y; r.m[6] *= s.y;
    r.m[8] *= s.z; r.m[9] *= s.z; r.m[10] *= s.z;
    r.m[12] = pos.x; r.m[13] = pos.y; r.m[14] = pos.z;
    return r;
}
inline Vec3 transformPoint(const Mat4& a, Vec3 p) {
    Vec4 r = a * Vec4(p, 1.0f);
    float iw = std::fabs(r.w) > 1e-8f ? 1.0f / r.w : 1.0f;
    return Vec3(r.x * iw, r.y * iw, r.z * iw);
}
inline Vec3 transformDir(const Mat4& a, Vec3 d) { return (a * Vec4(d, 0.0f)).xyz(); }
inline Mat4 transpose(const Mat4& a) {
    Mat4 r;
    for (int c = 0; c < 4; ++c) for (int i = 0; i < 4; ++i) r.m[c * 4 + i] = a.m[i * 4 + c];
    return r;
}
inline Mat4 lookAt(Vec3 eye, Vec3 center, Vec3 up) {
    Vec3 f = normalize(center - eye), s = normalize(cross(f, up)), u = cross(s, f);
    Mat4 r;
    r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z;
    r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -dot(s, eye); r.m[13] = -dot(u, eye); r.m[14] = dot(f, eye);
    return r;
}
inline Mat4 perspective(float fovY, float aspect, float n, float f) {
    float t = 1.0f / std::tan(fovY * 0.5f);
    Mat4 r = Mat4::zero();
    r.m[0] = t / aspect; r.m[5] = t;
    r.m[10] = (f + n) / (n - f); r.m[11] = -1.0f;
    r.m[14] = (2.0f * f * n) / (n - f);
    return r;
}
inline Mat4 ortho(float l, float r, float b, float t, float n, float f) {
    Mat4 o = Mat4::zero();
    o.m[0] = 2.0f / (r - l); o.m[5] = 2.0f / (t - b); o.m[10] = -2.0f / (f - n);
    o.m[12] = -(r + l) / (r - l); o.m[13] = -(t + b) / (t - b); o.m[14] = -(f + n) / (f - n);
    o.m[15] = 1.0f;
    return o;
}
inline Mat4 inverse(const Mat4& M) {
    const float* m = M.m;
    float inv[16];
    inv[0] = m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    inv[4] = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    inv[8] = m[4]*m[9]*m[15] - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14] + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    inv[1] = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    inv[5] = m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    inv[9] = -m[0]*m[9]*m[15] + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    inv[13] = m[0]*m[9]*m[14] - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    inv[2] = m[1]*m[6]*m[15] - m[1]*m[7]*m[14] - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7] - m[13]*m[3]*m[6];
    inv[6] = -m[0]*m[6]*m[15] + m[0]*m[7]*m[14] + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7] + m[12]*m[3]*m[6];
    inv[10] = m[0]*m[5]*m[15] - m[0]*m[7]*m[13] - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7] - m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14] + m[0]*m[6]*m[13] + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6] + m[12]*m[2]*m[5];
    inv[3] = -m[1]*m[6]*m[11] + m[1]*m[7]*m[10] + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7] + m[9]*m[3]*m[6];
    inv[7] = m[0]*m[6]*m[11] - m[0]*m[7]*m[10] - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7] - m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11] + m[0]*m[7]*m[9] + m[4]*m[1]*m[11] - m[4]*m[3]*m[9] - m[8]*m[1]*m[7] + m[8]*m[3]*m[5];
    inv[15] = m[0]*m[5]*m[10] - m[0]*m[6]*m[9] - m[4]*m[1]*m[10] + m[4]*m[2]*m[9] + m[8]*m[1]*m[6] - m[8]*m[2]*m[5];
    float det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
    if (std::fabs(det) < 1e-12f) return Mat4();
    float id = 1.0f / det;
    Mat4 r;
    for (int i = 0; i < 16; ++i) r.m[i] = inv[i] * id;
    return r;
}
inline Mat3 normalMatrix(const Mat4& M) {
    Mat3 a;
    for (int c = 0; c < 3; ++c) for (int r = 0; r < 3; ++r) a.m[c * 3 + r] = M.m[c * 4 + r];
    float d = a.m[0]*(a.m[4]*a.m[8]-a.m[5]*a.m[7]) - a.m[3]*(a.m[1]*a.m[8]-a.m[2]*a.m[7]) + a.m[6]*(a.m[1]*a.m[5]-a.m[2]*a.m[4]);
    if (std::fabs(d) < 1e-12f) return Mat3();
    float id = 1.0f / d;
    Mat3 inv;
    inv.m[0] = (a.m[4]*a.m[8] - a.m[5]*a.m[7]) * id;
    inv.m[1] = (a.m[2]*a.m[7] - a.m[1]*a.m[8]) * id;
    inv.m[2] = (a.m[1]*a.m[5] - a.m[2]*a.m[4]) * id;
    inv.m[3] = (a.m[5]*a.m[6] - a.m[3]*a.m[8]) * id;
    inv.m[4] = (a.m[0]*a.m[8] - a.m[2]*a.m[6]) * id;
    inv.m[5] = (a.m[2]*a.m[3] - a.m[0]*a.m[5]) * id;
    inv.m[6] = (a.m[3]*a.m[7] - a.m[4]*a.m[6]) * id;
    inv.m[7] = (a.m[1]*a.m[6] - a.m[0]*a.m[7]) * id;
    inv.m[8] = (a.m[0]*a.m[4] - a.m[1]*a.m[3]) * id;
    return transpose(inv);
}
inline Vec3 obbSupport(Vec3 center, const Quat& rot, Vec3 half, Vec3 dir) {
    Vec3 ld = rotate(conjugate(rot), dir);
    Vec3 local(ld.x >= 0 ? half.x : -half.x, ld.y >= 0 ? half.y : -half.y, ld.z >= 0 ? half.z : -half.z);
    return center + rotate(rot, local);
}
}
using math::Vec3; using math::Vec4; using math::Mat3; using math::Mat4; using math::Quat;
using math::clampf; using math::saturate; using math::lerpf; using math::randf;
using math::dot; using math::cross; using math::normalize; using math::length; using math::lengthSq;
using math::rotate; using math::conjugate; using math::transformPoint; using math::transformDir;
}
