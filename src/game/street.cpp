#include "game/street.h"

#include <array>
#include <memory>
#include <queue>

#include "art/characters.h"
#include "art/skeleton.h"
#include "audio/audio.h"
#include "physics/ragdoll.h"
#include "render/mesh.h"
#include "vehicles/car_model.h"
#include "world/layout.h"
#include "world/terrain.h"

// ------------------------------------------------------------ replication
// Shared host-authoritative world (protocol v4): the host's street is
// the one world every player sees. gatherNpcs turns the pools into wire
// records (host pool indices: cars as-is, pedestrians as index+1 to
// match Civilian.id); applyReplicated writes a client's sampled
// generation back into the same indices so rendering, collision,
// enter-stealing and the rest of the single-player code paths work
// unchanged — only the source of truth moves.

void Street::gatherNpcs(vector<net::Npc>& out) const {
    out.clear();
    out.reserve(cars.size() + people.size());
    for (int i = 0; i < (int)cars.size(); i++) {
        const auto& c = cars[i];
        if (c.hidden) continue;
        // The host's own driven car is drawn from the host's Avatar on
        // clients (exactly like a ghost vehicle); never duplicate it as
        // an NPC. The slot is simply absent from the generation, so
        // clients park it. Ambalances away at hospital (medic >= 0 with
        // nobody driving) are skipped the same way.
        if (i == controlled || (c.medic >= 0 && !c.driven)) continue;
        // Retired stream slots sit at a stale position with nobody
        // driving them; sending them would freeze a ghost car mid-road
        // on clients. Parked cars (track < 0) are real street furniture
        // and always ride along.
        if (!c.driven && c.chasing && !c.stolen && c.medic < 0 && c.officer < 0) continue;
        net::Npc n;
        n.id = uint16_t(i);
        n.kind = int8_t(std::clamp(c.kind, 0, 13));
        n.paint = uint8_t(std::clamp(c.paint, 0, 7));
        n.flags = (c.brake > 0 || c.stopLight > 0 ? net::NPC_BRAKING : 0) |
                  (c.chasing || (c.medic >= 0 && c.medic < Ems::units && ems.active(c.medic)) ? net::NPC_SIREN : 0) |
                  (c.swat ? net::NPC_SWAT : 0) | (c.occupied() ? net::NPC_OCCUPIED : 0);
        n.p = c.p;
        n.yaw = c.yaw;
        n.speed = c.speed;
        n.wheel = c.wheel;
        n.action = limit(c.door, 0.f, 1.f);
        out.push_back(n);
    }
    for (int i = 0; i < (int)people.size(); i++) {
        const auto& w = people[i];
        if (w.mode == SEATED) continue;  // aboard an ambulance or in a cruiser: drawn via the car
        net::Npc n;
        n.id = uint16_t(i + 1);
        n.kind = w.thug ? net::NPC_THUG : w.patrol >= 0 ? net::NPC_OFFICER : net::NPC_PED;
        n.flags = w.fall > 0 ? net::NPC_FALLEN : 0;
        n.p = w.p;
        n.yaw = w.yaw;
        n.speed = w.phase;      // walk cycle rides in `speed` for people
        n.wheel = w.running;    // run amount 0..1
        out.push_back(n);
    }
}

void Street::applyReplicated(const std::map<uint16_t, net::Npc>& sampled, float) {
    // Cars: overwrite every slot the host sent, park the rest. The
    // client's own car (controlled) is never touched: it is the local
    // player's ride, and the host replicates it back as an avatar.
    for (int i = 0; i < (int)cars.size(); i++) {
        if (i == controlled) continue;
        auto& c = cars[size_t(i)];
        auto it = sampled.find(uint16_t(i));
        if (it == sampled.end()) {
            c.hidden = true;
            continue;
        }
        const net::Npc& n = it->second;
        if (n.kind < 0) {  // id collision with a pedestrian record: not a car
            c.hidden = true;
            continue;
        }
        bool recycled = c.hidden || c.kind != n.kind;
        c = Vehicle{};
        c.hidden = false;
        c.kind = n.kind;
        c.paint = n.paint;
        c.p = n.p;
        c.yaw = n.yaw;
        c.speed = n.speed;
        c.wheel = n.wheel;
        c.door = n.action;
        c.brake = n.flags & net::NPC_BRAKING ? .65f : 0.f;
        c.chasing = n.flags & net::NPC_SIREN;
        c.swat = n.flags & net::NPC_SWAT;
        c.occupiedHidden = n.flags & net::NPC_OCCUPIED;
        c.driven = c.occupiedHidden || n.kind == AMBULANCE;
        (void)recycled;
    }
    // People: same deal, officers included. An officer's patrol slot
    // belongs to the host's cruiser index; if that cruiser is a parked
    // slot on this client the link is simply dropped (the officer is
    // drawn from snapshot() by kind, not by link).
    for (int i = 0; i < (int)people.size(); i++) {
        auto& w = people[size_t(i)];
        auto it = sampled.find(uint16_t(i + 1));
        if (it == sampled.end()) {
            w.hidden = true;
            continue;
        }
        const net::Npc& n = it->second;
        if (n.kind >= 0) {  // a car record under a ped id
            w.hidden = true;
            continue;
        }
        bool wasFallen = w.fall > 0;
        bool fresh = w.hidden || w.mode == SEATED;
        w = Civilian{};
        w.hidden = false;
        w.id = i + 1;
        w.p = n.p;
        w.yaw = n.yaw;
        w.phase = n.speed;
        w.running = limit(n.wheel, 0.f, 1.f);
        w.thug = n.kind == net::NPC_THUG;
        w.patrol = n.kind == net::NPC_OFFICER ? 0 : -1;  // -1 would draw a civilian
        w.combat.stride = 1;
        if (n.flags & net::NPC_FALLEN) {
            // Down on the host: pose prone from the walk cycle so the
            // body reads as fallen until it gets up. The real ragdoll
            // bones stay on the host (see report: known limitation).
            Bones rest = pedestrianBones(w.id, w.phase, w.combat, w.running, w.patrol >= 0);
            w.rag.launch(placed(rest, humanFrame(w.p, w.yaw, w.combat)), V{}, V{});
            w.fall = 2.52f;
        }
        (void)wasFallen;
        (void)fresh;
    }
    vehicles.index(cars);
    walkers.index(people);
}

void Street::crash(V where, float speed) {
    if (speed < 3.1f) return;
    float severity = limit((speed - 3.f) / 18.f), reach = 11.f + severity * 15.f;
    auto visible = [&](V p) {
        for (float f : {.21f, .43f, .69f, .87f})
            if (hardObstacle(mix(where, p, f), .04f, 2.15f)) return false;
        return true;
    };
    for (auto& w : people) {
        if (w.mode == SEATED || w.patrol >= 0 || w.fall || w.aggro) continue;
        float distance = len(w.p - where);
        if (distance >= reach || !visible(w.p)) continue;
        float proximity = 1 - distance / reach;
        if (w.escapeTime > 0 && len(w.alarm - w.p) < distance) continue;
        w.alarm = where;
        w.planTime = 0;
        w.idle = 0;
        w.witness = true;
        w.startle = .28f + .037f * (w.id % 6);
        if (proximity > .48f || distance < 6.f || (proximity > .24f && w.id % 2)) {
            w.escapeTime = 1.38f + .21f * (w.id % 5) + severity * .79f;
            w.panic = max(w.panic, w.escapeTime + .65f);
        } else {
            // Distant witnesses face the impact, pause and resume walking.
            w.idle = .92f + .23f * (w.id % 5) + .86f * severity;
        }
    }
    bool honk = false;
    for (int i = 0; i < (int)cars.size(); i++) {
        auto& c = cars[i];
        if (i == controlled || c.chasing || c.track < 0) continue;
        V d = where - c.p;
        if (dot(d, d) > (reach + 8.f) * (reach + 8.f)) continue;
        V f = c.facingDir();
        float ahead = dot(d, f), lateral = abs(dot(d, rightOf(f)));
        if (ahead < -3.f || lateral > 9.f + severity * 3 || !visible(c.p)) continue;
        c.hazard = where;
        c.caution = max(c.caution, 1.8f + .14f * (i % 5) + severity * 2.1f);
        c.stopLight = max(c.stopLight, .62f + severity * .57f);
        if (lateral < 2.85f && ahead < 7.5f + .65f * c.speed) {
            c.brake = max(c.brake, .82f + severity * 1.32f);
            if (c.speed > 3.5f && ahead > 1.25f) honk = true;
        }
    }
    if (honk && hornDelay <= 0) {
        audio.play(HORN);
        hornDelay = 1.85f;
    }
}

void Street::honked(V p) {
    for (auto& w : people) {
        if (w.mode == SEATED || w.fall > 0) continue;
        if (len((w.p - p).flat()) < 26.f) {
            w.startle = max(w.startle, .6f);
            w.alarm = p;
        }
    }
    for (auto& c : cars) {
        if (c.track < 0 || c.chasing) continue;
        if (len((c.p - p).flat()) < 22.f && c.speed < 1.2f) {
            c.caution = max(c.caution, .7f);
            c.hazard = p;
        }
    }
}

