#pragma once

// Street simulation: traffic, pedestrians and police.

#include <array>
#include <map>

#include "core/math.h"
#include "game/pose.h"
#include "game/records.h"
#include "game/traffic.h"
#include "net/protocol.h"
#include "vehicles/softbody.h"
#include "world/metro.h"

struct Street {
    vector<Vehicle> cars;
    vector<Circuit> routes;
    vector<Civilian> people;
    // Signalised intersections on the downtown avenues x cross-streets grid.
    // Each phase alternates which crossing movement has green; the same
    // clock drives the lamp heads and the cars' stop lines, so what you
    // see is what they obey.
    struct Signal {
        V center;
        // Stop-line distance along each circuit that serves this
        // intersection, in approach order. A car stops this far before
        // the stop line; axis = 0 (NS avenues) or 1 (EW cross streets).
        struct Stop {
            int track;
            float dist;
            int axis;
            float cross; // un-setback distance: where the box centre is
        };
        vector<Stop> stops;
        int phase = 0; // 0: NS green, 1: EW green
        float clock = 0;
    };
    vector<Signal> signals;
    float signalClock = 0;
    void buildSignals();
    // 0 = red, 1 = amber, 2 = green for an axis (0 NS, 1 EW) right now.
    int signalAt(const Signal& s, int axis) const;
    // Per-vehicle stop-line check used by traffic(); clamps 'desired'.
    void trafficSignal(Vehicle& c, int index, float& desired);
    // Watchdog: a car that has barely moved for a long stretch is
    // relocated to a clear part of its circuit (or, when the circuit
    // itself is hopeless, despawned) so a jam cannot lock up forever.
    void relieveGridlock(const Pose& player);
    int controlled = -1;
    // Rebuild once per simulation step. Only check adjacent bins for car and
    // pedestrian interactions. Slots store stable indices, never pointers.
    struct Proximity {
        static constexpr unsigned slots = 2048;
        struct Link {
            int x, z, next;
        };
        std::array<int, slots> first;
        vector<Link> links;
        static int cell(float x) { return int(floorf(x / 19.f)); }
        static unsigned slot(int x, int z) {
            return (unsigned(x) * 73856093u ^ unsigned(z) * 19349663u) & (slots - 1);
        }
        template <class Actors> void index(const Actors& actors) {
            first.fill(-1);
            links.resize(actors.size());
            for (int i = 0; i < (int)actors.size(); i++) {
                int x = cell(actors[i].p.x), z = cell(actors[i].p.z);
                int& head = first[slot(x, z)];
                links[i] = {x, z, head};
                head = i;
            }
        }
        template <class F> void around(V p, float radius, F visit) const {
            if (links.empty()) return;
            int x0 = cell(p.x - radius), x1 = cell(p.x + radius), z0 = cell(p.z - radius), z1 = cell(p.z + radius);
            for (int x = x0; x <= x1; x++)
                for (int z = z0; z <= z1; z++)
                    for (int i = first[slot(x, z)]; i >= 0; i = links[i].next)
                        if (links[i].x == x && links[i].z == z) visit(i);
        }
    } vehicles, walkers;
    float hornDelay = 0;
    // The player's horn startles walkers and nudges stopped traffic.
    void honked(V p);
    // Night thinning (issue #7): 1 by day, ~0.45 deep night. Scales city
    // streaming so streets quiet down after dark; cops/EMS unaffected.
    float nightDensity = 1.f;
    // Player mirror for pedestrian AI (thugs): position, velocity, mount.
    V playerAt, playerVel;
    bool playerMounted = false;  // BMX / skate / moto / driving
    bool playerCyclist = false;  // BMX / skate / moto only (thug targets)
    float playerSpeed = 0;
    // A collision is local, including which way traffic is moving. Opposite
    // lanes slow down to look. Drivers behind the impact brake and queue.
    void crash(V where, float speed);
    bool walkway(V p) const;
    // Invalid starts can be embedded in a lamp, storefront, or tree. Find
    // an open point along the same sidewalk before rendering the first pose.
    static V freeOrigin(V p, V along);
    // Give a stranded walker a real destination instead of repeatedly
    // swapping between two blocked or nearly coincident endpoints.
    bool newWalk(Civilian& w, V prefer);
    // A fixed pool follows the player across the grid. Vehicle and pedestrian
    // indices never move; theft, damage, combat and an active pursuit take
    // priority over recycling. The positions use the surveyed street loops,
    // curb offsets and sidewalk runs embedded with the map.
    struct StreetLife {
        struct Site {
            V p;
            int line;
            float along;
        };
        static constexpr int drivers = 86, parked = 34, walkers = 144;
        vector<std::array<vector<Site>, 3>> bins;
        vector<int> slots[3];
        int first = -1;
        float timer = 0;
        V center;
        unsigned seed = 1999;
        unsigned next() {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            return seed;
        }
        static int zone(int col, int row) { return col + Metro::W * row; }
        void index(int type, V p, int id, float s = 0) {
            if (p.z > -179) return;
            bins[zone(Metro::col(p.x), Metro::row(p.z))][type].push_back({p, id, s});
        }
    } city;
    void indexMidtown();
    bool curbSpace(V q, V f) const;
    void streamCity(V p);
    void footpath(V a, V b, int count);
    void parked(V p, V dir, int kind);
    void circuit(vector<V> corners, int count, bool police = false);
    void start();
    bool walkClear(V p, float clearance = .314f, bool indexed = false) const;
    bool canWalk(V p, V q) const;
    // Search at pedestrian scale, including parked cars and the officer's own
    // cruiser. Replanning is staggered, and clear stretches use straight pursuit.
    V footRoute(V p, V goal) const;
    // Test the cruiser on both cars' local axes while braking beside traffic.
    bool parkingRoom(const Vehicle& c, V at) const;
    // Driverless NPC cars (patrol cruisers whose officer was injured and
    // taken away, civilian cars whose driver left) are queued for towing
    // instead of lingering as permanent roadblocks. Patrol cars tow first.
    // The player's car, ambulances and cars in an active pursuit never tow.
    struct TowJob {
        int car = -1;
        float waited = 0;
        bool police = false;
    };
    vector<TowJob> towQueue;
    void scheduleTow(int car);
    void runTows(V player);
    V doorSpot(const Vehicle& c) const {
        V f = c.facingDir();
        return c.p + f * .098f + rightOf(f) * (c.doorSide * (motorbike(c.kind) ? 1.12f : 1.68f));
    }
    bool dispatchOnFoot(int carIndex, V target);
    // Shared host-authoritative world (protocol v4). gatherNpcs serialises
    // this street for clients; applyReplicated overwrites the client pool
    // slots with the newest blended generation (the controlled vehicle
    // and officer slots are left entirely alone) and parks every slot the
    // host did not send. No-op while worldHeld is false (single player,
    // host, or a client that has never received a generation).
    void gatherNpcs(vector<net::Npc>& out) const;
    void applyReplicated(const std::map<uint16_t, net::Npc>& sampled, float now);
    void snapshot(Pose& p) const;
    int nearest(V p, bool motoOnly = false) const;
    void driverOut(int car);
    // Road rage (issue #5): an angered driver gets out ready to fight.
    void rageEject(int car, V player);
    // A serious knockdown leaves the casualty down for the ambulance crew.
    static void knockDown(Civilian& w, V impulse, bool serious = false);
    void pedestrians();
    // End a pursuit on the street where it finished. Pick a nearby lane and
    // merge when there is room, so patrols do not accumulate as roadblocks.
    void mergePatrol(V player);
    // Predict the next few metres of each turn along its actual path.
    // A shared right-of-way decision prevents two merging drivers from
    // committing to the same corner, or both braking for each other.
    struct Arrival {
        std::array<V, 15> line{};
        float allowed = 0, pause = 0, crawlTime = 0;
        int waiting = -1;
    };
    vector<Arrival> forecast;
    float checkTraffic = 0;
    void anticipateTurns();
    void traffic(const Pose& player);

