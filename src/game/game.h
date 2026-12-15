#pragma once

// Core game state and per-tick update.

#include <array>
#include <deque>

#include "core/math.h"
#include "game/daynight.h"
#include "game/pose.h"
#include "game/records.h"
#include "game/street.h"
#include "net/protocol.h"
#include "physics/ragdoll.h"
#include "platform/input.h"
#include "vehicles/softbody.h"

string defaultPlayerName();

struct Game {
    Mode mode = GARAGE;
    Contact contact = PAVEMENT;
    int bike = 0, camera = 0, railIndex = -1;
    Pose pose;
    Street street;
    DayNight dayNight;
    V velocity;
    float ySpeed = 0, airTime = 0, railAlong = 0, railDir = 1, railCool = 0, hopBuffer = 0;
    float idleOrbit = 1, lipTime = 0, lipYaw = 0, lipSpeed = 0, landDip = 0, slope = 0, cameraYaw = 0, cameraY = 0,
          impact = 0;
    // Sustained burnout builds a smokescreen that hides the car (#26).
    float burnoutCharge = 0;
    float now = 0, showcase = 0, change = 0, steering = 0, runTime = 0;
    int score = 0, chain = 0, best = 0, awarded = 0, lastChain = 0;
    float chainTime = 0, feedback = 0, noticeTime = 0;
    bool queuedReplay = false, hideKeys = false;
    float hintTime = 0;
    string feedbackName, notice;
    Line line;
    Rotation spin, flip, bar;
    Tape tape, wreck;
    bool crashView = false, waitingForCrash = false, orbit = false, multiple = false;
    float orbitAngle = 0;
    const Tape& playback() const { return crashView ? wreck : tape; }
    int heat = 0, incidents = 0;
    static constexpr float amnesty = 12;
    float incidentTime = 0, collisionTime = 0;
    bool warning() const { return incidents == 2 && incidentTime > amnesty - 2.4f; }
    float getawayTime() const { return 2.6f + .6f * heat; }
    float escape = 0, caught = 0, nearestCop = 1000, mercy = 0;
    bool rearView = false;
    float districtTime = 0;
    string area;

    float sideOfPeg() const { return bike == 1 ? .081f : .126f; }
    bool driving() const { return pose.travel == DRIVER; }
    bool onBoard() const { return pose.travel == SKATE; }
    bool walking() const { return pose.travel == ON_FOOT; }
    // State for the two tyre contact patches. On one wheel the unloaded tyre
    // coasts independently. On touchdown the fork or rear shock takes the load.
    struct Motorcycle {
        Corner shock;
        float pitchRate = 0, frontRate = 0, rearRate = 0;
        float distance = 0, duration = 0, apex = 0;
        int stunt = 0;
        string name() const { return fmt("%s  %.1fM", stunt > 0 ? "WHEELIE" : "STOPPIE", distance); }
        void finish() {
            stunt = 0;
            distance = duration = apex = 0;
        }
    } moto;
    bool motorcycling() const { return pose.travel == MOTO; }
    bool motorized() const { return driving() || motorcycling(); }
    void balanceMotorcycle(float speed, float request, float acceleration, bool inAir);
    void motorcycleTrick();
    void rideMotorcycle(const Input& in);
    // A moving motorbike can lose its rider independently of the player.
    // Live wreckage remains the same vehicle and can be picked up again.
    void spillBike(int index, V impulse, bool theft = false);
    string district() const;
    void updateDistrict();
    void clearPursuit();
    // One pile-up can trigger several vehicle and pedestrian contacts.
    void reportCollision() {
        if (collisionTime <= 0) report(1);
        collisionTime = 1.5f;
    }
    // A direct strike skips the minor-incident amnesty (hitting a police car).
    void report(int severity, bool direct = false);
    bool footChase = false;
    bool officers();
    void pursue();
    // Escalation (issue #9): patrol firearms, then a SWAT squad.
    void policeFire();
    void swatSquad();
    void shot(V from, V to);
    void changeTravel(Travel style);
    void dismount(Travel travel);
    void enterNearest(bool motoOnly = false);
    void switchGear(const Input& in);
    // Resolve a closing contact in the same local coordinates as the cage.
    // The impulse also transfers to the suspended body and the other car.
    void carImpact(V point, V normal, float closing, int other = -1);
    void drive(const Input& in);
    // Lay a dark stripe under a spinning tyre and keep the list bounded.
    void skid(V p, V dir, float width);
    float lastSkid = 0;
    // Foot combat runs on the physics clock. Each action has a windup, a
    // single contact frame and recovery. No hit is awarded on key press alone.
    struct Fighter {
        float health = 100, down = 0, hurt = 0, invulnerable = 0, quiet = 0;
        float clock = 0, chainTime = 0, buffer = 0, focus = 0, guardTime = 0;
        int attack = 0, queued = 0, chain = 0, opponent = -1;
        bool blocking = false;
        float targetHealth = 0;
        void cancel() {
            attack = queued = chain = 0;
            blocking = false;
            guardTime = buffer = chainTime = focus = 0;
            opponent = -1;
        }
    } fight;
    Ragdoll riderFall;
    LooseRide dropped;
    bool wipeout = false;
    V standAt;
    void bail(V incoming, V normal, float strength, bool voluntary = false);
    void updateFall();
    bool clearReach(V a, V b) const;
    bool blood = true;
    void spatter(V p, V dir);
    void toggleArcade();
    // Check the arcade reticle against traffic, buildings and terrain.
    // A solid surface or a nearer car takes priority over a pedestrian behind it.
    float clipLine(V from, V to, int& vehicle) const;
    void updateArcade(const Input& in);
    void brawl(const Input& in);
    void walk(const Input& in);
    // Feet-level support including car roofs (car surfing, #25). Returns the
    // support height and the car index the player is standing on, or -1.
    float supportHeight(const V& p, int& car) const;
    int surf = -1;
    void collisions();