bool Street::walkway(V p) const {
    if (hardObstacle(p, .24f)) return false;
    bool clear = true;
    vehicles.around(p, 3.3f, [&](int i) {
        auto& c = cars[i];
        if (c.hidden) return;  // replicated-world park slot (protocol v4)
        V d = p - c.p;
        if (dot(d, d) > 9.2f) return;
        V f = c.facingDir();
        bool bike = motorbike(c.kind);
        if (abs(dot(d, f)) < (bike ? 1.43f : 2.57f) && abs(dot(d, rightOf(f))) < (bike ? .68f : 1.23f))
            clear = false;
    });
    return clear;
}

V Street::freeOrigin(V p, V along) {
    if (!hardObstacle(p, .3f)) return p;
    if (len(along) < .1f) along = X;
    V side = rightOf(along);
    for (int i = 1; i <= 16; i++)
        for (V d : {side, -side, along, -along}) {
            V q = p + d * (i * .43f);
            if (!hardObstacle(q, .34f)) return q;
        }
    return p;
}

bool Street::newWalk(Civilian& w, V prefer) {
    if (len(prefer) < .5f) prefer = forward(w.yaw);
    float best = 2.6f;
    V end;
    for (int i = 0; i < 12; i++) {
        V dir = forward(heading(prefer) + ((i & 1) ? 1 : -1) * ((i + 1) / 2) * (PI / 6.f));
        float merit = .67f + dot(dir, prefer) * .33f;
        for (int j = 1; j <= 22; j++) {
            V q = w.p + dir * (.55f * j);
            if (!walkway(q)) break;
            float score = merit * j * .55f + (sidewalk(q) ? .88f : 0);
            if (score > best) {
                best = score;
                end = q;
            }
        }
        if (best > 10) break;
    }
    if (best <= 2.6f) return false;
    w.from = w.p;
    w.to = end;
    w.planTime = 0;
    return true;
}

void Street::indexMidtown() {
    city.first = int(routes.size());
    city.bins.resize(Metro::W * Metro::H);
    city.slots[0].assign(StreetLife::drivers, -1);
    city.slots[1].assign(StreetLife::parked, -1);
    city.slots[2].assign(StreetLife::walkers, -1);
    routes.reserve(routes.size() + ny.cycles.size());
    for (const auto& cycle : ny.cycles) {
        if (cycle.size() < 3) continue;
        int track = int(routes.size());
        routes.emplace_back(cycle);
        const auto& path = routes.back();
        for (float at = 1.3f; at < path.length; at += 9.9f) city.index(0, path.point(at), track, at);
    }
    for (int i = 0; i < (int)ny.lanes.size(); ++i) {
        const auto& l = ny.lanes[i];
        float gap = l.width * .5f - 1.27f;
        if (gap < (l.two ? min(3.1f, l.width * .235f) + 2.68f : 2.84f)) continue;
        for (float along = 14.2f; along < len(l.b - l.a) - 14.2f; along += 8.62f)
            for (int side : {-1, 1})
                city.index(1, l.a + l.f * along + rightOf(l.f) * (side * gap), i, float(side));
    }
    for (int i = 0; i < (int)ny.walks.size(); ++i) {
        auto [a, b] = ny.walks[i];
        V f = unit(b - a);
        for (float s = 1.41f; s < len(b - a) - 1.f; s += 4.36f) city.index(2, a + f * s, i, s);
    }
}

bool Street::curbSpace(V q, V f) const {
    // Do not park across a junction, drive lane or subway entrance.
    for (int id : ny.cell(q).lanes) {
        const auto& other = ny.lanes[id];
        float along = limit(dot(q - other.a, other.f), 0.f, len(other.b - other.a));
        float clear = abs(dot(other.f, f)) < .85f ? other.width * .5f + 4.65f
                                                  : (other.two ? min(3.1f, other.width * .235f) : 0.f) + 2.58f;
        if (len(q - other.a - other.f * along) < clear) return false;
    }
    for (float d : {-1.46f, 0.f, 1.46f}) {
        V point = q + f * d;
        if (!ny.land(point) || ny.pavement(point) || ny.obstacle(point, 1.11f, .2f)) return false;
    }
    return true;
}

void Street::streamCity(V p) {
    if (p.z >= -160.f || !ny.ready || ny.cycles.empty()) return;
    bool fresh = city.first < 0;
    V delta = p.flat() - city.center;
    float travel = len(delta);
    if (!fresh && travel < 12.f && (city.timer -= step) > 0) return;
    if (fresh) indexMidtown();
    bool cut = fresh || travel > 96;
    city.timer = .71f;
    city.center = p.flat();
    // Maintain a margin beyond the draw distance. If the player is
    // moving, prefer to replenish streets they are approaching.
    V lead = !cut && travel > 4 ? unit(delta) * 25.f : V{};
    for (int group = 0; group < 3; group++) {
        bool foot = group == 2;
        auto& slots = city.slots[group];
        vector<int> open;
        for (int k = 0; k < int(slots.size()); k++) {
            int id = slots[k];
            if (id >= 0 && foot) {
                const auto& w = people[id];
                if (w.fall > 0 || w.injured || w.aggro > 0 || w.escapeTime > 0 || len(p - w.p) < 116.f) continue;
            } else if (id >= 0) {
                const auto& c = cars[id];
                if (id == controlled || c.chasing || len(p - c.p) < 217.f) continue;
                if (c.stolen || c.spill || c.officer >= 0 || c.rig.state.dent || c.merge >= 0) slots[k] = -1;
            }
            open.push_back(k);
        }
        if (open.empty()) continue;
        struct Candidate {
            const StreetLife::Site* site;
            float distance;
        };
        vector<Candidate> choices;
        V target = city.center + lead * (foot ? .59f : 1.f);
        float radius = foot ? 154.f : 296.f;
        float inner = cut ? (foot ? 4.75f : 11.9f) : (foot ? 61.f : 161.f);
        for (int z = Metro::row(target.z + radius); z <= Metro::row(target.z - radius); z++)
            for (int x = Metro::col(target.x - radius); x <= Metro::col(target.x + radius); x++) {
                for (const auto& s : city.bins[StreetLife::zone(x, z)][group]) {
                    float distance = len(s.p - target);
                    if (distance < radius && len(s.p - p) >= inner) choices.push_back({&s, distance});
                }
            }
        for (int i = (int)choices.size() - 1; i > 0; i--)
            std::swap(choices[i], choices[city.next() % (i + 1)]);
        int used = 0;
        for (int wave = 0; wave < 3 && used < int(open.size()); wave++) {
            float range = wave == 0 ? (foot ? 55.f : 89.f) : wave == 1 ? (foot ? 107.f : 209.f) : radius;
            float density = foot ? nightDensity : mix(1.f, nightDensity, .6f);
            int goal = wave == 0 ? int(open.size() * (foot ? .32f : .21f) * density)
                                 : int(open.size() * density);
            for (auto& candidate : choices) {
                if (used >= goal) break;
                if (candidate.distance > range) continue;
                candidate.distance = 1e8f;
                int k = open[used];
                int& id = slots[k];
                const auto& s = *candidate.site;
                V q = s.p;
                if (foot) {
                    if (!ny.land(q) || !ny.pavement(q) || ny.obstacle(q, .395f, .21f)) continue;
                    bool taken = false;
                    for (const auto& w : people)
                        if (len(w.p - q) < 1.66f) {
                            taken = true;
                            break;
                        }
                    if (taken) continue;
                    for (const auto& c : cars)
                        if (len(c.p - q) < 2.31f) {
                            taken = true;
                            break;
                        }
                    if (taken) continue;
                    if (id < 0) {
                        id = (int)people.size();
                        people.emplace_back();
                    }
                    auto& w = people[id];
                    w = Civilian{};
                    // Issue #33: thugs were 1-in-23 pedestrians, so a busy block always had
                    // one in reach. ~1-in-64 keeps them a presence, not a crowd.
                    if ((city.next() % 64) == 0) w.thug = true;
                    w.p = q + Y * .105f;
                    auto seg = ny.walks[s.line];
                    w.from = seg.first;
                    w.to = seg.second;
                    if (city.next() & 1) std::swap(w.from, w.to);
                    w.id = id + 1;
                    w.speed = 1.08f + .082f * (city.next() % 8);
                    w.yaw = heading(w.to - w.from);
                    w.phase = .157f * (city.next() % 40);
                    w.planTime = 0;
                } else {
                    bool taken = false;
                    // Keep a short route at the edge of the grid from
                    // absorbing an entire neighborhood's traffic.
                    int onLoop = 0;
                    for (const auto& c : cars) {
                        if (!cut && group == 0 && c.track == s.line && ++onLoop > 7) {
                            taken = true;
                            break;
                        }
                        V d = c.p - q;
                        if (abs(d.x) > 12 || abs(d.z) > 12) continue;
                        float gap = group == 0 && c.track >= 0 ? 9.8f : 5.23f;
                        if (dot(d, d) < gap * gap) {
                            taken = true;
                            break;
                        }
                    }
                    if (taken) continue;
                    Vehicle c;
                    int draw = city.next() % 32;
                    c.kind = draw < 5 ? TAXI : draw < 25 ? 1 + draw % 5
                              : draw < 28 ? PICKUP
                              : draw < 30 ? CONVERTIBLE
                                          : TRUCK;
                    if (paintChoices(c.kind) > 1) c.paint = city.next() % paintChoices(c.kind);
                    if (k % 6 == 2) c.kind = (k % 12 == 2) ? SPORTBIKE : CRUISER;
                    if (group == 0) {
                        if (k % 29 == 1) c.kind = PATROL;
                        if (k % 29 == 5) c.kind = MOTORCOP;
                        c.track = s.line;
                        c.dist = s.along;
                        c.speed = c.cruise = 8.58f + (city.next() % 9) * .633f;
                        c.place(routes[c.track]);
                        if (solidCar(c.p, c.yaw)) continue;
                    } else {
                        const auto& lane = ny.lanes[s.line];
                        V f = lane.f * (lane.two ? s.along : 1.f);
                        if (!curbSpace(q, f)) continue;
                        c.p = q;
                        c.yaw = heading(f);
                    }
                    if (id < 0) {
                        id = (int)cars.size();
                        cars.emplace_back();
                    }
                    cars[id] = std::move(c);
                }
                used++;
            }
        }
    }
    checkTraffic = 0;
    vehicles.index(cars);
    walkers.index(people);
}