    // Emergency medical service. A fixed fleet of four ambulances, two
    // stretchers each, answers serious casualties near the player. Crews hold
    // back from recent gunfire, carry the injured aboard, run them to the
    // nearest hospital off screen and come back for anyone still down.
    struct Ems {
        static constexpr int units = 4, seats = 2;
        enum Phase { READY, RESPONDING, HOLDING, LOADING, DEPARTING, HOSPITAL };
        struct Unit {
            Phase phase = READY;
            int car = -1, target = -1, aboard = 0;
            int patients[seats] = {-1, -1};
            float clock = 0, timer = 0, blocked = 0, walk = 0, stride = 0;
            float dodge = 0, dodgeWait = 0, dodgeSide = 1;
            bool crewOut = false;
            V rear, corner, body, hold, stretcher, heading = X;
            Bones rest{};
        };
        std::array<Unit, units> unit;
        V shotAt;
        float sinceShot = 1e9f, dispatch = 0;
        string news, hospital;
        bool active(int u) const { return unit[u].phase != READY && unit[u].phase != HOSPITAL; }
    } ems;
    void gunshot(V p) {
        ems.shotAt = p;
        ems.sinceShot = 0;
    }
    bool underFire(V p) const;
    // Retire a casualty or a delivered patient: a fresh commuter takes their
    // sidewalk out of view, otherwise the slot is parked for reuse.
    void discharge(Civilian& w, V player);
    bool stagingPoint(V target, V player, V look, float lo, float hi, V& at, float& yaw) const;
    int ambulanceCar(int u, V at, float yaw);
    float driveUnit(Vehicle& c, Ems::Unit& u, V goal, float stopAt, float cruise, V player, int ignore);
    void startLoading(int u, int patient);
    void nextPatient(int u, V player);
    void emergency(V player, V look);
    float sirenLevel(V player, bool& hear) const;
};
