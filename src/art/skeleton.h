#pragma once

// Skeleton joints and pose records shared by riders and pedestrians.

#include <array>
#include <memory>

#include "core/math.h"
#include "vehicles/softbody.h"

// The same landmarks drive animation, physics and replay. Consecutive indices
// are left and right joints. Positions are in world space during a fall.
enum Landmark {
    HIP = 0,
    SHOULDER = 2,
    KNEE = 4,
    FOOT = 6,
    ELBOW = 8,
    HAND = 10,
    TOE = 12,
    HEAD = 14,
    BELLY = 15,
    JOINTS = 16
};

using Bones = std::array<V, JOINTS>;

using Skeleton = std::shared_ptr<const Bones>;

inline V middle(const Bones& s, int first) {
    return (s[first] + s[first + 1]) * .5f;
}

Basis axes(V origin, V up, V across);

inline Basis torso(const Bones& sk) {
    V pelvis = middle(sk, HIP);
    return axes(pelvis, middle(sk, SHOULDER) - pelvis, sk[SHOULDER + 1] - sk[SHOULDER]);
}

inline Bones placed(Bones s, const Basis& t) {
    for (auto& v : s) v = t.pos(v);
    return s;
}

struct LoosePose {
    Basis frame;
    Travel gear = BMX;
    float wheel = 0, pedal = 0, steer = 0, bar = 0;
    int kind = SPORTBIKE;
};

// Lightweight render samples go on the same replay tape as the rider.
struct CombatPose {
    float stride = 1, flinch = 0, glance = 0;
    float stance = 0, left = 0, right = 0, kick = 0, guard = 0, reel = 0, down = 0;
};

struct Pose;

struct Extra {
    V p;
    float yaw = 0, wheel = 0, action = 0;
    int kind = 0, id = 0;
    Chassis chassis;
    CombatPose combat;
    Skeleton skeleton{};
    float door = 0, run = 0;
    bool mounted = false;
    std::shared_ptr<const LoosePose> wrecked{};
    int helmet = -1;
    bool swat = false;
    bool thug = false;
    int paint = 0;
    // True while a driver (or a LAN peer) has this vehicle's lights on.
    // Parked, towed and spilled vehicles leave them off. The renderer
    // turns this into a headlight cone; it rides the replay tape with
    // the rest of the snapshot.
    bool lightsOn = false;
    // LAN multiplayer (issue #6): a remote player's full pose, drawn like
    // the local rider; helmet holds their slot, action their BMX frame.
    std::shared_ptr<const Pose> ghost{};
};