void Street::footpath(V a, V b, int count) {
    for (int j = 0; j < count; j++) {
        Civilian w;
        w.id = people.size() + 1;
        w.from = a;
        w.to = b;
        w.p = mix(a, b, (j + .5f) / count);
        V start = freeOrigin(w.p, unit((b - a).flat()));
        w.from += start - w.p;
        w.to += start - w.p;
        w.p = start;
        if (len((w.from - w.to).flat()) < 2.5f) {
            w.idle = .68f;
            w.combat.stride = 0;
        }
        if (w.id % 2 == 0) std::swap(w.from, w.to);
        w.p.y = floorLevel(w.p);
        w.yaw = heading(w.to - w.p);
        w.phase = fmodf(w.id * 1.57f, TAU);
        w.speed = 1.09f + .108f * (w.id % 6);
        people.push_back(w);
    }
}

void Street::parked(V p, V dir, int kind) {
    Vehicle c;
    int variants = paintChoices(kind);
    c.paint = variants > 1 ? int(abs(p.x * 7.f + p.z * 13.f)) % variants : 0;
    c.p = p;
    c.p.y = floorLevel(p);
    c.yaw = heading(dir);
    c.kind = kind;
    cars.push_back(c);
}

void Street::circuit(vector<V> corners, int count, bool police) {
    int id = routes.size();
    routes.emplace_back(corners);
    for (int j = 0; j < count; j++) {
        Vehicle car;
        car.track = id;
        car.kind = j == 0 && police ? PATROL : (j + id * 5) % 6;
        car.paint = int((j * 7 + id * 3) % paintChoices(car.kind));
        if (j > 1 && (j + id) % 7 == 4) car.kind = (id % 2) ? CRUISER : SPORTBIKE;
        if (j > 2 && (j + id) % 9 == 4) car.kind = (id % 2) ? PICKUP : TRUCK;
        if (j == 2 && police) car.kind = MOTORCOP;
        car.dist = routes.back().length * (j + .13f + fmodf(id * .367f, .71f)) / count;
        car.speed = car.cruise = 8.5f + ((j * 3 + id) % 9) * .72f;
        car.place(routes.back());
        bool clear = true;
        for (auto& v : cars)
            if (len(v.p - car.p) < 5) clear = false;
        if (clear) cars.push_back(car);
    }
}

namespace {
// Signal timing (seconds). A full cycle is 2*(green+amber) ~= 26s;
// the amber is short enough that a braking queue still clears.
constexpr float signalGreen = 10.f, signalAmber = 3.f;
// How far a circuit car stops before its stop line and how far ahead
// it starts planning the stop. Cars already past the line keep going.
constexpr float stopSetback = 5.6f, signalLookahead = 34.f;
// Nothing may stop inside the junction box: once a car is within this
// distance past its stop line it must clear the crossing.
constexpr float boxClear = 14.f;
// A car held at red this long creeps through a clear box; anything
// worse belongs to the gridlock watchdog.
constexpr float redWaitLimit = 22.f, lightCrawl = 1.7f;
} // namespace

void Street::buildSignals() {
    signals.clear();
    for (float ax : avenues)
        for (float cz : crossStreets) {
            Signal s;
            s.center = {ax, 0, cz};
            s.phase = (int(signals.size()) & 1);
            s.clock = (signals.size() % 5) * 3.1f;
            signals.push_back(std::move(s));
        }
    // Attach every approach of every circuit that crosses the grid.
    // Points that sit on a crossing street or avenue are approached
    // head-on only by circuits running along that street, so a stop is
    // recorded for each circuit point near the intersection centre.
    for (int t = 0; t < (int)routes.size(); t++) {
        const auto& path = routes[t];
        // The long river-crossing connector runs on the bridge deck and
        // through town; stop-and-go signals would back a queue onto the
        // span, so only compact downtown loops are signalised.
        float loX = 1e6f, hiX = -1e6f;
        for (auto& pt : path.path) {
            loX = min(loX, pt.x);
            hiX = max(hiX, pt.x);
        }
        if (hiX - loX > 400.f) continue;
        for (auto& s : signals) {
            float at = path.closest(s.center);
            V on = path.point(at);
            if (len(on - s.center) > 9.f) continue;
            V travel = unit(path.point(at + 2.f) - path.point(at - 2.f));
            int axis = abs(travel.z) > abs(travel.x) ? 0 : 1; // NS vs EW
            float stop = at - stopSetback;
            if (stop < 0) stop += path.length;
            s.stops.push_back({t, stop, axis, at});
        }
    }
    // Drop signals nothing approaches (keeps the head count honest).
    vector<Signal> kept;
    for (auto& s : signals)
        if (s.stops.size() >= 2) kept.push_back(std::move(s));
    signals = std::move(kept);
}

int Street::signalAt(const Signal& s, int axis) const {
    bool greenNow = (s.phase == 0) == (axis == 0);
    float cycle = 2 * (signalGreen + signalAmber);
    float t = fmodf(s.clock, cycle);
    if (!greenNow) t = fmodf(t + signalGreen + signalAmber, cycle);
    if (t < signalGreen) return 2;
    if (t < signalGreen + signalAmber) return 1;
    return 0;
}

void Street::trafficSignal(Vehicle& c, int index, float& desired) {
    if (c.track < 0 || c.chasing) return;
    // Patrols run the lights too, but only their circuit cars obey.
    bool held = false;
    for (const auto& s : signals) {
        if (len(s.center - c.p) > 90.f) continue;
        for (const auto& stop : s.stops) {
            if (stop.track != c.track) continue;
            const auto& path = routes[c.track];
            float ahead = stop.dist - c.dist;
            if (ahead < 0) ahead += path.length; // wrapped stop line
            // Inside the box (just crossed the line, 'ahead' wrapped to
            // near the full lap): keep clearing the junction whatever
            // the aspect. Stopping mid-crossing is what locks the grid.
            if (ahead > path.length - boxClear) {
                // Stopped inside the box? You have priority; clear it
                // at crawl speed (cross traffic yields to you via the
                // forecast tie-break). Waiting in the box is never legal.
                if (c.speed < .4f) {
                    c.redWait += step;
                    desired = min(desired, lightCrawl + min(2.f, c.redWait * .4f));
                    c.stopLight = max(c.stopLight, .4f);
                } else {
                    c.redWait = 0;
                }
                held = true;
                continue;
            }
            bool green = signalAt(s, stop.axis) == 2;
            if (ahead > signalLookahead) continue;
            // Enter-on-green discipline: don't enter a green box you
            // cannot clear. The test below catches the queued ones.
            if (green && ahead > 16.f) continue;
            if (ahead < 2.2f && c.speed > 3.5f) continue; // committed
            // The box ahead is occupied: no entering it on any aspect
            // (green included), or cross traffic locks around the
            // stopped car. Hold at the line until it clears — the
            // exit-block test real controllers use at gridlock.
            // Only cars actually *inside the box* (within the crossing
            // square) count; a car stopped at its own line on the far
            // side must not hold this approach hostage.
            if (index >= 0 && ahead < 16.f) {
                bool blocked = false;
                vehicles.around(s.center, 13.f, [&](int k) {
                    if (k == index) return;
                    const auto& o = cars[k];
                    if (o.track < 0 && k != controlled && !o.occupied()) return;
                    V d = o.p - s.center;
                    if (abs(d.x) < 10.5f && abs(d.z) < 10.5f) {
                        // Inside the square. A moving car (or one past
                        // its own line, clearing) is on its way out and
                        // does not block. A car stopped inside with
                        // redWait running *does* — and crucially the
                        // deadlock creep gives it the highest priority.
                        if (o.speed > 1.2f) blocked = true;
                        else if (o.redWait > 0) blocked = true;
                        else if (o.redWait <= 0 && o.track >= 0) {
                            // Stopped inside without a wait running:
                            // it is queued behind something; hold.
                            blocked = true;
                        }
                    }
                });
                if (blocked) {
                    held = true;
                    if (c.speed < .4f && ahead < 9.f) c.redWait += step;
                    else if (c.speed >= .4f) c.redWait = 0;
                    float room = max(0.f, ahead - 3.2f);
                    desired = min(desired, sqrtf(2.f * 3.1f * room));
                    if (ahead < 6.f && c.speed < 1.f) c.stopLight = max(c.stopLight, .5f);
                    return;
                }
            }
            if (green) continue; // green and clear: roll on
            held = true;
            if (c.speed < .4f && ahead < 9.f) {
                c.redWait += step;
                if (c.redWait > redWaitLimit) {
                    // Held past a full cycle: creep once through a
                    // clear box instead of sitting at red forever. The
                    // forecast brake still stops us for cross traffic.
                    desired = min(desired, lightCrawl);
                    c.stopLight = max(c.stopLight, .4f);
                    return;
                }
            } else {
                c.redWait = 0;
            }
            // Comfortable-decay braking curve into the stop line.
            float room = max(0.f, ahead - 3.2f);
            desired = min(desired, sqrtf(2.f * 3.1f * room));
            if (ahead < 6.f && c.speed < 1.f) c.stopLight = max(c.stopLight, .5f);
            return;
        }
    }
    if (!held) c.redWait = 0;
}

