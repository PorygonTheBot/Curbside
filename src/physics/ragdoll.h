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
