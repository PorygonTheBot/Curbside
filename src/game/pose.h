#pragma once

// Ride builds, arcade state and the per-frame Pose snapshot shared by sim and art.

#include <memory>

#include "art/skeleton.h"
#include "core/math.h"
#include "vehicles/softbody.h"

// Bike-space coordinates in metres: X forward, Y up, Z to the drive side.
struct Build {
    const char *name, *spec;
    unsigned enamel, trim, rim, tire;
    float lift, rear;
};

inline const Build bikes[] = {
    {"FIRE ESCAPE", "STREET   /   20\"   /   4 PEGS", 0xff4c1c, 0xffbe24, 0xdbdce1, 0x191925, .0f, -.524f},
    {"SLIPSTREAM", "RACE   /   20\"   /   ALLOY", 0x18d5d4, 0xfcf4d5, 0x233349, 0xb88145, -.054f, -.567f},
    {"AFTER HOURS", "FLATLAND   /   20\"   /   5 SPOKE", 0xa060ff, 0xff487c, 0xfff8db, 0x282432, .036f, -.496f}};

// Compact per-pose arcade effects. Replays retain their own unchanging list of marks.
struct SplashMark {
    V p, dir, groundPoint;
    float time;
};

// Rear-tyre rubber and the smoke it lifts (issue #12). Marks live in world
// space and fade on their own, so replays carry the ones they recorded.
struct SkidMark {
    V p, dir;
    float time, width;
};

struct Arcade {
    bool active = false, locked = false, hit = false, spark = false;
    int charges = 10;
    float delay = 0, refill = 0, flash = 0, turn = 0;
    V focus, contact;
};

// A gunshot tracer, kept just long enough to be seen (issue #9).
struct Shot {
    V from, to;
    float time;
};

struct Pose {
    V p;
    Arcade arcade;
    std::shared_ptr<const vector<SplashMark>> marks;
    std::shared_ptr<const vector<SkidMark>> skids;
    std::shared_ptr<const vector<Shot>> shots;
    Travel travel = BMX;
    int vehicleType = 0, paint = 0;
    // LAN passenger (#28): nonzero driver slot when riding in another
    // player's vehicle is impossible locally; for ghosts it means the
    // local sim seated this rider in that driver's car/bike. seatKind:
    // 1 = front car seat, 2 = motorcycle pillion.
    int seatDriver = 0, seatKind = 0;
    Chassis chassis;
    CombatPose combat;
    Skeleton skeleton;
    std::shared_ptr<const LoosePose> loose;
    bool braking = false, burnout = false, underground = false;
    // 0..1 smoke cloud from a sustained burnout (#26).
    float smokescreen = 0;
    vector<Extra> scene;
    float yaw = 0, time = 0, pitch = 0, lean = 0, spin = 0, flip = 0, bar = 0, wheel = 0, pedal = 0, steer = 0,
          tuck = 0, speed = 0;
    float grind = 0, wetness = 0, air = 0;
    // Time-of-day lighting (issue #7), evaluated from Game::dayNight.
    float clockHour = 8.f, sunAmt = 1.f, fogDensity = 1.f, ambient = 1.f, nightAmt = 0.f;
    V sunDir = {-.57f, .91f, .46f}, sunTint = {1.f, .94f, .82f};
    V skyZenith = {.244f, .593f, .875f}, skyHorizon = {.9f, .82f, .7f}, fogTint = {.772f, .784f, .842f};
    // Working signal heads for this frame: position, facing (the way
    // drivers read it), and the aspect each axis shows. Filled by
    // Street::snapshot so replay art draws the same lights.
    struct SignalHead {
        V p, f;
        int ns = 0, ew = 0;
    };
    vector<SignalHead> signals;
};