void Street::relieveGridlock(const Pose& player) {
    constexpr float jamLimit = 18.f;      // s effectively stationary
    constexpr float moveEpsilon = 3.2f;   // m travelled to count as free
    constexpr float despawnRange = 240.f; // never vanish in the player's face
    for (int i = 0; i < (int)cars.size(); i++) {
        auto& c = cars[i];
        if (i == controlled || c.track < 0 || c.chasing || c.medic >= 0 ||
            c.occupied() == false || c.stolen || c.officer >= 0 || c.merge >= 0)
            continue;
        if (!c.jamAnchored) {
            c.jamAnchor = c.p;
            c.jamTime = 0;
            c.jamAnchored = true;
            continue;
        }
        // Waiting at a red light (or creeping through one) is legal;
        // it must not count toward the gridlock timeout — unless the
        // car is stopped inside a signalised square, where stillness
        // blocks every approach and priority must break the tie.
        bool inBox = false;
        if (c.speed < .6f) {
            for (const auto& s : signals) {
                if (len(s.center - c.p) > 24.f) continue;
                V d = c.p - s.center;
                if (abs(d.x) < 10.5f && abs(d.z) < 10.5f) inBox = true;
            }
        }
        if (inBox) {
            const auto& path = routes[c.track];
            float at = c.dist + 2.2f;
            if (at > path.length) at -= path.length;
            V spot = path.point(at);
            if (!solidCar(spot, c.yaw)) {
                c.dist = at;
                c.speed = max(c.speed, 1.4f);
                c.place(path);
            }
            c.jamAnchor = c.p;
            c.jamTime = 0;
            c.redWait = min(c.redWait, 1.f);
            continue;
        }
        if (c.redWait > 0) {
            c.jamAnchor = c.p;
            c.jamTime = 0;
            continue;
        }
        if (len(c.p - c.jamAnchor) > moveEpsilon) {
            c.jamAnchor = c.p;
            c.jamTime = 0;
            continue;
        }
        c.jamTime += step;
        if (c.jamTime < jamLimit) continue;
        // Stuck solid. Try to pop the car onto a clear stretch of its
        // own circuit, out of everyone's sight near the player.
        const auto& path = routes[c.track];
        bool moved = false;
        for (int tryN = 0; tryN < 24 && !moved; tryN++) {
            float at = fmodf(c.dist + path.length * (.3f + .29f * tryN), path.length);
            V spot = path.point(at);
            if (len(spot - player.p) < despawnRange) continue;
            if (solidCar(spot, heading(path.point(at + 1.f) - path.point(at - 1.f)))) continue;
            bool nearCar = false;
            vehicles.around(spot, 12.f, [&](int k) {
                if (k != i && len(cars[k].p - spot) < 8.5f) nearCar = true;
            });
            if (nearCar) continue;
            c.dist = at;
            c.speed = max(c.speed, 2.f);
            c.rig.laneOffset = {};
            c.place(path);
            c.jamAnchor = c.p;
            c.jamTime = 0;
            moved = true;
        }
        if (moved) continue;
        // Nowhere clear to go: if it is far from the player, just take
        // it off the road; the streamer will respawn traffic here.
        if (len(c.p - player.p) > despawnRange && c.track >= city.first) {
            c.track = -1;
            c.speed = c.cruise = 0;
            c.p = {c.p.x, -60.f, c.p.z};
            c.jamAnchored = false;
            c.jamTime = 0;
        } else {
            // Jammed in front of the player with no exit: creep the
            // most patient car forward a car length rather than
            // leaving a statue. crawlTime is honoured by anticipateTurns.
            if (i < (int)forecast.size()) forecast[i].crawlTime = 1.2f;
            c.jamTime = 0;
            c.jamAnchor = c.p;
        }
    }
}

void Street::start() {
    controlled = -1;
    cars.clear();
    routes.clear();
    signals.clear();
    signalClock = 0;
    people.clear();
    hornDelay = 0;
    vehicles.links.clear();
    walkers.links.clear();
    people.reserve(430);
    city = StreetLife{};
    ems = Ems{};
    forecast.clear();
    checkTraffic = 0;
    parked({-3.43f, 0, 28.37f}, -X, COUPE);
    parked({10, 0, 28.39f}, -X, TAXI);
    parked({4.6f, 0, 24.1f}, -Z, SPORTBIKE);
    parked({-9.2f, 0, 39.5f}, X, CRUISER);
    parked({-61.f, 0, -48.7f}, X, SPORTBIKE);
    parked({-325.63f, 0, 7}, -Z, CRUISER);
    parked({-410.f, 0, 39.5f}, X, SPORTBIKE);
    parked({-29.62f, 0, -71}, Z, TOWNCAR);
    for (int i = 0; i < (int)avenues.size(); i++) {
        float x = avenues[i];
        for (float z : {-84.f, -18.f, 61.f}) {
            int k = (i + int(z) + 120) % 6;
            float s = (k % 2) ? 1 : -1;
            parked({x + s * 5.63f, 0, z}, Z * (-s), k);
        }
        for (int j = 0; j < 3; j++)
            for (int sign : {-1, 1}) {
                float a = crossStreets[j] + 11, b = crossStreets[j + 1] - 11;
                footpath({x + 10.56f * sign, 0, a}, {x + 10.56f * sign, 0, b}, i == 2 || i == 3 ? 2 : 3);
            }
    }
    for (float x : {-478.f, -412.f, -375.f, -306.f, -67.f, 54.f, 100.f}) {
        if (x != -306.f && x != -67.f) parked({x, 0, 39.59f}, X, int(x + 501) % 6);
        parked({x, 0, -59.68f}, -X, int(x + 523) % 6);
    }
    for (int i : {0, 1, 3, 4, 5}) {
        for (float z : {-64.56f, 44.56f, 91.5f})
            footpath({avenues[i] + 12, 0, z}, {avenues[i + 1] - 12, 0, z}, 2);
    }
    footpath({1.54f, 0, 24.94f}, {1.68f, 0, 25.47f}, 1);
    footpath({6.92f, 0, -33}, {6.92f, 0, 24}, 4);
    footpath({-6.65f, 0, -39}, {-6.65f, 0, 24}, 4);
    for (int i : {-1, 1}) footpath({-302, 0, crossing + 8.64f * i}, {-103, 0, crossing + 8.64f * i}, 4);
    // A continuous two-way connection between the two street grids.
    // (Length > 1400m, so buildSignals leaves this connector unsignalised.)
    circuit({{-445, 0, 31.36f}, {-445, 0, 36.64f}, {104, 0, 36.64f}, {104, 0, 31.36f}}, 15, true);
    auto loop = [&](float a, float b, float u, float v, int count, bool reverse, bool cop) {
        float t = reverse ? -2.54f : 2.54f;
        vector<V> corners = {{a + t, 0, u + t}, {b - t, 0, u + t}, {b - t, 0, v - t}, {a + t, 0, v - t}};
        if (reverse) std::reverse(corners.begin(), corners.end());
        circuit(corners, count, cop);
    };
    loop(-24, 24, -54, 102, 7, false, true);
    loop(-24, 88, -108, 102, 9, true, true);
    loop(-88, 88, -54, 34, 6, false, false);
    loop(-88, 24, -108, 102, 7, true, false);
    loop(-88, 88, -108, -54, 6, false, false);
    loop(-464, -320, -108, 102, 10, true, true);
    loop(-395, -320, -54, 102, 6, false, true);
    loop(-464, -320, -54, 34, 6, false, false);
    buildSignals();
}

