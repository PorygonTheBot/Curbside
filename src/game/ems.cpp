// Ambulance fleet: dispatch, staging under fire, stretcher crews and the
// off-screen hospital run. All state lives in Street::Ems.

#include <algorithm>

#include "game/street.h"
#include "physics/ragdoll.h"
#include "world/layout.h"
#include "world/terrain.h"

namespace {

// Gunfire keeps crews back for this long, at least this far from the shooter.
constexpr float quietAfter = 9.f, dangerRadius = 50.f;
// People are drawn within 58 m. A casualty beyond this is out of view and
// simply despawns instead of waiting for a crew.
constexpr float outOfView = 62.f;
// Crews are not called the instant someone falls.
constexpr float callDelay = 2.4f;
// A second casualty this close to the first rides in the same ambulance.
constexpr float sameScene = 30.f;
constexpr float doorsTime = .6f, liftTime = 1.1f, boardTime = .75f, crewPace = 1.9f;

const V parkedAway(-30000, 0, 30000);

struct Hospital {
    const char* name;
    V p;
};

// 1999 receiving hospitals nearest each part of the map.
const Hospital hospitals[] = {{"BELLEVUE HOSPITAL", {2480, 0, -1231}},
                              {"ST CLARE'S HOSPITAL", {300, 0, -3238}},
                              {"ROOSEVELT HOSPITAL", {24, 0, -3820}},
                              {"JERSEY CITY MEDICAL CENTER", {-620, 0, 20}}};

const Hospital& nearestHospital(V p) {
    const Hospital* best = &hospitals[0];
    for (const auto& h : hospitals)
        if (len((h.p - p).flat()) < len((best->p - p).flat())) best = &h;
    return *best;
}

}  // namespace

bool Street::underFire(V p) const {
    return ems.sinceShot < quietAfter && len((p - ems.shotAt).flat()) < dangerRadius;
}

// A driverless NPC car is towed away instead of becoming a permanent
// roadblock. Patrol cars are queued ahead of civilian traffic. Towing
// retires the vehicle slot (parked far away, flagged unoccupied and
// recyclable) once the car is out of view, or after a short delay in
// view, so the street never accumulates abandoned cruisers.
void Street::scheduleTow(int car) {
    if (car < 0 || car >= (int)cars.size() || car == controlled) return;
    const Vehicle& c = cars[car];
    if (c.kind == AMBULANCE || c.medic >= 0 || c.chasing || c.occupied()) return;
    // A bike its rider left behind may still carry the stolen flag; the
    // abandoned timer is what makes it towable (#24).
    if (c.stolen && !c.abandoned) return;
    if (c.officer >= 0 && c.officer < (int)people.size()) {
        const auto& w = people[c.officer];
        if (w.patrol == car && w.mode != SEATED && w.mode != RELEASED && !w.injured) return;
    }
    for (const auto& j : towQueue)
        if (j.car == car) return;
    towQueue.push_back({car, 0.f, policeVehicle(c.kind)});
}

void Street::runTows(V player) {
    // Patrol cars tow first; preserve FIFO within each class.
    std::stable_partition(towQueue.begin(), towQueue.end(),
                          [](const TowJob& j) { return j.police; });
    for (size_t k = 0; k < towQueue.size();) {
        TowJob& job = towQueue[k];
        bool stale = job.car < 0 || job.car >= (int)cars.size() || job.car == controlled;
        if (!stale) {
            Vehicle& c = cars[job.car];
            stale = c.kind == AMBULANCE || c.medic >= 0 || c.chasing || (c.stolen && !c.abandoned) ||
                    c.occupied() ||
                    (c.officer >= 0 && c.officer < (int)people.size() && people[c.officer].patrol == job.car &&
                     people[c.officer].mode != SEATED && people[c.officer].mode != RELEASED &&
                     !people[c.officer].injured);
        }
        if (stale) {
            towQueue.erase(towQueue.begin() + k);
            continue;
        }
        Vehicle& c = cars[job.car];
        job.waited += step;
        bool outOfView = len((c.p - player).flat()) > 62.f;
        bool ready = outOfView || job.waited > 14.f;
        if (!ready) {
            ++k;
            continue;
        }
        // Retire the slot: clear pursuit/traffic linkage and park it far
        // away so streamCity can respawn it as ordinary traffic later.
        bool wasPolice = policeVehicle(c.kind);
        c.track = -1;
        c.merge = -1;
        c.chasing = false;
        c.driven = false;
        c.speed = 0;
        c.brake = 0;
        c.officer = -1;
        c.spill.reset();
        c.fallen.reset();
        c.rig = {};
        c.p = parkedAway;
        c.redeploy = 0;
        if (wasPolice && ems.news.empty()) ems.news = "PATROL CAR TOWED";
        towQueue.erase(towQueue.begin() + k);
    }
}

