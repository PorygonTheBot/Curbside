#pragma once

// Game modes, trick rotation, replay tape, lanes and traffic vehicles.

#include <deque>
#include <memory>

#include "art/skeleton.h"
#include "core/math.h"
#include "game/pose.h"
#include "vehicles/softbody.h"

enum Mode { GARAGE, RIDE, PAUSED, PLAYBACK, DIRECTORY, SKYLINE, SUBWAY, MULTIPLAYER };

enum Contact { PAVEMENT, AIR, GRIND };

struct Rotation {
    float amount = 0, duration = 0, elapsed = 0, from = 0;
    int direction = 0;
    void begin(int dir, float seconds);
    int advance(float dt);
};

// Rolling pre-roll plus the current airborne/grind sequence. Playback reads a
// separate, immutable set of poses and never advances the live simulation.
struct Tape {
    std::deque<Pose> lead;
    vector<Pose> current, last;
    string title;
    float read = 0, tail = 0, outPoint = 0, startTime = 0, inPoint = 0;
    int award = 0;
    bool recording = false;
    void begin(float time);
    void sample(const Pose& p);
    void save(const Pose& p, string name, int pts);
    float duration() const { return last.empty() ? 0 : (last.size() - 1) * step; }
    float phase() const { return limit(read / max(.001f, duration())); }
    Pose get() const;
};

struct Line {
    int spins = 0, turns = 0, fronts = 0, backs = 0, bars = 0, hops = 0, locks = 0;
    float distance = 0;
    bool skate = false;
    string name() const;
    int value() const;
};

// A lane is a closed polyline with rounded junctions. The same path is used
// for traffic movement, yielding at crossings and returning to patrol.
struct Circuit {
    vector<V> path;
    vector<float> at;
    float length = 0;
    explicit Circuit(vector<V> corners);
    V point(float distance) const;
    float closest(V q) const;
};

struct LooseRide;

// Reserved VAN paint index for the armoured SWAT livery (#31). Past the three
// courier paints (0..2) and under the net protocol's paint cap of 7, so it
// survives the pose/avatar copy that carries no swat flag: car() reads it as
// "black, armoured, bulked" even on the player, whose draw path passes
// swat=false. Ordinary vans never draw it (paintChoices(VAN) == 3).
inline constexpr int kSwatPaint = 3;

struct Vehicle {
    V hazard;
    float caution = 0, stopLight = 0;
    V p;
    float yaw = 0, speed = 0, wheel = 0, dist = 0, cruise = 0, brake = 0;
    int kind = TAXI, track = -1, merge = -1;
    // Which palette entry this body wears (#27). Single-colour bodies ignore it.
    int paint = 0;
    Rig rig;
    bool stolen = false, chasing = false, driven = true;
    // Persistent mechanical damage (0 pristine .. 100 wrecked) from hard
    // collisions and gunfire. Reduces effective power/top speed; at 100 a
    // car will not accelerate. Motorcycles keep their spill model instead.
    float vehicleDamage = 0;
    int officer = -1;
    // Replicated-world park slot (protocol v4): on a multiplayer client
    // this pool slot holds no host entity, so traffic never steers it,
    // snapshot() never draws it and walkway() ignores it as an obstacle.
    bool hidden = false;
    // Replicated-world bookkeeping (protocol v4): the host said a driver
    // is inside, but this slot has no track/chase of its own to make
    // occupied() true. snapshot() draws the seated driver from this.
    bool occupiedHidden = false;
    // Armoured SWAT van: a black VAN with a light bar, siren and officers.
    bool swat = false;
    // Ambulance unit that owns this vehicle, or -1 for ordinary traffic.
    int medic = -1;
    float door = 0, doorSide = -1, redeploy = 0;
    // Seconds an unridden motorcycle has sat in the street since its rider
    // left or fell. The traffic sweep tows it once it is clear of the player.
    float abandoned = 0;
    float planTime = 0, stuck = 0;
    // Seconds spent effectively stationary; the gridlock watchdog uses
    // it to relocate or despawn cars that are jammed solid.
    float jamTime = 0;
    V jamAnchor;
    bool jamAnchored = false;
    // Seconds held at a red light this approach; also tells the
    // watchdog that a stationary car is waiting legally.
    float redWait = 0;
    V waypoint;
    std::shared_ptr<LooseRide> spill;
    std::shared_ptr<const LoosePose> fallen;
    float halfWidth() const {
        if (motorbike(kind)) return spill ? .585f : .344f;
        return kind == TRUCK ? 1.16f : .942f;
    }
    float halfLength() const { return motorbike(kind) ? 1.034f : kind == TRUCK ? 2.9f : 2.24f; }
    V facingDir() const { return forward(yaw); }
    bool occupied() const { return driven && (track >= 0 || chasing || merge >= 0 || medic >= 0); }
    float damageFactor() const { return limit(1.f - vehicleDamage / 100.f, 0.f, 1.f); }
    void addDamage(float amount) {
        if (motorbike(kind)) return;
        vehicleDamage = limit(vehicleDamage + amount, 0.f, 100.f);
    }
    void place(const Circuit& lane);
};