bool Street::walkClear(V p, float clearance, bool indexed) const {
    if (hardObstacle(p, clearance, .38f)) return false;
    auto blocks = [&](const Vehicle& c) {
        V v = p - c.p;
        if (abs(v.x) > 3.2f || abs(v.z) > 3.2f) return false;
        V f = c.facingDir();
        return abs(dot(v, f)) < c.halfLength() + .07f + clearance &&
               abs(dot(v, rightOf(f))) < c.halfWidth() + .028f + clearance;
    };
    // During a foot search the grid was just built in traffic(). Leave
    // room for vehicles moving within this tick. Spawns use a full check.
    if (indexed && vehicles.links.size() == cars.size()) {
        bool clear = true;
        vehicles.around(p, 5.f, [&](int i) {
            if (blocks(cars[i])) clear = false;
        });
        return clear;
    }
    for (auto& c : cars)
        if (blocks(c)) return false;
    return true;
}

bool Street::canWalk(V p, V q) const {
    V v = (q - p).flat();
    int n = int(len(v) * 3.5f) + 1;
    float h = ground(p);
    for (int i = 1; i <= n; i++) {
        V spot = p + v * (float(i) / n);
        if (!walkClear(spot, .36f, true)) return false;
        float y = ground(spot);
        if (y - h > .37f || h - y > .64f) return false;
        h = y;
    }
    return true;
}

V Street::footRoute(V p, V goal) const {
    p = p.flat();
    goal = goal.flat();
    if (len(goal - p) > 26) goal = p + unit(goal - p) * 26;
    if (canWalk(p, goal)) return goal;
    constexpr int W = 63, N = W * W, start = N / 2;
    auto pos = [&](int id) { return p + V(id % W - W / 2, 0, id / W - W / 2) * .85f; };
    std::array<float, N> cost;
    cost.fill(1e8f);
    cost[start] = 0;
    std::array<int, N> parent{};
    std::priority_queue<std::pair<float, int>> queue;
    queue.push({-len(p - goal), start});
    float bestGap = len(p - goal);
    int best = start;
    int visits = 0;
    while (!queue.empty() && ++visits <= 480) {
        int i = queue.top().second;
        queue.pop();
        V a = pos(i);
        float gap = len(a - goal);
        if (gap < bestGap) {
            bestGap = gap;
            best = i;
        }
        if (gap < .71f) break;
        for (int d : {W, -W, 1, -1, W + 1, W - 1, 1 - W, -1 - W}) {
            int k = i + d;
            if (k < 0 || k >= N || abs(k % W - i % W) > 1) continue;
            V b = pos(k);
            float next = cost[i] + len(b - a);
            if (next >= cost[k] || !canWalk(a, b)) continue;
            cost[k] = next;
            parent[k] = i;
            queue.push({-next - 1.11f * len(goal - b), k});
        }
    }
    for (int i = best; i != start; i = parent[i]) {
        V q = pos(i);
        if (len(p - q) < 6.3f && canWalk(p, q)) return q;
    }
    return p;
}

bool Street::parkingRoom(const Vehicle& c, V at) const {
    V a = c.facingDir(), b = rightOf(a);
    for (auto& other : cars) {
        V d = other.p - at;
        if (&other == &c || dot(d, d) > 27) continue;
        V u = other.facingDir(), v = rightOf(u);
        auto separate = [&](V axis) {
            float extent =
                (c.halfLength() + .08f) * abs(dot(a, axis)) + (other.halfLength() + .08f) * abs(dot(u, axis)) +
                (c.halfWidth() + .058f) * abs(dot(b, axis)) + (other.halfWidth() + .058f) * abs(dot(v, axis));
            return abs(dot(axis, d)) > extent + .075f;
        };
        if (!separate(a) && !separate(b) && !separate(u) && !separate(v)) return false;
    }
    return true;
}

bool Street::dispatchOnFoot(int carIndex, V target) {
    Vehicle& c = cars[carIndex];
    V side = rightOf(c.facingDir());
    c.doorSide = sign(dot(target - c.p, side));
    if (!walkClear(doorSpot(c), .375f)) c.doorSide *= -1;
    if (!walkClear(doorSpot(c), .375f)) return false;
    if (c.officer < 0) {
        c.officer = (int)people.size();
        people.emplace_back();
    }
    Civilian& w = people[c.officer];
    w = Civilian{};
    // An armoured van drops a SWAT officer: tougher and carrying a rifle.
    if (c.swat) {
        w.swat = true;
        w.health = 190.f;
        w.fire = .5f;
    }
    w.patrol = carIndex;
    w.id = c.officer + 1;
    w.mode = LEAVING;
    w.yaw = c.yaw;
    w.p = c.p;
    w.phase = 0;
    c.driven = false;
    c.speed = 0;
    c.brake = .65f;
    c.stuck = 0;
    c.door = 0;
    return true;
}

void Street::snapshot(Pose& p) const {
    p.scene.clear();
    p.signals.clear();
    if (!signals.empty()) {
        // One head per approach, on the corner the driver reads it from:
        // far-right at each stop line, facing back along the travel axis.
        for (const auto& s : signals) {
            for (const auto& stop : s.stops) {
                V on = routes[stop.track].point(stop.dist + stopSetback);
                V travel = unit(routes[stop.track].point(stop.dist + stopSetback + 2.f) -
                                 routes[stop.track].point(stop.dist + stopSetback - 2.f));
                V corner = on - travel * (stopSetback + 2.2f) + rightOf(travel) * 9.4f;
                corner.y = floorLevel(corner);
                if (len(corner - p.p) > 170.f) continue;
                p.signals.push_back({corner, -travel, signalAt(s, 0), signalAt(s, 1)});
            }
        }
    }
    for (int i = 0; i < (int)cars.size(); i++) {
        auto& c = cars[i];
        if (c.hidden || controlled == i || len(c.p - p.p) > 157) continue;
        p.scene.push_back({c.p,
                           c.yaw,
                           c.wheel,
                           c.chasing || (c.medic >= 0 && c.medic < Ems::units && ems.active(c.medic))
                                                              ? 2.f
                           : (c.brake > 0 || c.stopLight > 0) ? -1.f
                                                              : 0.f,
                           c.kind,
                           i,
                           c.rig.state,
                           {},
                           {},
                           c.door,
                           0,
                           c.occupied() || c.occupiedHidden,
                           c.fallen});
        p.scene.back().swat = c.swat;
        p.scene.back().paint = c.swat ? kSwatPaint : c.paint;
        // Headlights burn only while someone is driving: parked, towed
        // and driverless cars stay dark, spilled motorcycles included.
        p.scene.back().lightsOn = c.occupied() && !c.fallen && !c.spill;
    }
    for (auto& w : people)
        if (!w.hidden && w.mode != SEATED && len(w.p - p.p) < 58) {
            p.scene.push_back({w.p,
                               w.yaw,
                               w.phase,
                               0,
                               w.patrol >= 0 ? -2 : -1,
                               w.id,
                               {},
                               w.combat,
                               w.fall > 0 ? std::make_shared<const Bones>(w.rag.points) : Skeleton{},
                               0,
                               w.running,
                               false,
                               {},
                               w.fall > 0 ? w.helmet : -1});
            p.scene.back().thug = w.thug;
        }
    // Crews and stretchers are drawn from the unit state; they never collide.
    for (int u = 0; u < Ems::units; u++) {
        const auto& m = ems.unit[u];
        if (m.phase != Ems::LOADING || !m.crewOut || m.car < 0 || len(m.stretcher - p.p) > 58) continue;
        V d = m.heading;
        float yaw = heading(d);
        p.scene.push_back({m.stretcher, yaw, 0, 0, -4, 60000 + u * 4 + 2});
        for (int k = 0; k < 2; k++) {
            float end = k ? -1.f : 1.f;
            V at = m.stretcher + d * (1.16f * end) + rightOf(d) * (k ? .07f : -.07f);
            at.y = floorLevel(at);
            p.scene.push_back({at, yaw, m.stride + k * 1.3f, 0, -3, 60000 + u * 4 + k});
        }
    }
}

int Street::nearest(V p, bool motoOnly) const {
    float distance = motoOnly ? 6.5f : 4.37f;
    int id = -1;
    for (int i = 0; i < (int)cars.size(); i++) {
        if (i == controlled || (motoOnly && !motorbike(cars[i].kind))) continue;
        float d = len(p - cars[i].p);
        if (d < distance) {
            distance = d;
            id = i;
        }
    }
    return id;
}

void Street::driverOut(int carIndex) {
    if (carIndex < 0 || carIndex >= (int)cars.size()) return;
    Vehicle& car = cars[carIndex];
    int spare = -1, displaced = 0;
    for (int i = 0; i < (int)people.size(); ++i) {
        const auto& w = people[i];
        if (!w.displaced) continue;
        ++displaced;
        if (w.fall == 0 && !w.aggro && !w.injured && len(w.p - car.p) > 84.f) spare = i;
    }
    if (displaced < 64)
        spare = -1;
    else if (spare < 0)
        return;
    V d = rightOf(car.facingDir());
    if (hardObstacle(car.p - d * 1.68f, .3f)) d = -d;
    V p = car.p.flat() - d * 1.65f, q = p - d * 7;
    if (!withinWorld(q, .3f)) q = p + car.facingDir() * 7;
    if (spare < 0) {
        spare = int(people.size());
        people.emplace_back();
    }
    Civilian& w = people[spare];
    w = Civilian{};
    w.id = spare + 1;
    w.displaced = true;
    w.yaw = heading(q - p);
    w.p = p;
    w.p.y = floorLevel(w.p);
    w.to = q;
    w.from = p;
    w.panic = 3;
    w.driverOf = carIndex;
    // The driver has left: the car is driverless from here on. It tows
    // once this civilian is well clear (see traffic()), unless the
    // player has taken it (stolen cars never tow).
    car.driven = false;
    car.speed = 0;
}

