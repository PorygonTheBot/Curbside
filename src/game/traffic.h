#pragma once

// Civilian duties, car solidity and patrol path finding.

#include "art/skeleton.h"
#include "core/math.h"
#include "physics/ragdoll.h"
#include "vehicles/softbody.h"

enum Duty { CIVILIAN, LEAVING, FOLLOWING, RETURNING, ENTERING, SEATED, RELEASED };

struct Civilian {
    V alarm;
    float idle = 0, startle = 0, escapeTime = 0, blockedTime = 0;
    bool witness = false, displaced = false;
    int helmet = -1;
    Duty mode = CIVILIAN;
    float transition = 0, planTime = 0;
    V waypoint;
    V p, from, to, impulse;
    float yaw = 0, phase = 0, speed = 1.4f, fall = 0, panic = 0;
    int id = 0;
    CombatPose combat;
    float aggro = 0, stun = 0, delay = 0, swing = 0, health = 100;
    Ragdoll rag;
    float running = 0;
    int patrol = -1;
    // Vehicle this displaced civilian drove out of, or -1. Set by
    // driverOut so an abandoned car can be towed once its driver is gone.
    int driverOf = -1;
    // A serious casualty stays down until an ambulance crew carries them off,
    // or they despawn once out of view. medic is the unit assigned to them.
    // Replicated-world park slot (protocol v4), like Vehicle::hidden.
    bool hidden = false;
    bool injured = false, carried = false;
    int medic = -1;
    float down = 0;
    // Armed response (issue #9): officers draw when the pursuit escalates.
    float fire = 0;          // cooldown between shots
    bool swat = false;       // heavier weapon, longer reach, more damage
    // Thugs (issue #4): designated hostiles who intercept cyclists.
    bool thug = false;
    float thugCool = 0;   // seconds before this thug can menace again
    V thugGoal;           // intercept point ahead of the cyclist
};

bool solidCar(V p, float yaw, const Chassis* shape = nullptr);

// Patrol cars find a path over the actual drivable surface. A grid larger
// than a car's footprint keeps shortcuts out of solid blocks and the river.
struct Roads {
    static constexpr int W = 209, H = 151, N = W * H;
    V anchor;
    // A blocked cruiser used to be able to search the entire city grid at
    // every physics tick. Reuse workspace and take the best local route so far.
    static constexpr int searchLimit = 768;
    unsigned searches = 0;
    int visits = 0;
    vector<unsigned char> closed;
    vector<int> parent;
    vector<float> costs;
    V position(int k) const { return anchor + V(1.5f + (k % W) * 3, 0, 1.5f + (k / W) * 3); }
    int cell(V p) const {
        return std::clamp(int((p.x - anchor.x) / 3), 0, W - 1) +
               W * std::clamp(int((p.z - anchor.z) / 3), 0, H - 1);
    }
    bool open(V p, float r = 1.52f) const;
    bool clear(V a, V b) const;
    V direction(V from, V goal);
};

extern Roads roads;
