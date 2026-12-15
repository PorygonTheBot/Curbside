#pragma once

// Falling-body broad phase, ragdolls and loose rides.

#include "art/skeleton.h"
#include "core/math.h"
#include "game/pose.h"
#include "game/records.h"
#include "world/layout.h"

// A local broad phase for falling bodies, loose gear and their contact points.
// Static walls and car cabins use oriented boxes. Ramps retain their profile.
struct FallWorld {
    struct Solid {
        V center, front, extent;
    };
    vector<Solid> boxes;
    vector<const Rail*> bars;
    vector<const Ramp*> banks;
    FallWorld(V p, const vector<Vehicle>& cars, const Vehicle* skip = nullptr);
    V project(V& p, float radius) const;
};

inline V capped(V v, float magnitude) {
    return v * min(1.f, magnitude / max(.00001f, len(v)));
}

// A position-based skeleton. The torso is triangulated across the hips,
// clavicles and sternum. Lighter hands and feet respond more freely.
struct Ragdoll {
    Bones points{}, speed{};
    float age = 0;
    bool landed = false;
    static constexpr float inverseMass[JOINTS] = {.36f, .36f, .42f,  .42f,  .69f,  .69f,  1.2f, 1.2f,
                                                  .85f, .85f, 1.42f, 1.42f, 1.71f, 1.71f, .59f, .35f};
    static constexpr float radius[JOINTS] = {.117f, .117f, .113f, .113f, .095f, .095f, .088f, .088f,
                                             .077f, .077f, .068f, .068f, .065f, .065f, .176f, .161f};
    void launch(const Bones& initial, V momentum, V angular);
    void link(int i, int j, float low, float high, float stiffness = 1.f);
    void bone(int i, int j, float length) { link(i, j, length, length); }
    void solve();
    bool tick(const FallWorld& scene);
};

// Rigid gear rotates about its own mass center, with impact impulses applied
// at the deck, truck, rim, pedal or handlebar that touched the scenery.
struct LooseRide {
    LoosePose pose;
    V center, velocity, omega, offset;
    float age = 0, spin = 0;
    bool active = false;
    void release(const Pose& p, V v, float side);
    void tick(const vector<Vehicle>& cars, int bike, const Vehicle* skip = nullptr);
};

// Get up near the actual resting place, outside the footprint of parked cars.
V recoverySpot(V origin, const vector<Vehicle>& cars);

void standUp(Ragdoll& body, Bones target, float timeLeft);

// LAN player separation (#28): pure horizontal pushout helpers shared by
// the game and the headless checks. A rider capsule is approximated by a
// circle of `radius` in the XZ plane; vertical separation ignores players
// on different floors/airborne passes.

struct Body2 {
    V p;
    float radius = .45f;
    float yaw = 0;
    float speed = 0;
};

// Capsule radius for a remote/local avatar from its travel mode. Driving
// uses a vehicle-aware radius; everyone else is a person-sized circle.
inline float playerRadius(int travel, bool drivingVehicle) {
    return drivingVehicle ? 1.15f : .45f;
}

// Push `a` out of `b` in the horizontal plane (y untouched). Returns true
// when overlap was resolved (a was moved). Coincident centres push along
// a's facing (or +X) so the result is deterministic and jitter-free.
inline bool pushApart(Body2& a, const Body2& b, float heightTol = 1.6f) {
    if (abs(a.p.y - b.p.y) > heightTol) return false;
    V d = (a.p - b.p).flat();
    float need = a.radius + b.radius, dist = len(d);
    if (dist >= need) return false;
    if (dist < 1e-4f) d = forward(a.yaw).flat();
    float inv = dist < 1e-4f ? 1.f : 1.f / dist;
    float push = need - (dist < 1e-4f ? 0.f : dist);
    a.p.x += d.x * inv * push;
    a.p.z += d.z * inv * push;
    return true;
}

// Vehicle-rect pushout: is `point` inside the oriented box of a vehicle at
// `center` (half-length along facing, half-width across)? Returns the
// minimal horizontal correction moving the point out, or zero when clear.
inline V vehiclePushout(V point, V center, float yaw, float halfLen, float halfWid, float pad) {
    V f = forward(yaw), r = rightOf(f), d = point - center;
    float u = dot(d, f), v = dot(d, r);
    float du = halfLen + pad - abs(u), dv = halfWid + pad - abs(v);
    if (du <= 0 || dv <= 0) return {};
    return du < dv ? f * (sign(u) * du) : r * (sign(v) * dv);
}

// Seat offsets (#28), in the driver's local frame: x forward, z drive side.
// Car passenger sits front-right of the driver; a pillion sits behind.
inline V seatOffset(bool moto, int seat) {
    if (seat == 2) return V(-.62f, .18f, 0);        // pillion, behind driver
    if (moto) return V(-.62f, .18f, 0);
    return V(.05f, 0, .62f);                        // front passenger seat
}

// World position of a seated passenger given the driver's avatar pose.
inline V seatWorld(V driverP, float driverYaw, bool moto, int seat) {
    V f = forward(driverYaw), r = rightOf(f), o = seatOffset(moto, seat);
    return driverP + f * o.x + Y * o.y + r * o.z;
}