void Street::rageEject(int carIndex, V player) {
    if (carIndex < 0 || carIndex >= (int)cars.size()) return;
    Vehicle& c = cars[carIndex];
    if (c.kind == AMBULANCE || c.medic >= 0 || c.chasing || c.stolen || c.officer >= 0 || motorbike(c.kind))
        return;
    // Reuse the displaced-driver spawn, then ignite them.
    driverOut(carIndex);
    for (auto& w : people)
        if (w.displaced && w.driverOf == carIndex && !w.injured) {
            w.aggro = 8.f;
            w.yaw = heading(player - w.p);
            return;
        }
}

void Street::knockDown(Civilian& w, V impulse, bool serious) {
    Bones pose = pedestrianBones(w.id, w.phase, w.combat, w.running, w.patrol >= 0);
    V direction = unit(impulse.flat());
    w.rag.launch(
        placed(pose, humanFrame(w.p, w.yaw, w.combat)), impulse + Y * limit(len(impulse) * .399f, 1.4f, 5.12f),
        -rightOf(direction) * limit(len(impulse) * .81f, 3.43f, 8.f) + direction * (w.id % 2 ? 2.6f : -2.6f));
    w.fall = 2.52f;
    w.startle = w.escapeTime = w.idle = w.planTime = w.blockedTime = 0;
    w.witness = false;
    w.aggro = w.swing = w.stun = w.running = 0;
    w.combat = {};
    w.health = 100;
    w.impulse = {};
    w.injured = serious;
    w.carried = false;
    w.medic = -1;
    w.down = 0;
}

void Street::pedestrians() {
    if (vehicles.links.size() != cars.size()) vehicles.index(cars);
    if (walkers.links.size() != people.size()) walkers.index(people);
    for (auto& w : people) {
        // Patients aboard an ambulance and retired slots stay out of the street.
        if (w.mode == SEATED) continue;
        if (w.fall > 0 && w.injured) {
            // Serious casualties stay down. The ragdoll settles, then sleeps
            // until a crew lifts it; the stretcher drives the bones directly.
            w.down += step;
            w.fall = max(.62f, w.fall - step);
            if (!w.carried && w.down < 4.5f) {
                w.rag.tick(FallWorld(w.rag.points[BELLY], cars));
                w.p = middle(w.rag.points, HIP);
                w.p.y = floorLevel(w.p);
            }
            continue;
        }
        if (w.fall > 0) {
            w.fall = max(0.f, w.fall - step);
            if (w.fall > .61f) {
                w.rag.tick(FallWorld(w.rag.points[BELLY], cars));
                w.p = middle(w.rag.points, HIP);
                w.p.y = floorLevel(w.p);
                if (w.fall <= .61f + step) w.p = recoverySpot(w.p, cars);
            } else {
                Bones up =
                    placed(pedestrianBones(w.id, w.phase, {}, 0, w.patrol >= 0), facing(w.p, forward(w.yaw)));
                standUp(w.rag, up, w.fall);
                if (!w.fall) w.panic = 2.9f;
            }
            continue;
        }
        if (w.aggro > 0 || (w.patrol >= 0 && w.mode != RELEASED)) continue;
        bool hunt = false;
        if (w.thug) {
            // Thugs loiter until a cyclist approaches, then run to cut them
            // off ahead of their line; contact stops the rider, and once
            // the player is on foot the rival-fight system takes over.
            w.thugCool = max(0.f, w.thugCool - step);
            V toRider = playerAt - w.p;
            float gap = len(toRider.flat());
            if (w.thugCool <= 0 && playerCyclist && playerSpeed > 1.5f && gap < 28.f && gap > 1.1f) {
                // Cut the line: aim where the rider will be, not where they are.
                hunt = true;
                w.startle = w.idle = w.escapeTime = 0;
                w.panic = 2.4f;
                w.to = playerAt + capped(playerVel.flat() * .55f, 7.f);
                w.from = w.p;
                w.waypoint = w.to;
                w.planTime = 0;
            } else if (w.thugCool <= 0 && !playerCyclist && gap < 9.f && w.fall <= 0.f && !w.aggro) {
                // Square up — but only after a breather since the last grab.
                // Setting thugCool when the grab lands (in Game) stops a
                // knocked-off rider being re-engaged the instant they stand:
                // that instant re-aggro + instant swing was the stunlock (#33).
                w.aggro = 6.f;
                w.delay = 1.1f;  // wind-up before the first punch
            }
        }
        bool shocked = w.startle > 0, flee = w.escapeTime > 0;
        w.startle = max(0.f, w.startle - step);
        float watch =
            shocked || w.witness || flee ? limit(angleDiff(heading(w.alarm - w.p), w.yaw), -.72f, .72f) : 0;
        w.combat.glance = mix(w.combat.glance, watch, follow(11, step));
        w.idle = max(0.f, w.idle - step);
        w.panic = max(0.f, w.panic - step);
        w.combat.flinch = mix(w.combat.flinch, shocked ? 1.f : 0.f, follow(shocked ? 26.f : 10.f, step));
        if (shocked || w.idle > 0) {
            if (shocked || w.witness) {
                float face = heading(w.alarm - w.p);
                w.yaw += angleDiff(face, w.yaw) * follow(14, step);
            }
            w.combat.stride = mix(w.combat.stride, 0, follow(18, step));
            w.running = mix(w.running, 0, follow(16, step));
            continue;
        }
        w.witness = false;
        w.escapeTime = max(0.f, w.escapeTime - step);
        w.planTime -= step;
        if (len((w.to - w.from).flat()) < 2.5f && !flee && !hunt) {
            if (!newWalk(w, unit((w.from - w.to).flat()))) {
                w.idle = .8f;
                w.combat.stride = 0;
                continue;
            }
        }
        if (!flee && len((w.to - w.p).flat()) < .09f) {
            std::swap(w.from, w.to);
            w.planTime = 0;
            w.idle = w.panic > 0 ? 0 : .21f + (w.id % 5) * .077f;
        }
        V course = unit((w.to - w.p).flat());
        if (flee) {
            V away = unit((w.p - w.alarm).flat());
            if (len(away) < .05f) away = forward(w.yaw);
            if (dot(away, course) < 0) {
                std::swap(w.from, w.to);
                course = unit((w.to - w.p).flat());
            }
            // Spread out rather than running single-file. Where possible,
            // follow the sidewalk in the direction away from the crash.
            course = unit(away + course * .48f + rightOf(away) * ((w.id % 5 - 2) * .103f));
        }
        float pace = w.speed * (w.panic > 0 ? 3.21f : 1);
        if (hunt) {
            w.waypoint = w.to;
            w.planTime = 0.f;
        } else if (w.planTime < 0 || len((w.waypoint - w.p).flat()) < .21f) {
            float best = -1e6f;
            int side = (w.id & 1) ? 1 : -1;
            // Check a short fan of candidate paths. A clear first path
            // avoids all extra probes for a normal sidewalk commute.
            for (float angle :
                 {0.f, .45f, -.45f, .91f, -.91f, 1.39f, -1.39f, 1.85f, -1.85f, 2.47f, -2.47f, PI}) {
                V d = forward(heading(course) + angle * side);
                float horizon = min(w.panic > 0 ? 2.36f : 1.35f, flee ? 3.f : len((w.to - w.p).flat()));
                V goal = w.p + d * horizon;
                if (!walkway(goal) || !walkway(mix(w.p, goal, .49f)) || !walkway(mix(w.p, goal, .15f)))
                    continue;
                float score = dot(d, course);
                if (flee && sidewalk(goal)) score += .61f;
                if (score > best) {
                    w.waypoint = goal;
                    best = score;
                }
                if (score > .99f && (!flee || score > 1.5f)) break;
            }
            if (best < -.36f && !flee) {
                if (!newWalk(w, unit((w.from - w.p).flat()))) {
                    w.idle = .42f;
                    w.combat.stride = 0;
                    if (!walkway(w.p)) w.p = recoverySpot(w.p, cars);
                }
                continue;
            }
            if (best < -1.f) {
                w.idle = .21f;
                w.combat.stride = 0;
                continue;
            }
            w.planTime = .19f + .02f * (w.id % 6);
        }
        V dir = unit((w.waypoint - w.p).flat());
        V drift;
        walkers.around(w.p, 1.6f, [&](int index) {
            auto& other = people[index];
            if (&w == &other || other.mode == SEATED) return;
            V gap = (other.p - w.p).flat();
            float d2 = dot(gap, gap);
            if (d2 > 2.25f || dot(gap, dir) < 0) return;
            float side = dot(gap, rightOf(dir));
            if (abs(side) < .67f) {
                // Both oncoming walkers keep right at a head-on meeting.
                float steer = abs(side) < .04f ? 1.f : -sign(side);
                drift += rightOf(dir) * (steer * (1.f - d2 / 2.25f) * (1.f - abs(side) / .67f));
            }
        });
        dir = unit(dir + drift);
        w.yaw += angleDiff(heading(dir), w.yaw) * follow(w.panic > 0 ? 18.f : 12.f, step);
        float alignment = limit(dot(dir, forward(w.yaw)) * 1.4f);
        V next = w.p + dir * (step * pace * alignment);
        float travel = 0;
        if (walkway(next) || (hunt && !hardObstacle(next, .32f) && ny.land(next))) {
            travel = len((next - w.p).flat());
            w.p = next;
            w.p.y = floorLevel(next);
        } else {
            w.planTime = 0;
            w.blockedTime += step;
            if (w.blockedTime > .21f) {
                // A moving vehicle can box a walker into a curb.
                if (!walkway(w.p)) w.p = recoverySpot(w.p, cars);
                if (!flee && !newWalk(w, -dir)) w.idle = .41f;
                w.blockedTime = 0;
            }
        }
        if (travel > .0001f) w.blockedTime = 0;
        w.running = mix(w.running, w.panic > 0 && travel > .0001f ? .95f : 0.f, follow(14, step));
        w.combat.stride = mix(w.combat.stride, limit(travel / (step * pace)), follow(19, step));
        w.phase += travel * mix(4.89f, 2.62f, w.running);
    }
}