void Street::discharge(Civilian& w, V player) {
    bool commuter = w.patrol < 0 && !w.displaced && len((w.to - w.from).flat()) > 2.5f;
    if (commuter && len((w.from - player).flat()) > outOfView && walkway(w.from)) {
        Civilian fresh;
        fresh.id = w.id;
        fresh.from = w.from;
        fresh.to = w.to;
        fresh.speed = w.speed;
        fresh.phase = w.phase;
        fresh.p = w.from;
        fresh.p.y = floorLevel(w.from);
        fresh.yaw = heading(w.to - w.from);
        w = fresh;
        return;
    }
    // Officers, displaced drivers and anyone whose sidewalk is in view leave
    // the street. driverOut and the city pool reuse the parked slot.
    w.fall = 0;
    w.injured = w.carried = false;
    w.medic = -1;
    w.aggro = w.panic = w.running = 0;
    w.mode = SEATED;
    w.p = parkedAway;
}

bool Street::stagingPoint(V target, V player, V look, float lo, float hi, V& at, float& yaw) const {
    float best = 1e9f, ideal = (lo + hi) * .5f;
    for (const auto& lane : routes)
        for (float s = 0; s < lane.length; s += 6) {
            V p = lane.point(s);
            float d = len((p - target).flat()), seen = len((p - player).flat());
            if (d < lo || d > hi || seen < 40) continue;
            // Prefer road behind the camera, so the ambulance never pops in.
            bool ahead = dot((p - player).flat(), look) > seen * .25f;
            float cost = abs(d - ideal) + (ahead ? 80.f : 0.f);
            if (cost >= best || underFire(p) || !roads.open(p)) continue;
            V along = unit((lane.point(s + 1) - p).flat());
            if (dot(along, target - p) < 0) along = -along;
            if (solidCar(p, heading(along))) continue;
            bool free = true;
            for (const auto& v : cars)
                if (len((v.p - p).flat()) < 6.f) {
                    free = false;
                    break;
                }
            if (!free) continue;
            best = cost;
            at = p;
            yaw = heading(along);
        }
    return best < 1e9f;
}

int Street::ambulanceCar(int u, V at, float yaw) {
    int index = ems.unit[u].car;
    if (index < 0 || index >= (int)cars.size() || cars[index].medic != u) {
        index = (int)cars.size();
        cars.emplace_back();
    }
    Vehicle& c = cars[index];
    c = Vehicle{};
    c.kind = AMBULANCE;
    c.medic = u;
    c.p = at;
    c.p.y = floorLevel(at);
    c.yaw = yaw;
    c.speed = 7;
    c.driven = true;
    ems.unit[u].car = index;
    vehicles.index(cars);
    return index;
}

