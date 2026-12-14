#pragma once

// Vehicle kinds, deformable lattice and suspension rig.

#include <array>
#include <memory>

#include "core/math.h"

enum Travel { BMX, ON_FOOT, SKATE, DRIVER, MOTO };

enum Body {
    TAXI,
    SEDAN,
    TOWNCAR,
    VAN,
    COUPE,
    WAGON,
    PATROL,
    SPORTBIKE,
    CRUISER,
    MOTORCOP,
    AMBULANCE,
    TRUCK,
    PICKUP,
    CONVERTIBLE
};

inline bool motorbike(int kind) {
    return kind >= SPORTBIKE && kind <= MOTORCOP;
}

inline bool policeVehicle(int kind) {
    return kind == PATROL || kind == MOTORCOP;
}

constexpr float motoRadius = .318f, motoAxle = .716f;

constexpr const char* models[] = {"YELLOW CAB", "REGENT",     "PARK AVE", "PANEL VAN", "REDLINE",
                                  "II WAGON",   "PATROL",     "FURY 900", "NOMAD",     "HIGHWAY",
                                  "AMBULANCE",  "HAULER",     "RANCHER",  "SUNSET"};

// Car shells and wheels are cached per four-wheeled body. Motorbikes sit
// between the patrol car and the ambulance in Body, so map them out.
inline int shellIndex(int kind) {
    if (kind == AMBULANCE) return 7;
    if (kind == TRUCK) return 8;
    if (kind == PICKUP) return 9;
    if (kind == CONVERTIBLE) return 10;
    return kind;
}
constexpr int shellKinds = 11;

// Coordinates on each vehicle run from tail to nose (+X), road to roof (+Y),
// and driver to passenger (+Z). The 3D cage is shared by all seven shells.
constexpr float axle = 1.397f, trackHalf = .843f, tire = .348f;

constexpr int nodeCount = 9 * 3 * 5;

using Offsets = std::array<V, nodeCount>;

struct Beam {
    int a, b;
    float length;
};

const vector<Beam>& lattice();

// Trilinear skinning keeps adjacent panels joined even around an oblique dent.
V warp(const Offsets& delta, V point);

struct SoftBody {
    Offsets offset{}, velocity{}, plastic{};
    vector<float> rest;
    float awake = 0;
    SoftBody() {
        for (auto& b : lattice()) rest.push_back(b.length);
    }
    // Apply momentum over a small contact patch. The engine bay and trunk
    // can fold further than the sill and passenger cell.
    void impulse(V point, V inward, float closing);
    void integrate();
};

// Only moving cages need new snapshots. Replay frames share the immutable
// result once the body has settled, and pristine vehicles allocate no cage.
struct Chassis {
    std::shared_ptr<const Offsets> dent;
    float steer = 0, rise = 0, pitch = 0, roll = 0, travel[4] = {}, spin[4] = {};
    V hit;
    float flash = 0, energy = 0;
    V deformation(V q) const { return dent ? warp(*dent, q) : V(); }
    float wheelAngle(int corner) const;
};

struct Corner {
    float z = 0, v = 0;
    void advance(float target, float rate, float damping) {
        v += (rate * (target - z) - damping * v) * step;
        z += v * step;
    }
};

struct Rig {
    Chassis state;
    Corner sprung[4];
    std::shared_ptr<SoftBody> soft;
    V laneOffset;
    float lastSpeed = 0, lastYaw = 0, yawKick = 0;
    V drift;
    bool fresh = true;
    void hit(V local, V inward, float closing);
    // wheelspin is the extra rear-axle rate (rad/s) while the tyres are lit up.
    void tick(V p, float yaw, float speed, int model, float rack, bool player, bool handbrake,
              float wheelspin = 0);
};