    void say(string s, float duration = 1.6f) {
        notice = s;
        noticeTime = duration;
    }
    int spot = 0;
    float skyAngle = 0, skyHeight = 215;
    Mode beforeDirectory = GARAGE;
    float gaze = 0;
    void relocate(int id, bool newSession = false);
    void respawn();
    bool directory(const Input& in);
    int subwaySpot = 0, subwayStation = -1;
    // Descent blend and a clock for the underground hall.
    float subwayDepth = 0, subwayTime = 0;
    bool subway(const Input& in);
    void rideSubway(int station);
    // LAN multiplayer (issue #6): garage session menu, session feed and
    // the hooks that replicate this player to the others.
    int mpChoice = 0;  // 0 single player, 1 host, 2 join found host, 3 join by IP, 4 name
    int mpHostSpot = 0;
    string mpName = defaultPlayerName();
    string mpIp = "192.168.0.";
    int mpTyping = 0;  // 0 none, 1 name, 2 manual IP
    Mode beforeMultiplayer = GARAGE;
    struct LanLine {
        string text;
        float age = 0;
        int slot = 0;
    };
    std::deque<LanLine> lanFeed;
    int lanTravel = -1, lanVehicle = -1;  // last ride announced to the session
    bool lanDown = false;
    // Shared rides (#28): the peer slot whose car/motorcycle we ride in
    // (0 = none), which seat, and the last seat announced on EV_SEAT.
    int rideDriver = 0, rideSeat = 0, lanSeat = 0;
    // Per-slot seat occupancy mirrored from reliable EV_SEAT events.
    std::array<int, 9> peerSeat{};  // slot -> driver slot (0 = not riding along)
    int aimedPeer = 0;  // remote player under the arcade reticle
    bool multiplayer(const Input& in);
    void lanStart(int choice);
    void pumpNetwork();
    net::Avatar avatar() const;
    void spawnBeside(const net::Avatar& host);
    void lanEvent(const net::Event& e);
    void lanSay(const string& text, int slot);
    void appendRemotePlayers(Pose& out) const;
    // Shared world (protocol v4): clients render the host's NPCs and
    // suppress their own street simulation entirely.
    bool replicatedWorld() const;
    void pumpNpcWorld();
    // Shared rides + player collision (#28).
    bool rideAlong(const Input& in);
    void leaveRide(bool announce = true);
    void resolvePlayerPushout();

    void reset(bool fresh = false);
    void choose(int offset);
    // Score both sides of the recorded stunt before cutting to it. Keep
    // that side throughout the shot, including when witnesses pass close by.
    float replaySide = 1, replayHeight = 0;
    V bikeFocus(const Pose& p) const {
        float lift = smooth(abs(p.pitch) * 1.25f);
        return p.p + Y * (.896f + .292f * lift) - forward(p.yaw) * (.197f * p.pitch);
    }
    V bikeShot(const Pose& p, float t, float side, float height) const {
        float arc = mix(.61f, 2.725f, smooth(t));
        return bikeFocus(p) + forward(p.yaw + arc * side) * 4.56f + Y * (height + .45f + .61f * cosf(2.9f * arc));
    }
    void planBikeReplay();
    void playTape();
    void finish();
    void launch(float v, bool hop);
    void finishRotations();
    void tricks(const Input& in);
    bool lockRail(float oldH);
    bool blocked(V p) const;
    void move();
    void updateContact(const Input& in);
    void update(const Input& in);
    Pose displayPose() const;
    // Copy the current time-of-day lighting into a pose. Live frames and the
    // recorded tape both go through here, so a replay keeps the light it was
    // ridden in (issue #13).
    void light(Pose& p) const;
    static float clearPath(V target, V eye);
    Camera getCamera(const Pose& p, float aspect) const;
};