float Street::driveUnit(Vehicle& c, Ems::Unit& u, V goal, float stopAt, float cruise, V player, int ignore) {
    float distance = len((goal - c.p).flat());
    c.planTime -= step;
    if (distance >= 7 && (c.planTime <= 0 || (c.planTime < .21f && len((c.waypoint - c.p).flat()) < 2))) {
        c.waypoint = roads.direction(c.p, goal);
        c.planTime = .37f;
    }
    V aim = distance < 7 ? goal : c.waypoint;
    V f = c.facingDir(), r = rightOf(f);
    u.dodge = max(0.f, u.dodge - step);
    // Swing out round a person standing in the road, then rejoin the route.
    if (u.dodge > 0) aim = c.p + f * 4.f + r * (4.f * u.dodgeSide);
    float turn = angleDiff(heading(aim - c.p), c.yaw);
    float desired = min(u.dodge > 0 ? 4.5f : cruise, max(0.f, (distance - stopAt) * 1.7f));
    desired *= limit(1.18f - abs(turn) * .82f, .13f, 1);
    float open = desired, person = 1e9f;
    V standing;
    bool patient = u.blocked > 3.f;
    auto yield = [&](V p, float gap, float width, bool hard = false) {
        V d = (p - c.p).flat();
        float ahead = dot(f, d);
        if (ahead > .05f && ahead < gap + 10 && abs(dot(d, r)) < width) {
            float limit = max(0.f, (ahead - gap) * 1.5f);
            open = min(open, limit);
            if (hard && limit < person) {
                person = limit;
                standing = p;
            }
        }
    };
    // Never push through the player or a body. After waiting a few seconds,
    // nose past stalled traffic and pedestrians the way the patrols do.
    yield(player, 3.7f, 1.7f, true);
    walkers.around(c.p, 15.f, [&](int k) {
        const auto& w = people[k];
        if (k == ignore || w.mode == SEATED) return;
        if (w.fall > 0)
            yield(w.p, 3.1f, 1.5f, true);
        else if (!patient)
            yield(w.p, 2.6f, 1.15f);
    });
    if (person < 1.f && distance > stopAt + 3.f && u.dodge <= 0) {
        if ((u.dodgeWait += step) > 1.f) {
            float side = dot((standing - c.p).flat(), r);
            u.dodgeSide = side > 0 ? -1.f : 1.f;
            if (!roads.open(c.p + f * 3.f + r * (3.f * u.dodgeSide), 1.1f)) u.dodgeSide = -u.dodgeSide;
            u.dodge = 2.6f;
            u.dodgeWait = 0;
        }
    } else if (person >= 1.f)
        u.dodgeWait = 0;
    if (!patient)
        vehicles.around(c.p, 17.f, [&](int k) {
            if (&cars[k] == &c) return;
            yield(cars[k].p, 5.2f, 1.95f);
        });
    if (open < desired - .5f && open < 1.f)
        u.blocked += step;
    else if (!patient)
        u.blocked = max(0.f, u.blocked - step);
    if (u.blocked > 5.5f) u.blocked = 0;
    desired = open;
    float steer = step * 2.5f * limit(abs(c.speed) / 3.f, .3f, 1.f);
    c.yaw += limit(turn, -steer, steer);
    c.speed += limit(desired - c.speed, -15.f * step, 6.5f * step);
    V next = c.p + c.facingDir() * (c.speed * step);
    if (!solidCar(next, c.yaw)) {
        c.p = next;
        c.p.y = floorLevel(c.p);
        c.wheel += c.speed * step / .348f;
        c.stuck = 0;
    } else {
        c.stuck += step;
        c.speed = 0;
        V back = c.p - c.facingDir() * (step * 3.2f);
        if (!solidCar(back, c.yaw))
            c.p = back;
        else if (c.stuck > .22f)
            c.yaw += step * 3.1f;
        if (c.stuck > .75f) {
            c.planTime = 0;
            c.stuck = 0;
        }
    }
    return distance;
}

void Street::startLoading(int u, int patient) {
    auto& m = ems.unit[u];
    auto& c = cars[m.car];
    auto& w = people[patient];
    V f = c.facingDir();
    m.phase = Ems::LOADING;
    m.target = patient;
    m.clock = 0;
    m.crewOut = false;
    m.rear = (c.p - f * 2.75f).flat();
    m.rear.y = floorLevel(m.rear);
    m.body = w.p.flat();
    m.body.y = floorLevel(m.body);
    // Walk round the side of the box body that faces the casualty.
    float side = dot(m.body - c.p, rightOf(f)) >= 0 ? 1.f : -1.f;
    m.corner = m.rear + rightOf(f) * (1.55f * side) + f * .35f;
    if (len((m.body - m.rear).flat()) < 2.2f || dot(m.body - c.p, f) < -2.f) m.corner = mix(m.rear, m.body, .5f);
    m.walk = len((m.corner - m.rear).flat()) + len((m.body - m.corner).flat());
    m.stretcher = m.rear;
    m.heading = unit((m.corner - m.rear).flat());
    m.rest = w.rag.points;
    // Until the patient is at the doors the crew can still abandon the lift.
    m.timer = doorsTime + 2 * max(1.1f, m.walk / crewPace) + liftTime;
    w.medic = u;
    w.carried = true;
    w.down = max(w.down, 4.5f);
}