void Street::mergePatrol(V player) {
    for (auto& c : cars) {
        if (!policeVehicle(c.kind) || c.chasing || c.track >= 0 || c.stolen || !c.driven) continue;
        if (c.merge < 0) {
            float best = 1e9f;
            for (int i = 0; i < (int)routes.size(); i++) {
                auto& lane = routes[i];
                float s = lane.closest(c.p.flat());
                V along = unit(lane.point(s + 1) - lane.point(s));
                float cost = len(lane.point(s) - c.p.flat()) + 4 * (1 - dot(along, c.facingDir()));
                if (cost < best) {
                    c.merge = i;
                    c.dist = s + 1.35f;
                    best = cost;
                }
            }
        }
        auto& lane = routes[c.merge];
        V target = lane.point(c.dist);
        float gap = len(target - c.p.flat());
        if ((c.planTime -= step) <= 0) {
            c.waypoint = roads.direction(c.p, target);
            c.planTime = .4f;
        }
        V dir = unit((c.waypoint - c.p).flat());
        if (gap < 1.04f) dir = unit(lane.point(c.dist + .8f) - target);
        c.yaw += limit(angleDiff(heading(dir), c.yaw), -step * 2.48f, step * 2.48f);
        V aim = c.facingDir();
        bool room = len(c.p - player) > 3.3f || dot(aim, player - c.p) < 0;
        for (auto& b : cars)
            if (&b != &c) {
                V delta = b.p - c.p;
                if (len(delta) > 5.1f || dot(aim, delta) <= 0) continue;
                float side = abs(dot(rightOf(aim), delta));
                float clearance = 2.06f + 1.25f * abs(dot(rightOf(aim), b.facingDir()));
                if (side < clearance) room = false;
            }
        if (gap < 1.04f && room && dot(aim, dir) > .97f) {
            c.track = c.merge;
            c.merge = -1;
            c.cruise = 10.7f;
            c.place(lane);
            continue;
        }
        float goal = room && gap >= 1.04f ? min(9.f, gap * 1.75f) * limit(dot(aim, dir)) : 0;
        c.speed += limit(goal - c.speed, -17 * step, 5 * step);
        V next = c.p + aim * c.speed * step;
        if (motorbike(c.kind) ? !hardObstacle(next, .46f, 1.42f) : !solidCar(next, c.yaw)) {
            c.p = next;
            c.p.y = floorLevel(c.p);
            c.wheel += step * c.speed / (motorbike(c.kind) ? motoRadius : .348f);
        } else {
            // Keep the retry interval even if the same obstacle is still there.
            c.speed = 0;
        }
    }
}

void Street::anticipateTurns() {
    if (city.first < 0) return;
    if ((checkTraffic -= step) > 0 && cars.size() == forecast.size()) return;
    checkTraffic = .065f;
    forecast.resize(cars.size());
    for (int i = 0; i < (int)cars.size(); i++) {
        const auto& c = cars[i];
        auto& a = forecast[i];
        a.waiting = -1;
        if (c.track < city.first) {
            a.pause = a.crawlTime = 0;
            continue;
        }
        a.allowed = c.cruise;
        // A car lawfully held at a red keeps accumulating pause, but
        // the creep that pause eventually grants is gated below on
        // signal state; keeping the counter running lets two cars
        // stopped in each other's way resolve by priority instead of
        // freezing forever.
        a.pause = c.speed < .2f ? a.pause + .065f : 0;
        a.crawlTime = max(0.f, a.crawlTime - .065f);
        a.line[0] = c.p;
        auto& path = routes[c.track];
        for (int j = 1; j < 15; j++) a.line[j] = path.point(c.dist + j * 1.36f) + c.rig.laneOffset;
        // Signal queues: a car stopped (or stopping) at a red line
        // holds its forecast at the stop line, so followers behind it
        // queue behind the line instead of nose-to-tail into the box.
        for (const auto& s : signals) {
            bool clear = true;
            for (const auto& stop : s.stops) {
                if (stop.track != c.track) continue;
                float ahead = stop.dist - c.dist;
                if (ahead < 0) ahead += path.length;
                if (ahead > path.length - boxClear) continue; // clearing
                if (ahead > 30.f) continue;
                // Red and the queue ahead is stationary: freeze here.
                if (signalAt(s, stop.axis) != 2) {
                    bool queued = c.speed < .5f && ahead < 14.f;
                    if (queued) {
                        // Hold back at (not past) the stop line: the
                        // forecast points stay on the true future path
                        // so the pairwise test still sees real spacing,
                        // but nobody rolls into the box ahead of us.
                        float hold = c.dist + ahead;
                        for (int j = 1; j < 15; j++)
                            a.line[j] = path.point(min(path.length - .01f, hold - 5.5f + j * .4f));
                        clear = false;
                    }
                }
                break;
            }
            if (!clear) break;
        }
    }
    for (int i = 0; i < (int)cars.size(); i++) {
        const auto& c = cars[i];
        if (c.track < city.first) continue;
        auto& a = forecast[i];
        vehicles.around(c.p, 29.f, [&](int k) {
            if (k <= i || cars[k].track < city.first) return;
            const auto& b = cars[k];
            auto& q = forecast[k];
            V gap = b.p - c.p;
            if (dot(gap, gap) > 29.f * 29.f) return;
            // A crossing car sweeps its nose and tail across the lane.
            // Side-by-side drivers can pass with less clearance.
            float alignment = dot(c.facingDir(), b.facingDir());
            float spacing = 3.f + .83f * (1 - abs(alignment));
            int first = -1, second = -1;
            for (int sum = 0; sum <= 28 && first < 0; sum++) {
                for (int u = max(0, sum - 14); u <= min(14, sum); u++) {
                    int v = sum - u;
                    V diff = a.line[u] - q.line[v];
                    if (dot(diff, diff) < spacing * spacing) {
                        first = u;
                        second = v;
                        break;
                    }
                }
            }
            if (first < 0) return;
            bool wait = first > second;
            auto& behind = wait ? a : q;
            const auto& lead = wait ? b : c;
            float stop = max(0.f, 1.36f * max(first, second) - 3.84f);
            float follow = 0;
            if (min(first, second) == 0 && alignment > .84f) follow = lead.speed * .68f;
            float cap = min(stop * 1.32f, sqrtf(21.f * stop)) + follow;
            if (cap < behind.allowed) {
                behind.allowed = cap;
                behind.waiting = wait ? k : i;
            }
        });
    }
    // If a circle of stationary vehicles is waiting on itself, allow
    // one driver to creep into the widest opening in the intersection.
    // Pedestrian, crash and player braking still take precedence.
    for (int i = 0; i < (int)cars.size(); ++i) {
        auto& a = forecast[i];
        // A car held at a red belongs to its phase, not the deadlock
        // creep — unless it is inside the box, where stillness blocks
        // everyone and priority must break the tie.
        if (cars[i].track < city.first || a.waiting < 0 || a.pause < 1.25f) continue;
        if (cars[i].redWait > 0) {
            bool insideBox = false;
            for (const auto& s : signals) {
                if (len(s.center - cars[i].p) > 24.f) continue;
                V d = cars[i].p - s.center;
                if (abs(d.x) < 10.5f && abs(d.z) < 10.5f) insideBox = true;
            }
            if (!insideBox) continue;
        }
        int k = i, best = -1;
        float space = -1;
        for (int count = 0; count < StreetLife::drivers; ++count) {
            auto& b = forecast[k];
            if (b.waiting < 0 || b.pause < 1.25f) break;
            float gap = 60;
            vehicles.around(cars[k].p, 10.f, [&](int j) {
                if (k == j) return;
                V d = cars[j].p - b.line[1];
                gap = min(gap, dot(d, d));
            });
            if (gap > space) {
                best = k;
                space = gap;
            }
            k = b.waiting;
            if (k == i) {
                forecast[best].crawlTime = 1.4f;
                forecast[best].pause = 0;
                break;
            }
        }
    }
    for (int i = 0; i < (int)forecast.size(); i++) {
        auto& a = forecast[i];
        // Signal-held cars keep their stop until their creep window
        // (redWait past the limit, set in trafficSignal) opens.
        if (a.crawlTime > 0 && cars[i].redWait <= 0) a.allowed = max(a.allowed, 1.94f);
    }
    // Signal queues, pass 2: nobody may roll up behind a red-held car
    // past its nose. A stopped car at a stop line caps every follower
    // behind it at the queue tail.
    for (int i = 0; i < (int)cars.size(); i++) {
        const auto& c = cars[i];
        if (c.track < city.first || c.speed > .6f || c.redWait <= 0) continue;
        auto& a = forecast[i];
        vehicles.around(c.p, 26.f, [&](int k) {
            if (k == i || cars[k].track < city.first || cars[k].redWait > 0) return;
            const auto& b = cars[k];
            auto& q = forecast[k];
            V gap = b.p - c.p;
            if (dot(gap, gap) > 26.f * 26.f) return;
            if (dot(c.facingDir(), b.facingDir()) < .84f) return; // same direction only
            float along = dot(gap, c.facingDir());
            if (along > -26.f && along < -3.8f) {
                float cap = max(0.f, (abs(along) - 5.2f) * 1.1f);
                if (cap < q.allowed) {
                    q.allowed = cap;
                    q.waiting = i;
                }
            }
        });
    }
}

