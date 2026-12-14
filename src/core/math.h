#pragma once

// Scalar/vector math, bases, matrices, camera and the shared RNG.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>
#include <string>
#include <utility>
#include <vector>

// The game code is written against these unqualified names.
using std::abs;
using std::max;
using std::min;
using std::string;
using std::vector;

constexpr float PI = 3.141592654f, TAU = 2 * PI, deg = PI / 180;

constexpr float step = 1.f / 120, gravity = 15.7f;

inline float limit(float a, float lo = 0, float hi = 1) {
    return min(hi, max(lo, a));
}

inline float mix(float a, float b, float t) {
    return a + (b - a) * t;
}

inline float smooth(float v) {
    v = limit(v);
    return v * v * (3 - 2 * v);
}

inline float follow(float rate, float dt) {
    return 1 - expf(-rate * dt);
}

inline float angleDiff(float a, float b) {
    return remainderf(a - b, TAU);
}

inline float sign(float v) {
    return v >= 0 ? 1.f : -1.f;
}

struct V {
    float x = 0, y = 0, z = 0;
    constexpr V() = default;
    constexpr V(float x, float y, float z = 0) : x(x), y(y), z(z) {}
    V operator+(V a) const { return {x + a.x, y + a.y, z + a.z}; }
    V operator-(V a) const { return {x - a.x, y - a.y, z - a.z}; }
    V operator*(float k) const { return {x * k, y * k, z * k}; }
    V operator/(float k) const { return *this * (1 / k); }
    V operator-() const { return {-x, -y, -z}; }
    V& operator+=(V a) { return *this = *this + a; }
    V& operator-=(V a) { return *this = *this - a; }
    V& operator*=(float k) { return *this = *this * k; }
    V flat() const { return {x, 0, z}; }
};

constexpr V X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

inline float dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline float len(V a) {
    return sqrtf(dot(a, a));
}

inline V unit(V a) {
    return a / max(.000001f, len(a));
}

inline V mix(V a, V b, float t) {
    return a + (b - a) * t;
}

inline V forward(float yaw) {
    return {sinf(yaw), 0, -cosf(yaw)};
}

inline V rightOf(V f) {
    return cross(f, Y);
}

inline float heading(V f) {
    return atan2f(f.x, -f.z);
}

inline V color(unsigned c) {
    return V((c >> 16) & 255, (c >> 8) & 255, c & 255) / 255;
}

extern std::mt19937 dice;

inline float rnd(float a = 0, float b = 1) {
    return mix(a, b, (dice() >> 8) / 16777216.f);
}

inline int pick(int n) {
    return dice() % n;
}

template <class... Args> string fmt(const char* f, Args... args) {
    char buf[256];
    std::snprintf(buf, sizeof buf, f, args...);
    return buf;
}

struct Basis {
    V o = {}, x = X, y = Y, z = Z;
    V dir(V a) const { return x * a.x + y * a.y + z * a.z; }
    V pos(V a) const { return o + dir(a); }
    Basis operator*(const Basis& b) const { return {pos(b.o), dir(b.x), dir(b.y), dir(b.z)}; }
};

inline Basis at(V p) {
    return {p};
}

inline Basis facing(V p, V f) {
    return {p, f, Y, rightOf(f)};
}

inline Basis rx(float v) {
    float s = sinf(v), c = cosf(v);
    return {{}, X, {0, c, s}, {0, -s, c}};
}

inline Basis ry(float v) {
    float s = sinf(v), c = cosf(v);
    return {{}, {c, 0, -s}, Y, {s, 0, c}};
}

inline Basis rz(float v) {
    float s = sinf(v), c = cosf(v);
    return {{}, {c, s, 0}, {-s, c, 0}, Z};
}

struct Mat {
    float a[16] = {};
    Mat operator*(const Mat& b) const;
};

inline Mat view(V eye, V aim, V up = Y) {
    V d = unit(eye - aim), r = unit(cross(up, d)), u = cross(d, r);
    return {{r.x, u.x, d.x, 0, r.y, u.y, d.y, 0, r.z, u.z, d.z, 0, -dot(eye, r), -dot(eye, u), -dot(eye, d), 1}};
}

inline Mat perspective(float fov, float ar, float near = .055f, float far = 1330) {
    float h = 1 / tanf(fov * deg * .5f), s = 1 / (near - far);
    return {{h / ar, 0, 0, 0, 0, h, 0, 0, 0, 0, (far + near) * s, -1, 0, 0, 2 * near * far * s, 0}};
}

inline Mat ortho(float span) {
    float s = 2 / span;
    return {{s, 0, 0, 0, 0, s, 0, 0, 0, 0, -1.f / 155, 0, 0, 0, -1, 1}};
}

struct Camera {
    V eye, aim;
    float fov = 60, bank = 0;
};