void Street::nextPatient(int u, V player) {
    auto& m = ems.unit[u];
    const Vehicle& c = cars[m.car];
    int pick = -1;
    float best = sameScene;
    if (m.aboard < Ems::seats)
        for (int i = 0; i < (int)people.size(); i++) {
            const auto& w = people[i];
            if (!w.injured || w.carried || w.mode == SEATED || (w.medic >= 0 && w.medic != u)) continue;
            float d = len((w.p - c.p).flat()) - (w.medic == u ? 100.f : 0.f);
            if (d < best && len((w.p - player).flat()) < outOfView) {
                best = d;
                pick = i;
            }
        }
    m.clock = 0;
    m.blocked = 0;
    if (pick >= 0) {
        people[pick].medic = u;
        m.target = pick;
        if (len((people[pick].p - c.p).flat()) < 9.f && !underFire(c.p))
            startLoading(u, pick);
        else
            m.phase = Ems::RESPONDING;
        return;
    }
    m.target = -1;
    if (m.aboard == 0) {
        m.phase = Ems::DEPARTING;
        return;
    }
    m.phase = Ems::DEPARTING;
    ems.hospital = nearestHospital(c.p).name;
    ems.news = "AMBULANCE   /   TO " + ems.hospital;
}

float Street::sirenLevel(V player, bool& hear) const {
    float best = 0.f;
    hear = false;
    for (int u = 0; u < Ems::units; u++) {
        const auto& m = ems.unit[u];
        if (!ems.active(u) || m.car < 0 || m.car >= (int)cars.size()) continue;
        float d = len((cars[m.car].p - player).flat());
        if (d < 95.f) {
            float level = limit(1.f - d / 95.f, 0.f, 1.f);
            if (level > best) best = level;
            hear = true;
        }
    }
    if (controlled >= 0 && controlled < (int)cars.size() && cars[controlled].kind == AMBULANCE) {
        best = max(best, .55f);
        hear = true;
    }
    // Cruisers and SWAT vans in an active pursuit run their own siren (#16).
    for (const auto& c : cars) {
        if (!c.chasing || !(policeVehicle(c.kind) || c.swat)) continue;
        float d = len((c.p - player).flat());
        if (d >= 95.f) continue;
        float level = limit(1.f - d / 95.f, 0.f, 1.f) * .9f;
        best = max(best, level);
        hear = true;
    }
    return best;
}