void Street::traffic(const Pose& player) {
    // SWAT identity (#31): keep the reserved black paint on every armoured
    // van, including a stolen one the player is driving — the pose/avatar
    // copy carries paint but no swat flag, and traffic() instances are never
    // re-rolled, so this is the single place the livery is enforced.
    for (auto& c : cars)
        if (c.swat) c.paint = kSwatPaint;
    hornDelay = max(0.f, hornDelay - step);
    // Motorcycles left lying in the roadway jam the lane behind them because
    // traffic treats an unoccupied bike as a stopped obstacle. Once the
    // rider has walked off, queue the bike for the tow sweep (#24).
    for (int k = 0; k < (int)cars.size(); k++) {
        auto& c = cars[k];
        if (k == controlled || !c.abandoned) continue;
        if (c.driven) {
            c.abandoned = 0;
            continue;
        }
        c.abandoned += step;
        if (c.abandoned > 4.f && len((c.p - player.p).flat()) > 16.f) scheduleTow(k);
    }
    // Civilian drivers who bail out and walk away leave their car
    // driverless. driverOut recorded the exact driver -> car link, so tow
    // a car only once its own driver is well clear (or gone), never a
    // merely parked car that happens to be stopped and empty.
    for (const auto& w : people) {
        if (!w.displaced || w.driverOf < 0 || w.injured || w.mode == SEATED) continue;
        const Vehicle& c = cars[w.driverOf];
        if (len((w.p - c.p).flat()) > 40.f) scheduleTow(w.driverOf);
    }
    signalClock += step;
    for (auto& s : signals) s.clock += step;
    mergePatrol(player.p);
    relieveGridlock(player);
    for (int k = 0; k < (int)cars.size(); ++k) {
        auto& c = cars[k];
        if (controlled == k) continue;
        if (dot(c.rig.drift, c.rig.drift) > .0005f) {
            V offset = c.rig.drift * step;
            if (!solidCar(c.p + offset, c.yaw)) {
                c.p += offset;
                c.p.y = floorLevel(c.p);
                if (c.track >= 0) c.rig.laneOffset += offset;
            }
            c.rig.drift *= expf(-3.75f * step);
        }
        if (c.track >= 0 && c.brake <= 0) c.rig.laneOffset *= expf(-2.25f * step);
    }
    vehicles.index(cars);
    walkers.index(people);
    anticipateTurns();
    for (int i = 0; i < (int)cars.size(); i++) {
        auto& c = cars[i];
        c.brake -= step;
        c.stopLight = max(0.f, c.stopLight - step);
        if (i == controlled || c.track < 0 || c.chasing) continue;
        V f = c.facingDir(), right = rightOf(f);
        float desired = c.cruise;
        if (city.first >= 0 && c.track >= city.first) {
            // Account for the arc of an upcoming turn before the front
            // wheels enter the intersection.
            const auto& route = routes[c.track];
            V ahead = unit(route.point(c.dist + 7.2f) - route.point(c.dist + 4.48f));
            float curve = limit(1 - dot(f, ahead), 0.f, 1.f);
            desired = min(desired, mix(14.f, 4.5f, sqrtf(curve)));
        }
        auto yield = [&](V p, float speed, float gap, float width) {
            V d = p - c.p;
            float ahead = dot(f, d);
            if (ahead > .05f && ahead < gap + 11 && abs(dot(d, right)) < width)
                desired = min(desired, max(0.f, (ahead - gap) * 1.39f + speed * .68f));
        };
        if (controlled < 0 && player.p.y - c.p.y < 1.7f) yield(player.p, 0, 3.43f, 1.49f);
        vehicles.around(c.p, 17.4f, [&](int k) {
            if (i == k) return;
            auto& b = cars[k];
            V delta = b.p - c.p;
            if (dot(delta, delta) > 290) return;
            if (city.first >= 0 && c.track >= city.first && b.track >= city.first) return;
            V d = b.facingDir();
            float aligned = dot(f, d);
            if (abs(aligned) > .7f || !b.occupied() || k == controlled)
                yield(b.p, max(0.f, aligned * b.speed), 4.98f, 2.03f);
            else if (dot(delta, f) > 0) {
                float lead = dot(delta, f) / max(3.f, c.speed);
                if (abs(dot(delta + d * (b.speed * lead), right)) < 3.84f &&
                    (k < i || dot(-delta, d) < .4f || b.chasing))
                    desired = min(desired, max(0.f, (dot(delta, f) - 4.4f) * 1.45f));
            }
        });
        if (city.first >= 0 && c.track >= city.first) desired = min(desired, forecast[i].allowed);
        // Road rage: a driver boxed in behind the stopped player for a
        // few seconds gets out angry instead of waiting forever.
        if (controlled >= 0 && c.speed < .3f && desired < .3f) {
            V d = cars[controlled].p - c.p;
            if (dot(d, f) > 0 && dot(d, f) < 9.f && abs(dot(d, right)) < 2.2f &&
                abs(cars[controlled].speed) < .5f) {
                c.stuck += step;
                if (c.stuck > 4.5f) {
                    rageEject(i, player.p);
                    c.stuck = 0;
                }
            } else
                c.stuck = 0;
        }
        trafficSignal(c, i, desired);
        if (c.caution > 0) {
            c.caution = max(0.f, c.caution - step);
            V d = c.hazard - c.p;
            float ahead = dot(d, f), side = abs(dot(d, right));
            if (ahead > -1 && side < 12) {
                // Opposite-lane drivers slow down to look. Keep a
                // larger stopping gap directly behind a wreck.
                desired = min(desired, c.cruise * mix(.36f, .88f, limit(side / 12.f)));
                if (side < 2.87f && ahead > .05f) desired = min(desired, max(0.f, (ahead - 5.42f) * 1.2f));
            }
        }
        // Keep the lane clear while a bystander is crossing or down.
        walkers.around(c.p, 15.5f, [&](int index) {
            const auto& w = people[index];
            if (w.mode == SEATED || w.mode == ENTERING || w.mode == LEAVING) return;
            V d = w.p - c.p;
            if (dot(d, d) > 235) return;
            if (w.fall > 0)
                yield(w.p, 0, 4.4f, 1.94f);
            else if (w.panic > 0 || w.startle > 0 || w.running > .3f) {
                yield(w.p, 0, 3.75f, 1.6f);
                if (w.running > .3f) yield(w.p + forward(w.yaw) * 1.44f, 0, 4.42f, 1.38f);
            }
        });
        if (desired < c.speed - 1.55f) c.stopLight = max(c.stopLight, .36f);
        if (c.brake > 0) desired = 0;
        // In-box priority, applied last so the caution/pedestrian
        // clamps above cannot silently veto it: a car stopped inside
        // a signalised square creeps clear along its route. Applies
        // to every circuit car (downtown fixed circuits live below
        // city.first). Crash braking (c.brake) still wins.
        if (c.track >= 0 && c.speed < .6f && c.brake <= 0) {
            for (const auto& s : signals) {
                if (len(s.center - c.p) > 24.f) continue;
                V d = c.p - s.center;
                if (abs(d.x) < 10.5f && abs(d.z) < 10.5f) {
                    desired = max(desired, 1.1f + min(1.6f, c.redWait * .25f));
                }
            }
        }
        c.speed += limit(desired - c.speed, -15 * step, 4 * step);
        c.dist += c.speed * step;
        c.wheel += c.speed * step / (motorbike(c.kind) ? motoRadius : .348f);
        c.place(routes[c.track]);
    }
}