void Street::emergency(V player, V look) {
    runTows(player);
    ems.sinceShot += step;
    ems.dispatch -= step;
    look = unit(look.flat());
    // A unit loses its vehicle if a test or a new session rebuilds the street.
    for (int u = 0; u < Ems::units; u++) {
        auto& m = ems.unit[u];
        bool valid = m.car >= 0 && m.car < (int)cars.size() && cars[m.car].kind == AMBULANCE &&
                     cars[m.car].medic == u;
        if (!valid) m.car = -1;
        if (!valid && ems.active(u)) {
            // The ambulance was stolen (player took it): patients are set
            // down where they lie, the crew drops the call, unit resets.
            for (int k = 0; k < m.aboard; k++) {
                int i = m.patients[k];
                if (i >= 0 && i < (int)people.size()) {
                    people[i].mode = CIVILIAN;
                    people[i].medic = -1;
                    people[i].carried = false;
                }
            }
            if (m.target >= 0 && m.target < (int)people.size()) people[m.target].medic = -1;
            m = Ems::Unit{};
            if (ems.news.empty()) ems.news = "AMBULANCE STOLEN";
            continue;
        }
        if (m.target >= 0 && (m.target >= (int)people.size() || !people[m.target].injured ||
                              people[m.target].mode == SEATED || people[m.target].medic != u))
            m.target = -1;
        int kept = 0;
        for (int k = 0; k < m.aboard; k++) {
            int i = m.patients[k];
            if (i >= 0 && i < (int)people.size() && people[i].injured && people[i].mode == SEATED &&
                people[i].medic == u)
                m.patients[kept++] = i;
        }
        m.aboard = kept;
    }

    // Casualties: officers leave the pursuit, and anyone out of view despawns.
    for (int i = 0; i < (int)people.size(); i++) {
        auto& w = people[i];
        if (!w.injured || w.mode == SEATED) continue;
        if (w.patrol >= 0 && w.patrol < (int)cars.size()) cars[w.patrol].chasing = false;
        if (w.medic >= 0 && w.medic < Ems::units && ems.unit[w.medic].target != i &&
            !(ems.unit[w.medic].phase == Ems::RESPONDING || ems.unit[w.medic].phase == Ems::HOLDING ||
              ems.unit[w.medic].phase == Ems::LOADING))
            w.medic = -1;
        bool inHands = w.carried && w.medic >= 0 && ems.unit[w.medic].phase == Ems::LOADING;
        if (!inHands && len((w.p - player).flat()) > outOfView) {
            if (w.medic >= 0 && w.medic < Ems::units && ems.unit[w.medic].target == i) ems.unit[w.medic].target = -1;
            int orphan = w.patrol;
            discharge(w, player);
            if (orphan >= 0) scheduleTow(orphan);
        }
    }

    for (int u = 0; u < Ems::units; u++) {
        auto& m = ems.unit[u];
        if (m.phase == Ems::READY) continue;
        if (m.phase == Ems::HOSPITAL) {
            if ((m.timer -= step) <= 0) m.phase = Ems::READY;
            continue;
        }
        Vehicle& c = cars[m.car];
        m.clock += step;
        // Patients ride with the vehicle until it reaches the hospital.
        for (int k = 0; k < m.aboard; k++) people[m.patients[k]].p = c.p;
        bool danger = underFire(c.p) || (m.target >= 0 && underFire(people[m.target].p));
        if (danger && (m.phase == Ems::RESPONDING || (m.phase == Ems::LOADING && m.clock < m.timer))) {
            if (m.phase == Ems::LOADING && m.target >= 0) {
                // Drop everything and get clear; the casualty stays where they lay.
                auto& w = people[m.target];
                w.rag.points = m.rest;
                w.p = m.body;
                w.carried = false;
                c.door = 0;
                m.crewOut = false;
            }
            V away = (c.p - ems.shotAt).flat();
            float d = len(away);
            m.hold = d < dangerRadius + 6 ? ems.shotAt.flat() + (d > .5f ? away / d : -c.facingDir()) * (dangerRadius + 14)
                                          : c.p.flat();
            m.phase = Ems::HOLDING;
            m.clock = 0;
            if (ems.news.empty()) ems.news = "SHOTS FIRED   /   EMS HOLDING BACK";
        }
        switch (m.phase) {
            case Ems::HOLDING: {
                driveUnit(c, m, m.hold, 1.f, 11.f, player, -1);
                if (!underFire(c.p) && (m.target < 0 || !underFire(people[m.target].p)) &&
                    ems.sinceShot > quietAfter * .5f) {
                    if (m.target >= 0) {
                        m.phase = Ems::RESPONDING;
                        m.clock = 0;
                    } else
                        nextPatient(u, player);
                }
                break;
            }
            case Ems::RESPONDING: {
                if (m.target < 0) {
                    nextPatient(u, player);
                    break;
                }
                auto& w = people[m.target];
                // Pull up beside the casualty rather than over them.
                V approach = unit((w.p - c.p).flat());
                V goal = w.p.flat() + rightOf(approach) * 2.4f;
                if (!roads.open(goal, 1.1f)) goal = w.p.flat();
                float distance = driveUnit(c, m, goal, 3.6f, 13.5f, player, m.target);
                float reach = len((w.p - c.p).flat());
                // Park short and walk in when the player or another body is in the way.
                if ((distance < 4.3f && abs(c.speed) < .6f) || (abs(c.speed) < .3f && ((reach < 14.f && m.blocked > 1.4f) || (reach < 26.f && m.blocked > 4.6f))))
                    startLoading(u, m.target);
                else if (m.clock > 32.f && len((c.p - player).flat()) > 45.f &&
                         dot((c.p - player).flat(), look) < 0) {
                    // A long detour behind the camera: take a closer street.
                    V at;
                    float yaw;
                    if (stagingPoint(w.p, player, look, 22, 48, at, yaw)) {
                        c.p = at;
                        c.p.y = floorLevel(at);
                        c.yaw = yaw;
                        c.speed = 6;
                        c.planTime = 0;
                    }
                    m.clock = 0;
                }
                break;
            }
            case Ems::LOADING: {
                c.speed = max(0.f, c.speed - 16 * step);
                bool live = m.target >= 0;
                Civilian dummy;
                Civilian& w = live ? people[m.target] : dummy;
                float walkTime = max(1.1f, m.walk / crewPace);
                float out = doorsTime, there = out + walkTime, lifted = there + liftTime, back = lifted + walkTime,
                      done = back + boardTime;
                float t = m.clock;
                c.door = t < back + .3f ? smooth(t / doorsTime) : smooth((done - t) / (boardTime - .3f));
                m.crewOut = t > out * .6f && t < back + .35f;
                V previous = m.stretcher;
                auto along = [&](float s) {
                    // Distance s along rear -> corner -> casualty.
                    float first = len((m.corner - m.rear).flat());
                    if (s <= first) return mix(m.rear, m.corner, first > .01f ? s / first : 1.f);
                    float rest = max(.01f, m.walk - first);
                    return mix(m.corner, m.body, limit((s - first) / rest));
                };
                if (t < out)
                    m.stretcher = m.rear;
                else if (t < there)
                    m.stretcher = along(m.walk * smooth((t - out) / walkTime));
                else if (t < lifted)
                    m.stretcher = m.body;
                else
                    m.stretcher = along(m.walk * (1 - smooth((t - lifted) / walkTime)));
                m.stretcher.y = floorLevel(m.stretcher);
                V moved = (m.stretcher - previous).flat();
                if (len(moved) > .0005f) {
                    m.heading = unit(moved);
                    m.stride += len(moved) * 4.89f;
                } else if (t >= there && t < lifted)
                    m.heading = unit((m.body - m.corner).flat());
                if (live && w.carried && t >= there) {
                    float lift = smooth((t - there) / liftTime);
                    V offset = (m.stretcher - m.body).flat() + Y * (.74f * lift);
                    for (int j = 0; j < JOINTS; j++) w.rag.points[j] = m.rest[j] + offset;
                    w.p = m.stretcher;
                }
                if (live && w.carried && t >= back) {
                    w.carried = false;
                    w.mode = SEATED;
                    w.p = c.p;
                    m.patients[m.aboard++] = m.target;
                    m.target = -1;
                    // The casualty's own vehicle is now driverless: tow it.
                    if (w.patrol >= 0) scheduleTow(w.patrol);
                }
                if (!live && t < there) m.clock = done;  // casualty vanished before pickup
                if (t >= done) {
                    c.door = 0;
                    m.crewOut = false;
                    nextPatient(u, player);
                }
                break;
            }
            case Ems::DEPARTING: {
                V away = (c.p - player).flat();
                if (len(away) < 1) away = c.facingDir();
                driveUnit(c, m, c.p.flat() + unit(away) * 90.f, 1.f, 15.f, player, -1);
                float d = len((c.p - player).flat());
                bool hidden = d > 160.f || (d > 70.f && dot((c.p - player).flat(), look) < -.1f * d);
                if (hidden || m.clock > 50.f) {
                    const Hospital& h = nearestHospital(c.p);
                    for (int k = 0; k < m.aboard; k++) discharge(people[m.patients[k]], player);
                    // Round trip to the hospital plus a handover at the bay.
                    m.timer = m.aboard ? limit(len((h.p - c.p).flat()) / 25.f + 15.f, 20.f, 45.f) : 8.f;
                    m.aboard = 0;
                    m.target = -1;
                    m.phase = Ems::HOSPITAL;
                    c.p = parkedAway + X * (u * 25.f);
                    c.speed = 0;
                    c.door = 0;
                    c.driven = false;
                }
                break;
            }
            default:
                break;
        }
    }

    // Dispatch free units to casualties that nobody is answering yet.
    if (ems.dispatch > 0) return;
    ems.dispatch = .5f;
    for (int u = 0; u < Ems::units; u++) {
        auto& m = ems.unit[u];
        if (m.phase != Ems::READY) continue;
        int pick = -1;
        float best = 1e9f;
        for (int i = 0; i < (int)people.size(); i++) {
            const auto& w = people[i];
            if (!w.injured || w.carried || w.mode == SEATED || w.medic >= 0 || w.down < callDelay) continue;
            float d = len((w.p - player).flat());
            if (d < best) {
                best = d;
                pick = i;
            }
        }
        if (pick < 0) return;
        V at;
        float yaw;
        V scene = people[pick].p;
        if (!stagingPoint(scene, player, look, 60, 130, at, yaw) &&
            !stagingPoint(scene, player, look, 25, 200, at, yaw))
            return;
        ambulanceCar(u, at, yaw);
        m.phase = Ems::RESPONDING;
        m.target = pick;
        m.clock = m.blocked = 0;
        m.aboard = 0;
        people[pick].medic = u;
        // Reserve one more casualty at the same scene for the second stretcher.
        for (int i = 0; i < (int)people.size(); i++) {
            auto& w = people[i];
            if (i == pick || !w.injured || w.carried || w.mode == SEATED || w.medic >= 0) continue;
            if (len((w.p - scene).flat()) < sameScene) {
                w.medic = u;
                break;
            }
        }
        if (ems.news.empty()) ems.news = "AMBULANCE EN ROUTE";
    }
}
