#include "game/game.h"

#include <cctype>
#include <cstdlib>
#include <memory>

#include "art/bicycle.h"
#include "art/characters.h"
#include "art/skeleton.h"
#include "audio/audio.h"
#include "game/stops.h"
#include "net/net.h"
#include "game/traffic.h"
#include "vehicles/car_model.h"
#include "world/landmarks.h"
#include "world/layout.h"
#include "world/metro.h"
#include "world/props.h"
#include "world/subway.h"
#include "world/terrain.h"

void Game::balanceMotorcycle(float speed, float request, float acceleration, bool inAir) {
    float old = pose.pitch;
    float target = inAir ? old : request;
    float k = target == 0 ? 172.f : 132.f;
    float torque = k * (target - old) - sqrtf(k) * 1.67f * moto.pitchRate;
    moto.pitchRate += step * torque;
    pose.pitch = limit(old + step * moto.pitchRate, -1.18f, 1.18f);
    if (!inAir && old != 0 && ((old * pose.pitch < 0) || (request == 0 && abs(pose.pitch) < .019f))) {
        if (abs(moto.pitchRate) > .18f || moto.apex > .24f) {
            moto.shock.v -= min(1.6f, .35f + moto.apex);
            audio.play(BUMP);
        }
        pose.pitch = moto.pitchRate = 0;
    }
    float travel = inAir ? .042f : -.00185f * abs(acceleration);
    moto.shock.advance(travel, 346.f, 19.f);
    pose.chassis.rise = limit(moto.shock.z, -.071f, .046f);
    bool wheelie = pose.pitch > .028f, stoppie = pose.pitch < -.028f;
    float roll = speed / motoRadius;
    if (!wheelie && !inAir)
        moto.frontRate = roll / cosf(pose.steer);
    else
        moto.frontRate *= expf(-.34f * step);
    if (!stoppie && !inAir)
        moto.rearRate = roll;
    else
        moto.rearRate *= expf(-.65f * step);
    pose.wheel += moto.rearRate * step;
    pose.pedal += moto.frontRate * step;
}

void Game::motorcycleTrick() {
    if (!moto.stunt && abs(pose.pitch) > .078f && contact == PAVEMENT) {
        moto.stunt = pose.pitch > 0 ? 1 : -1;
        feedback = noticeTime = 0;
        tape.begin(pose.time);
    }
    if (!moto.stunt) return;
    moto.apex = max(moto.apex, abs(pose.pitch));
    if (contact != PAVEMENT) return;
    if (pose.pitch * moto.stunt > .019f) {
        moto.distance += abs(pose.speed) * step;
        moto.duration += step;
        return;
    }
    int points = 0;
    if (moto.apex > .23f && moto.duration > .22f && moto.distance > .7f) {
        chain = chainTime > 0 ? min(8, chain + 1) : 1;
        chainTime = 2.65f;
        lastChain = chain;
        float value = (moto.duration * 64 + moto.distance * 11) * (1 + .6f * moto.apex);
        points = chain * int((moto.stunt < 0 ? 1.6f : 1.f) * value);
        score += points;
        awarded = points;
        best = max(best, points);
        feedbackName = moto.name();
        feedback = 2.26f;
        audio.play(LAND);
    }
    tape.save(pose, moto.name(), points);
    moto.finish();
    if (queuedReplay) {
        queuedReplay = false;
        if (points) playTape();
    }
}

void Game::rideMotorcycle(const Input& in) {
    auto& c = street.cars[street.controlled];
    const bool sport = c.kind == SPORTBIKE, cruise = c.kind == CRUISER;
    const bool tucked = in.held[BOOST];
    bool inAir = contact == AIR;
    bool frontBrake = in.held[BAR], rearLift = frontBrake && !inAir;
    bool frontLift = in.held[SPACE] && !in.down() && !frontBrake && !inAir;
    float speed = dot(velocity, c.facingDir()), start = speed;
    float top = (sport ? 48.f : cruise ? 36.4f : 43.6f) + (tucked ? 4.f : 0);
    float drive = (sport ? 13.8f : cruise ? 10.8f : 12.9f);
    float grip = wet(pose.p) ? .72f : 1.f;
    float power = drive * grip * (1 - .42f * limit(abs(speed) / top));
    if (!inAir) {
        if (frontBrake)
            speed = sign(speed) * max(0.f, abs(speed) - step * 13.8f * grip);
        else if (in.down())
            speed -= step * (speed > .03f ? 20.f * grip : 5.2f);
        else if (in.up())
            speed += step * (speed < 0 ? 19.f : power);
        speed -= step * gravity * sinf(pose.bar);
        float drag = .1f + speed * speed * (tucked ? .0017f : .0026f) + (!in.up() && !in.down() ? 1.26f : 0);
        speed = limit(sign(speed) * max(0.f, abs(speed) - drag * step), -3.8f, top);
    }
    float v = abs(speed), balance = abs(pose.pitch);
    float yawRate = steering * mix(cruise ? 2.08f : 2.48f, 1.06f, limit(v / top));
    yawRate *= grip * (inAir ? .21f : 1 - .56f * limit(balance));
    float rack = atanf(2 * motoAxle * yawRate / max(5.4f, v));
    float turn = speed * tanf(rack) / (2 * motoAxle);
    pose.yaw += step * turn;
    V f = forward(pose.yaw), r = rightOf(f);
    float lateral = dot(velocity, r) * expf(-step * (inAir ? 0 : grip * 17));
    velocity = inAir ? velocity : f * speed + r * lateral;
    float lean = limit(atanf(turn * speed / 13.7f), -.803f, .803f);
    pose.lean = mix(pose.lean, lean, follow(9, step));
    pose.steer = mix(pose.steer, rack, follow(18, step));
    pose.tuck = mix(pose.tuck, limit((speed - 3) * .023f + (tucked ? .56f : 0)), follow(6, step));
    pose.braking = frontBrake || (in.down() && speed > 0);
    if (in.tap[BOOST] && abs(speed) < 1.2f) {
        audio.play(HORN_MOTO);
        street.honked(pose.p);
    }
    float load = limit((speed - start) / step, -23, 16);
    float pitch = frontLift  ? smooth((speed - 2.4f) / 4.5f) * (cruise ? .905f : 1.067f)
                  : rearLift ? -smooth((speed - .4f) / 4.4f) * (.95f + .058f * limit(v / 27))
                             : 0.f;
    balanceMotorcycle(speed, pitch, load, inAir);
    float oldHeight = pose.p.y;
    // Test the leading tyre too. Hitting a wall sideways retains the
    // tangent velocity, while a direct impact throws the rider clear.
    V old = velocity, q = pose.p;
    auto obstructed = [&](V center) {
        if (blocked(center)) return true;
        V lead = center + f * (sign(speed) * .682f);
        return hardObstacle(lead, .331f, center.y + .38f);
    };
    q.x += old.x * step;
    if (obstructed(q)) {
        q.x = pose.p.x;
        velocity.x = 0;
    }
    q.z += old.z * step;
    if (obstructed(q)) {
        q.z = pose.p.z;
        velocity.z = 0;
    }
    pose.p = q;
    float lost = len(old - velocity);
    if (lost > 6.6f && mercy <= 0) {
        bail(old, unit(velocity - old), lost);
        return;
    }
    if (lost > 2.45f && impact <= 0) {
        audio.play(BUMP);
        impact = .27f;
    }
    float floor = ground(q);
    float grade = ground(q + f * motoAxle) - ground(q - f * motoAxle);
    if (!inAir) {
        float dy = floor - oldHeight;
        if (dy < -.23f) {
            contact = AIR;
            inAir = true;
            ySpeed = limit(speed * sinf(pose.bar) * .78f, 0, 8.65f);
            if (ySpeed > 1.1f) audio.play(JUMP);
        } else {
            pose.p.y = floor;
            if (abs(dy) > .07f) moto.shock.v -= limit(dy * 3.4f, -.8f, 1.19f);
            if (abs(grade) < 1.2f && dy >= -.11f)
                pose.bar = mix(pose.bar, limit(atanf(grade / (2 * motoAxle)), -.38f, .6f), follow(13, step));
        }
    }
    if (inAir) {
        ySpeed -= step * gravity;
        pose.p.y += ySpeed * step;
        pose.bar = mix(pose.bar, limit(atanf(ySpeed / max(16.f, v)), -.45f, .45f), follow(5, step));
        if (pose.p.y <= floor) {
            pose.p.y = floor;
            if (ySpeed < -11.3f || abs(pose.pitch + pose.bar) > .98f) {
                bail(velocity, Y, max(-ySpeed, 7.f));
                return;
            }
            moto.shock.v = -min(2.2f, abs(ySpeed) * .45f);
            ySpeed = 0;
            contact = PAVEMENT;
            audio.play(BUMP);
        }
    }
    pose.air = max(0.f, pose.p.y - floor);
    c.p = pose.p;
    c.yaw = pose.yaw;
    c.speed = pose.speed = dot(velocity, f);
    c.wheel = pose.wheel;
    c.brake = pose.braking ? .1f : 0;
}

void Game::spillBike(int index, V impulse, bool theft) {
    auto& c = street.cars[index];
    if (!motorbike(c.kind) || c.spill) return;
    V f = c.facingDir(), side = rightOf(f);
    Pose rider;
    rider.p = c.p;
    rider.yaw = c.yaw;
    rider.speed = c.speed;
    rider.travel = MOTO;
    rider.vehicleType = c.kind;
    rider.chassis = c.rig.state;
    rider.wheel = rider.pedal = c.wheel;
    rider.lean = c.rig.state.roll;
    rider.steer = c.rig.state.steer;
    rider.bar = slopeAngle(c.p, f);
    float hand = sign(dot(side, impulse) + .01f);
    if (c.occupied()) {
        bool cop = c.kind == MOTORCOP;
        int id = cop ? c.officer : -1;
        if (id < 0) {
            id = (int)street.people.size();
            street.people.emplace_back();
        }
        auto& w = street.people[id];
        w = Civilian{};
        w.id = id + 1;
        w.yaw = c.yaw;
        w.p = c.p;
        w.from = c.p;
        w.to = c.p + side * (hand * 7);
        w.fall = 2.52f;
        w.helmet = c.kind;
        if (cop) {
            c.officer = id;
            w.patrol = index;
            w.mode = c.chasing || theft ? FOLLOWING : RETURNING;
        }
        float hit = limit(len(impulse), 2.f, 17.f);
        V launch = capped(f * c.speed * .71f + impulse * .52f, 13.8f);
        launch += Y * (1.82f + hit * .164f) + side * (hand * 1.8f);
        w.rag.launch(placed(riderBones(rider, bike), rideFrame(rider)), launch,
                     -side * (3.95f + hit * .19f) + f * (hand * 4.35f));
    }
    if (theft) return;
    c.spill = std::make_shared<LooseRide>();
    c.spill->release(rider, capped(f * c.speed * .44f + impulse * .41f, 12.f) + Y * 1.25f, -hand);
    c.fallen = std::make_shared<const LoosePose>(c.spill->pose);
    c.speed = 0;
    c.driven = false;
    c.track = c.merge = -1;
    c.rig = {};
}

string Game::district() const {
    if (midtown(pose.p)) return neighborhood(pose.p);
    V p = pose.p;
    if (overWater(p)) return "HUDSON BRIDGE";
    if (p.x < westBank)
        return p.x < -395 ? "JERSEY  /  THE YARDS" : p.z > 42 ? "JERSEY  /  LIBERTY PARK" : "JERSEY CITY";
    if (p.x < -78) return "WEST SIDE";
    if (p.z < -54) return "DOWNTOWN";
    if (p.z > 45) return "GREENWICH";
    return p.x < -26 ? "CHELSEA" : "MANHATTAN";
}

void Game::updateDistrict() {
    string d = district();
    if (area != d) {
        area = d;
        districtTime = 2.6f;
    }
    districtTime -= step;
}

void Game::clearPursuit() {
    for (auto& c : street.cars)
        if (c.chasing) {
            c.speed = 0;
            c.chasing = false;
            c.track = -1;
            c.brake = 0;
            c.planTime = 0;
        }
    heat = incidents = 0;
    footChase = false;
    escape = caught = collisionTime = incidentTime = 0;
    nearestCop = 1000;
}

void Game::report(int severity, bool direct) {
    // Minor incidents expire after a quiet spell. Major incidents
    // and further infractions during a chase go straight to dispatch.
    if (!direct && !heat && severity == 1 && ++incidents < 3) {
        incidentTime = amnesty;
        return;
    }
    incidents = 0;
    incidentTime = 0;
    int tier = heat;
    heat = min(4, heat + severity);
    escape = 0;
    // Issue #9: severity decides how the department answers. Two strikes put
    // guns in officers' hands; a third calls the SWAT van.
    if (tier < 2 && heat >= 2) say("OFFICERS DRAWING", 2.f);
    if (tier < 3 && heat >= 3) {
        swatSquad();
        say("SWAT DEPLOYED", 2.2f);
    }
    int active = 0;
    for (auto& c : street.cars) active += c.chasing;
    while (active < min(3, heat)) {
        int unitType = ((active == 0 && motorcycling()) || (active == 1 && !motorcycling()) ||
                        (active == 2 && motorcycling()))
                           ? MOTORCOP
                           : PATROL;
        int pick = -1;
        float best = 1e6f;
        for (int i = 0; i < (int)street.cars.size(); i++) {
            auto& c = street.cars[i];
            if (c.kind != unitType || c.chasing || i == street.controlled || c.stolen || !c.driven) continue;
            float d = len(c.p - pose.p);
            if (d < best) {
                best = d;
                pick = i;
            }
        }
        if (pick < 0) {
            street.parked({-320, 0, -47}, Z, unitType);
            pick = (int)street.cars.size() - 1;
        }
        auto& c = street.cars[pick];
        if (best > 46.f) {
            // Dispatch from a free stretch of street, preserving the side of the river.
            V target = pose.p.flat() - forward(cameraYaw) * (26 + active * 6.f);
            float score = 1e7f;
            for (auto& lane : street.routes) {
                for (float s = 0; s < lane.length; s += 6) {
                    V p = lane.point(s);
                    float distance = len(p - pose.p.flat()), cost = len(p - target);
                    if (distance < 20 || distance > 47 || cost >= score || solidCar(p, heading(pose.p - p)))
                        continue;
                    bool free = true;
                    for (auto& v : street.cars)
                        if (len(v.p.flat() - p) < 5.6f) free = false;
                    if (free) {
                        score = cost;
                        c.p = p;
                    }
                }
            }
            c.p.y = floorLevel(c.p);
            c.speed = 5;
            c.yaw = heading(pose.p - c.p);
        }
        c.chasing = true;
        c.track = c.merge = -1;
        c.planTime = 0;
        c.stuck = 0;
        ++active;
    }
}

bool Game::officers() {
    bool contactMade = false;
    footChase = false;
    for (auto& w : street.people) {
        if (w.patrol < 0 || w.mode == SEATED || w.mode == RELEASED || w.injured) continue;
        auto& c = street.cars[w.patrol];
        float distance = len(pose.p - w.p);
        bool pursueNow = heat && (c.chasing || c.stolen);
        if (c.stolen) {
            c.door = 0;
            if (!pursueNow || distance > 29) {
                w.mode = RELEASED;
                w.from = w.p;
                w.to = w.p + forward(w.yaw) * 6;
                w.running = 0;
                continue;
            }
            w.mode = FOLLOWING;
        }
        if (w.fall > 0 || w.aggro > 0) {
            c.door = 0;
            if (w.mode == LEAVING || w.mode == ENTERING) w.mode = FOLLOWING;
            if (pursueNow) {
                nearestCop = min(nearestCop, distance);
                footChase = true;
            }
            continue;
        }
        if (w.mode == LEAVING || w.mode == ENTERING) {
            bool exiting = w.mode == LEAVING;
            w.transition += step;
            bool motorcycle = motorbike(c.kind);
            float part = limit(w.transition / (motorcycle ? .69f : .89f));
            float t = exiting ? part : 1 - part;
            float slide = motorcycle ? smooth(t) : smooth((t - .19f) / .59f);
            c.door = motorcycle ? 0 : c.doorSide * smooth(t / .35f) * smooth((1 - t) / .31f);
            V f = c.facingDir(), seat = c.p + rightOf(f) * (.44f * c.doorSide) + f * .34f;
            if (motorcycle) seat = c.p - f * .12f + rightOf(f) * (.11f * c.doorSide);
            w.p = mix(seat, street.doorSpot(c), slide);
            w.p.y = floorLevel(w.p) - (motorcycle ? .118f : .529f) * (1 - slide);
            w.yaw = c.yaw + c.doorSide * 1.39f * (1 - slide);
            w.phase = t * 4.21f;
            w.running = 0;
            if (pursueNow) {
                footChase = true;
                nearestCop = min(nearestCop, distance);
            }
            if (part >= 1) {
                c.door = 0;
                w.transition = 0;
                w.planTime = 0;
                if (exiting)
                    w.mode = pursueNow ? FOLLOWING : RETURNING;
                else {
                    w.mode = SEATED;
                    c.driven = true;
                    c.spill.reset();
                    c.fallen.reset();
                    c.redeploy = 2.24f;
                    c.planTime = 0;
                    c.stuck = 0;
                }
            }
            continue;
        }
        if (!street.walkClear(w.p, .29f)) {
            w.p = recoverySpot(w.p, street.cars);
            w.planTime = 0;
        }
        if (w.mode == FOLLOWING && !c.stolen &&
            (!pursueNow || distance > 22 || (driving() && (distance > 7 || abs(pose.speed) > 4.3f)) ||
             (motorcycling() && abs(pose.speed) > 7.2f))) {
            w.mode = RETURNING;
            w.transition = w.planTime = 0;
        }
        bool chasing = w.mode == FOLLOWING;
        if (chasing) {
            nearestCop = min(nearestCop, distance);
            footChase = true;
        } else if (pursueNow)
            nearestCop = min(nearestCop, min(distance, len(pose.p - c.p)));
        V goal = chasing ? pose.p : street.doorSpot(c);
        if (!chasing) {
            w.transition += step;
            if (len((w.p - goal).flat()) < .512f) {
                w.mode = ENTERING;
                w.transition = 0;
                continue;
            }
            if (w.transition > 4.3f && !street.walkClear(goal)) {
                c.doorSide *= -1;
                w.transition = w.planTime = 0;
            }
            if (w.transition > 9 && distance > 52) {
                if (c.stolen) {
                    // The cruiser is the player's: leave it with the player.
                    w.mode = RELEASED;
                    w.from = w.p;
                    w.to = w.p + forward(w.yaw) * 6;
                } else {
                    // Officer gave up reaching the cruiser: it merges back
                    // into traffic rather than being towed (the officer is
                    // still the driver of record, just spawned far away).
                    c.driven = true;
                    c.spill.reset();
                    c.fallen.reset();
                    w.mode = SEATED;
                }
                c.planTime = 0;
                continue;
            }
            if (pursueNow && !driving() && (!motorcycling() || abs(pose.speed) < 4.3f) && distance < 11.f) {
                w.mode = FOLLOWING;
                w.planTime = 0;
                continue;
            }
        }
        float gap = len((goal - w.p).flat());
        bool inReach = chasing && gap < (motorcycling() ? 1.57f : 1.46f) && abs(w.p.y - goal.y) < .83f &&
                       clearReach(w.p, pose.p);
        if (inReach && contact == PAVEMENT && !pose.skeleton) contactMade = true;
        w.combat.stance = mix(w.combat.stance, inReach ? 1.f : 0.f, follow(10, step));
        w.combat.left = w.combat.stance * .94f;
        w.combat.right = w.combat.stance * .7f;
        if (!inReach &&
            ((w.planTime -= step) <= 0 ||
             (w.planTime < .11f && w.running > .2f && len((w.waypoint - w.p).flat()) < .15f))) {
            w.waypoint = street.footRoute(w.p, goal);
            w.planTime = .217f;
        }
        V dir = unit(((inReach ? goal : w.waypoint) - w.p).flat());
        float pace = chasing ? 5.79f + heat * .275f : 4.96f;
        if (gap < 2.5f) pace = min(pace, max(0.f, (gap - (chasing ? .771f : .12f)) * 5.8f));
        if (inReach && gap < .79f) pace = 0;
        if (len(dir) > .1f) w.yaw += angleDiff(heading(dir), w.yaw) * follow(16, step);
        auto stepClear = [&](V q) {
            float rise = ground(q) - w.p.y;
            return street.walkClear(q) && rise < .325f && rise > -.65f;
        };
        V next = w.p + dir * (pace * step);
        if (pace > 0 && !stepClear(next)) {
            // Slide round corners as the route shifts with traffic.
            for (float angle : {.46f, -.46f, .95f, -.95f, 1.47f, -1.47f}) {
                V trial = w.p + forward(heading(dir) + angle) * (pace * step);
                if (stepClear(trial)) {
                    next = trial;
                    break;
                }
            }
            w.planTime = min(w.planTime, .058f);
        }
        // Leave room for a second officer approaching the same player.
        if (chasing)
            for (auto& other : street.people) {
                if (&other == &w || other.mode != FOLLOWING || other.fall > 0) continue;
                V away = (next - other.p).flat();
                float dist = len(away);
                if (dist < .71f) {
                    V normal = dist > .001f ? away / dist : rightOf(forward(w.yaw));
                    V side = next + normal * min(.71f - dist, step * 5.4f);
                    if (stepClear(side)) next = side;
                }
            }
        if (stepClear(next)) {
            w.p = next;
            w.p.y = ground(w.p);
        } else {
            pace = 0;
            w.planTime = min(w.planTime, .06f);
        }
        w.phase += pace * step * 2.561f;
        w.combat.stride = mix(w.combat.stride, limit(pace / 2.f), follow(17, step));
        w.running = mix(w.running, limit(pace / 4.8f), follow(11, step));
    }
    return contactMade;
}

void Game::shot(V from, V to) {
    auto list = std::make_shared<vector<Shot>>();
    if (pose.shots)
        for (auto& s : *pose.shots)
            if (now - s.time < .18f) list->push_back(s);
    if (list->size() >= 24) list->erase(list->begin());
    list->push_back({from, to, now});
    pose.shots = list;
}

void Game::policeFire() {
    if (heat < 2 || mode != RIDE || pose.skeleton) return;
    for (auto& w : street.people) {
        w.fire = max(0.f, w.fire - step);
        if (w.patrol < 0 || w.mode != FOLLOWING || w.fall > 0 || w.injured || w.fire > 0) continue;
        bool leo = w.swat || heat >= 2;
        if (!leo) continue;
        V from = w.p + Y * 1.31f;
        V to = pose.p + Y * (driving() ? .82f : .98f);
        float distance = len(to - from);
        float reach = w.swat ? 27.f : 17.f;
        if (distance > reach || !clearReach(from, to)) continue;
        // Patrol officers close in before drawing; the SWAT team shoots from cover.
        if (!w.swat && !driving() && distance > 8.5f) continue;
        w.fire = (w.swat ? .62f : 1.05f) + rnd(0.f, .25f);
        float aim = limit(1.42f - distance / (w.swat ? 52.f : 34.f));
        bool onTarget = rnd() < aim * (driving() ? .55f : .9f);
        V aimPoint = to;
        if (onTarget) {
            if (driving() || motorcycling()) {
                // Rounds chew the bodywork rather than the rider.
                auto& c = street.cars[street.controlled];
                c.addDamage(w.swat ? 3.f : 1.8f);
                pose.chassis.flash = max(pose.chassis.flash, .28f);
                impact = max(impact, .35f);
                audio.play(BUMP);
            } else {
                fight.health = max(0.f, fight.health - (w.swat ? 24.f : 12.f));
                fight.hurt = .32f;
                fight.quiet = 2.6f;
                fight.invulnerable = .3f;
                spatter(pose.p + Y * 1.05f, from - pose.p);
                audio.play(THUD);
                if (fight.health <= 0) {
                    V dir = unit((pose.p - w.p).flat());
                    bail(dir * 4.2f, -dir, 4.2f);
                    say("SHOT DOWN", 1.8f);
                } else
                    say("SHOT", .5f);
            }
        } else
            aimPoint = to + V(rnd(-1.f, 1.f), rnd(-.4f, 1.f), rnd(-1.f, 1.f)) * (1.f + distance * .06f);
        shot(from, aimPoint);
        audio.play(POP);
    }
}

void Game::swatSquad() {
    // Two armoured vans answer the call. Their officers leave on foot with the
    // heavy weapon flag once they are close enough to deploy.
    for (int n = 0; n < 2; n++) {
        street.parked({-320, 0, -47}, Z, VAN);
        auto& c = street.cars.back();
        float best = 1e7f;
        V target = pose.p.flat() - forward(cameraYaw) * (36.f + 9.f * n);
        for (auto& lane : street.routes) {
            for (float s = 0; s < lane.length; s += 6) {
                V p = lane.point(s);
                float distance = len(p - pose.p.flat()), cost = len(p - target);
                if (distance < 30 || distance > 64 || cost >= best || solidCar(p, heading(pose.p - p)))
                    continue;
                bool free = true;
                for (auto& v : street.cars)
                    if (len(v.p.flat() - p) < 5.6f) free = false;
                if (!free) continue;
                best = cost;
                c.p = p;
            }
        }
        c.p.y = floorLevel(c.p);
        c.speed = 0;
        c.yaw = heading(pose.p - c.p);
        c.swat = true;
        c.chasing = true;
        c.track = c.merge = -1;
        c.planTime = c.stuck = 0;
        c.driven = true;
    }
}

void Game::pursue() {
    nearestCop = 1000;
    bool grabbed = officers();
    if (!heat) return;
    policeFire();
    float carDistance = 1000;
    for (int index = 0; index < (int)street.cars.size(); index++) {
        auto& c = street.cars[index];
        if (c.chasing) {
            if (!c.driven) continue;
            c.redeploy = max(0.f, c.redeploy - step);
            V gap = pose.p - c.p;
            float distance = len(gap);
            nearestCop = min(nearestCop, distance);
            carDistance = min(carDistance, distance);
            bool motorCop = c.kind == MOTORCOP;
            bool exitNearby = !driving() && c.redeploy <= 0 && distance < 12.75f &&
                              (walking() || len(velocity) < (motorcycling() ? 4.3f : 8.4f) || c.stuck > .18f);
            if (exitNearby && c.speed <= 4.4f && street.dispatchOnFoot(index, pose.p)) {
                footChase = true;
                hintTime = max(hintTime, 4.12f);
                continue;
            }
            c.planTime -= step;
            if (distance >= 6 && (c.planTime <= 0 ||
                                  (c.planTime < .21f && len((c.waypoint - c.p).flat()) < 2))) {
                V lead = velocity * limit(distance * .019f, 0, .59f);
                V target = pose.p + lead;
                if (!roads.open(target)) target = pose.p;
                c.waypoint = roads.direction(c.p, target);
                c.planTime = .33f;
            }
            V aim = distance < 6 ? pose.p : c.waypoint;
            float turn = angleDiff(heading(aim - c.p), c.yaw);
            float targetSpeed =
                min((motorCop ? 21.6f : 12.4f) + heat * 2.2f + (motorized() ? 4.f : 0.f),
                    max(0.f, (distance - (motorCop ? 1.94f : 2.67f)) * (motorCop ? 2.27f : 1.88f)));
            targetSpeed *= limit(1.18f - abs(turn) * .82f, .13f, 1);
            if (exitNearby) targetSpeed = 0;
            float steerLimit = step * (motorCop ? 3.18f : 2.64f);
            c.yaw += limit(turn, -steerLimit, steerLimit);
            c.speed +=
                limit(targetSpeed - c.speed, (motorCop ? -23 : -16) * step, (motorCop ? 11.65f : 7.4f) * step);
            V next = c.p + c.facingDir() * c.speed * step;
            if (exitNearby && !street.parkingRoom(c, next))
                c.speed = 0;
            else if (distance < (motorCop ? 2.22f : 2.6f) ||
                     (driving() && distance < (motorCop ? 3.53f : 4.78f)))
                c.speed = 0;
            else if (motorCop ? !hardObstacle(next, .46f, 1.42f) : !solidCar(next, c.yaw)) {
                c.p = next;
                c.p.y = floorLevel(c.p);
                c.wheel += c.speed * step / (motorbike(c.kind) ? motoRadius : .348f);
                c.stuck = 0;
            } else {
                c.stuck += step;
                c.speed = 0;
                V back = c.p - c.facingDir() * step * 3.2f;
                if (!solidCar(back, c.yaw))
                    c.p = back;
                else if (c.stuck > .22f)
                    c.yaw += step * 3.1f;
                if (c.stuck > .75f) {
                    c.planTime = 0;
                    c.stuck = 0;
                }
            }
        }
    }
    bool stoppedCar = driving() && carDistance < 6.2f && len(velocity) < 3.6f;
    if ((grabbed || stoppedCar) && contact == PAVEMENT && !pose.skeleton)
        caught += step;
    else
        caught = max(0.f, caught - 2.6f * step);
    if (caught >= 2.35f) {
        clearPursuit();
        int fine = min(score, 250);
        score -= fine;
        reset();
        say(fine ? fmt("BUSTED   -%d PTS", fine) : "BUSTED   /   BACK ON THE BLOCK", 3);
        return;
    }
    if (nearestCop > 27)
        escape += step;
    else
        escape = max(0.f, escape - step * 1.65f);
    if (escape >= getawayTime()) {
        int points = heat * 250;
        score += points;
        clearPursuit();
        say(fmt("LOST THE COPS   +%d", points), 2.6f);
    }
}

void Game::changeTravel(Travel style) {
    hintTime = max(hintTime, 6.88f);
    orbit = waitingForCrash = false;
    wreck = Tape{};
    wipeout = false;
    if (motorcycling()) {
        tape.recording = false;
        tape.current.clear();
        queuedReplay = false;
    }
    moto = {};
    if (style == BMX || style == SKATE || style == MOTO) {
        dropped = {};
        pose.loose.reset();
    }
    pose.travel = style;
    surf = -1;
    burnoutCharge = 0;
    pose.braking = false;
    if (style != MOTO && style != DRIVER) pose.vehicleType = TAXI;
    pose.chassis = {};
    pose.combat = {};
    fight.cancel();
    pose.arcade.active = false;
    pose.arcade.flash = 0;
    pose.speed = pose.wheel = pose.pedal = 0;
    velocity = {};
    pose.p.y = ground(pose.p);
    pose.lean = pose.steer = pose.tuck = pose.bar = pose.pitch = 0;
    slope = steering = hopBuffer = 0;
    cameraYaw = pose.yaw;
    cameraY = pose.p.y;
    idleOrbit = style == BMX ? 1.f : 0;
    tape.lead.clear();
    tape.tail = 0;
    feedback = 0;
    audio.play(TICK);
}

void Game::dismount(Travel travel) {
    auto& c = street.cars[street.controlled];
    V f = c.facingDir(), r = rightOf(f);
    float side = motorcycling() ? 1.12f : 1.89f;
    for (V off : {-r * side, r * side, -f * 3.21f, f * 3.21f, -r * 2.83f, r * 2.83f}) {
        V p = c.p + off;
        if (hardObstacle(p, .44f) || ground(p) > c.p.y + .4f) continue;
        bool free = true;
        for (int i = 0; i < (int)street.cars.size(); i++)
            if (i != street.controlled) {
                auto& v = street.cars[i];
                V delta = p - v.p;
                if (abs(dot(delta, v.facingDir())) < 2.74f && abs(dot(delta, rightOf(v.facingDir()))) < 1.34f)
                    free = false;
            }
        if (!free) continue;
        c.speed = 0;
        c.brake = .8f;
        // The rider is walking away: the bike is now abandoned street
        // furniture. Traffic can tow it once the player is clear (#24).
        c.driven = false;
        c.abandoned = .01f;
        street.controlled = -1;
        pose.p = p;
        changeTravel(travel);
        mercy = .46f;
        say(motorbike(c.kind) ? "DISMOUNTED" : "OUT OF THE CAR");
        return;
    }
    say("MOVE TO A CLEAR SPOT");
}

void Game::enterNearest(bool motoOnly) {
    int id = street.nearest(pose.p, motoOnly);
    if (id < 0) {
        say(motoOnly ? "MOVE CLOSER TO A MOTORCYCLE" : "GET CLOSER TO A VEHICLE");
        return;
    }
    auto& c = street.cars[id];
    bool theft = !c.stolen, cop = policeVehicle(c.kind), occupied = c.occupied();
    bool motoRide = motorbike(c.kind);
    if (occupied) {
        if (motoRide)
            spillBike(id, rightOf(c.facingDir()) * 2.6f, true);
        else
            street.driverOut(id);
    }
    if (c.spill) {
        c.p = recoverySpot(c.p, {});
        c.spill.reset();
        c.fallen.reset();
    }
    c.driven = true;
    c.stolen = true;
    c.abandoned = 0;
    c.door = 0;
    c.rig.drift = c.rig.laneOffset = {};
    c.track = c.merge = -1;
    c.chasing = false;
    c.brake = 0;
    street.controlled = id;
    pose.p = c.p;
    pose.yaw = c.yaw;
    pose.vehicleType = c.kind;
    pose.paint = c.paint;
    changeTravel(motoRide ? MOTO : DRIVER);
    pose.wheel = c.wheel;
    if (motoRide) {
        pose.pedal = pose.wheel;
        pose.bar = slopeAngle(pose.p, c.facingDir());
        moto.frontRate = moto.rearRate = c.speed / motoRadius;
    }
    pose.speed = c.speed;
    velocity = c.facingDir() * c.speed;
    int severity = cop ? 2 : 1;
    if (theft) report(severity);
    say(string(theft      ? (occupied ? "JACKED   /   " : "STOLEN   /   ")
               : motoRide ? "RIDING   /   "
                          : "DRIVING   /   ") +
        models[pose.vehicleType]);
    audio.play(START);
    mercy = motoRide ? .168f : .42f;
}

void Game::switchGear(const Input& in) {
    bool request = in.tap[GRAB] || in.tap[ENTER] || in.tap[MOTO_KEY];
    bool style = in.tap[FOOT_KEY] || in.tap[BMX_KEY] || in.tap[BOARD_KEY] || in.tap[SWAP];
    if (!request && !style) return;
    if (contact != PAVEMENT) {
        say("LAND FIRST");
        return;
    }
    Travel next = in.tap[BMX_KEY]     ? BMX
                  : in.tap[BOARD_KEY] ? SKATE
                  : in.tap[FOOT_KEY]  ? ON_FOOT
                  : walking()         ? BMX
                  : onBoard()         ? ON_FOOT
                  : motorized()       ? ON_FOOT
                                      : SKATE;
    if (motorized()) {
        if (motorcycling() && abs(pose.speed) > 5.8f) {
            say("SLOW DOWN OR PRESS T TO BAIL");
            return;
        }
        dismount(next);
        return;
    }
    if (request) {
        enterNearest(in.tap[MOTO_KEY]);
        return;
    }
    changeTravel(next);
    say(walking() ? "ON FOOT" : onBoard() ? "SKATEBOARD" : "BMX");
}

void Game::carImpact(V point, V normal, float closing, int other) {
    auto& car = street.cars[street.controlled];
    if (closing < 2.8f || car.rig.state.flash > .32f) return;
    street.crash(point, closing);
    auto load = [&](Vehicle& c, V force, float speed) {
        V f = c.facingDir(), r = rightOf(f), d = point - c.p;
        V local(limit(dot(f, d), -2.25f, 2.25f), .588f, limit(dot(r, d), -.94f, .94f));
        V inward(dot(f, force), 0, dot(r, force));
        c.rig.hit(local, inward, speed);
        return limit((local.x * inward.z - local.z * inward.x) * speed * .063f, -1.74f, 1.74f);
    };
    float severity = closing;
    bool copStrike = false;
    if (other >= 0) {
        auto& target = street.cars[other];
        if (motorbike(target.kind))
            severity *= .26f;
        else {
            severity *= target.kind == VAN ? .94f : .79f;
            // Ramming a stopped cruiser is a strike; a head-on collision with
            // moving traffic is just a crash (#16).
            copStrike = closing >= 5.f && abs(target.speed) < 2.5f &&
                        dot(normal, car.facingDir()) < -.4f &&
                        (policeVehicle(target.kind) || target.swat);
            target.addDamage(limit((closing - 2.6f) * .42f, 0.f, 10.f));
            load(target, -normal, closing * (car.kind == VAN ? .99f : .79f));
            if (closing > 6.f) {
                street.rageEject(other, pose.p);
                say("FENDER-BENDER   /   ROAD RAGE!", 1.8f);
            }
            target.rig.drift -= normal * min(9.7f, closing * .36f);
        }
    }
    car.addDamage(limit((closing - 2.6f) * .5f, 0.f, 12.f));
    car.rig.yawKick = load(car, normal, severity);
    impact = .27f;
    audio.play(closing > 6.6f ? CRUNCH : BUMP);

    if (closing > 8.1f && tape.lead.size() > 8) {
        wreck = Tape{};
        multiple = other >= 0;
        wreck.last.assign(tape.lead.begin(), tape.lead.end());
        wreck.title = string(models[car.kind]) + "   /   IMPACT";
        wreck.inPoint = now;
        wreck.outPoint = now + .46f;
        wreck.tail = 1.05f;
        wreck.award = int(closing * 2.237f + .5f);
        say("IMPACT    /    Z   REPLAY", 2.05f);
    }
    // Report last: dispatch can grow the vehicle list, and the references
    // above must stay valid until the impact is fully resolved.
    if (copStrike) report(1, true);
}

void Game::drive(const Input& in) {
    auto& c = street.cars[street.controlled];
    float speed = dot(velocity, c.facingDir()), dt = step;
    bool sport = c.kind == COUPE || c.kind == CONVERTIBLE, truck = c.kind == VAN || c.kind == TRUCK,
         slide = in.held[SPACE];
    // Issue #12: the handbrake pins the car, so throttle at walking pace lights
    // up the rear tyres. Steering walks the tail around, turning it into a donut.
    bool burnoutSpinning = slide && in.up() && abs(speed) < 6.f;
    // Issue #1: top speeds are now reachable. The old linear drag
    // (abs(speed)*.087) capped every car near 60-70 mph no matter the
    // nominal top. Quieter drag below 30 m/s, quadratic above, and much
    // higher geared tops: ~100 mph coupe, ~85 sedan/patrol/wagon,
    // ~72 van; issue #22 lifted the tops again so sixth gear is reached.
    // Damage progressively cuts power and top speed.
    float topBase = sport ? 53.f : truck ? (c.kind == TRUCK ? 30.f : 32.f) : 44.f;
    float top = topBase * mix(.45f, 1.f, c.damageFactor());
    float gas = (sport ? 13.2f : truck ? 8.1f : 10.6f) * c.damageFactor();
    // Speed-sensitive steering rack, shared by the bicycle model and the front hubs.
    float rate = mix(2.22f, 1.18f, limit(abs(speed) / top));
    float rack = atanf(2 * axle * rate * steering / max(7.6f, abs(speed)));
    c.rig.state.steer = rack;
    float turn = (speed * tanf(rack) / (2 * axle) * (slide ? 1.36f : 1.f) + c.rig.yawKick) * dt;
    if (burnoutSpinning) turn += steering * 1.95f * dt;
    if (c.vehicleDamage > 62.f) turn += sinf(now * 11.f + pose.p.x) * .011f * dt;
    c.rig.yawKick *= expf(-3.85f * dt);
    float yaw = pose.yaw + turn;
    if (!solidCar(pose.p, yaw)) pose.yaw = yaw;
    V f = forward(pose.yaw), r = rightOf(f);
    float grip = slide ? 2.9f : wet(pose.p) ? 6.9f : 11.7f;
    if (in.up()) speed += (speed < 0 ? 21 : gas) * dt;
    if (in.down()) speed -= (speed > 0 ? 22 : 6.68f) * dt;
    speed -= 9.2f * slopeAngle(pose.p, f) * dt;
    float drag = (in.up() || in.down() ? .11f : 1.92f) + abs(speed) * (abs(speed) > 30.f ? .055f : .028f) +
                 speed * speed * .0009f + (slide ? 14 : 0);
    speed = sign(speed) * max(0.f, abs(speed) - drag * dt);
    speed = limit(speed, -9.f, burnoutSpinning ? 3.5f : top);
    float slip = dot(velocity, r) * expf(-grip * dt);
    // A lit-up rear axle steps out, but only so far: the slide is held near
    // the tyre's own slip speed instead of building without limit.
    if (burnoutSpinning) slip = mix(slip, -steering * 2.2f, follow(9, dt));
    velocity = f * speed + r * slip;
    V prev = pose.p;
    V dest = prev + velocity * dt;
    auto wall = [&](V v) {
        if (solidCar(v, pose.yaw, &c.rig.state)) return true;
        for (float t : {-1.45f, 0.f, 1.45f}) {
            V p = v + f * t;
            if (ground(p) - floorLevel(p) > .42f) return true;
        }
        return false;
    };
    if (wall(dest)) {
        V a = dest, b = dest;
        a.x = prev.x;
        b.z = prev.z;
        V n;
        if (!wall(a)) {
            dest = a;
            n = X * (-sign(velocity.x));
        } else if (!wall(b)) {
            dest = b;
            n = Z * (-sign(velocity.z));
        } else {
            dest = prev;
            n = -unit(velocity);
        }
        float closing = -dot(velocity, n);
        float along = limit(-dot(n, f) * 4.65f, -1, 1), side = limit(-dot(n, r) * 3.66f, -1, 1);
        V point = prev + f * (2.246f * along) + r * (.932f * side);
        carImpact(point, n, closing);
        if (closing > 0) velocity += n * (closing * (closing > 3 ? 1.128f : 1.f));
    }
    pose.p = dest;
    pose.p.y = floorLevel(dest);
    pose.speed = dot(velocity, f);
    pose.wheel += pose.speed * dt / .348f;
    pose.lean = limit(slip * .028f, -.11f, .11f);
    pose.braking = slide || (in.down() && speed > 0);
    // Rubber and smoke from the slipping rear tyres.
    pose.burnout = burnoutSpinning;
    // A long burnout builds a cloud thick enough to break the pursuit (#26).
    if (burnoutSpinning)
        burnoutCharge = min(1.f, burnoutCharge + dt / 2.2f);
    else
        burnoutCharge = max(0.f, burnoutCharge - dt / 3.2f);
    pose.smokescreen = burnoutCharge > .62f ? burnoutCharge : 0.f;
    if (pose.smokescreen > 0 && heat > 0) {
        escape += step * 1.9f * pose.smokescreen;
        for (auto& cop : street.cars)
            if (cop.chasing && len((cop.p - pose.p).flat()) < 34.f) {
                cop.brake = max(cop.brake, .62f);
                cop.speed = min(cop.speed, 2.f);
                cop.planTime = .62f;
            }
        if (noticeTime <= 0) say("SMOKESCREEN", 1.1f);
    }
    if ((burnoutSpinning || (slide && len(velocity.flat()) > 4.f)) && now - lastSkid > .042f) {
        lastSkid = now;
        for (int side : {-1, 1})
            skid(pose.p - f * axle + r * (trackHalf * side), f, .3f);
        if (burnoutSpinning && noticeTime <= 0)
            say(abs(steering) > .35f ? "DONUT" : "BURNOUT", 1.1f);
    }
    c.p = pose.p;
    c.yaw = pose.yaw;
    c.wheel = pose.wheel;
    c.speed = pose.speed;
    if (in.tap[BOOST]) {
        audio.play(c.kind == VAN || c.kind == AMBULANCE ? HORN_TRUCK : HORN);
        street.honked(pose.p);
    }
}

void Game::skid(V p, V dir, float width) {
    auto marks = std::make_shared<vector<SkidMark>>();
    if (pose.skids)
        for (auto& mark : *pose.skids)
            if (now - mark.time < 9) marks->push_back(mark);
    if (marks->size() >= 180) marks->erase(marks->begin(), marks->begin() + 20);
    V q = p.flat();
    q.y = ground(q) + .012f;
    marks->push_back({q, dir, now, width});
    pose.skids = marks;
}

void Game::bail(V incoming, V normal, float strength, bool voluntary) {
    if (driving() || pose.skeleton) return;
    if (!voluntary && strength >= 4.5f) spatter(pose.p + Y * .98f, incoming);
    if (strength >= 5) street.crash(pose.p, strength);
    bool mounted = !walking();
    V dir = len(incoming.flat()) > .1f ? unit(incoming.flat()) : forward(pose.yaw);
    V side = rightOf(dir);
    float twist = dot(normal, side);
    float s = abs(twist) > .03f ? sign(twist) : sign(cosf(pose.pedal * 2 + pose.p.x * .61f));
    float speed = len(incoming.flat());
    float push = limit(strength * .305f, 1.8f, 5.24f);
    V motion = capped(incoming.flat() * .78f, 12.4f) + normal * (strength * .081f);
    motion.y = limit((contact == AIR ? max(ySpeed, 0.f) * .59f : 0.f) + push, 1.92f, 7.13f);
    V spinAxis =
        -side * (mounted ? limit(strength * .66f, 4.74f, 9.24f) : 3.55f) + dir * (s * 2.6f) + Y * (s * .98f);
    if (!mounted) motion.y *= .7f;
    riderFall.launch(placed(riderBones(pose, bike), rideFrame(pose)), motion + side * (s * .64f), spinAxis);
    if (mounted) {
        V toss =
            voluntary ? incoming.flat() * .66f : incoming.flat() * .218f + normal * min(strength * .395f, 5.f);
        toss += Y * (push * .48f + (contact == AIR ? ySpeed * .24f : 0)) - side * (s * 1.72f);
        if (motorcycling()) {
            auto& c = street.cars[street.controlled];
            c.spill = std::make_shared<LooseRide>();
            V push = voluntary ? toss : toss + incoming.flat() * .152f;
            c.spill->release(pose, push, -s);
            c.fallen = std::make_shared<const LoosePose>(c.spill->pose);
            c.p = pose.p;
            c.speed = 0;
            c.driven = false;
            c.abandoned = .01f;
            c.rig = {};
            c.brake = .45f;
            street.controlled = -1;
            moto = {};
            orbit = false;
            pose.braking = false;
            audio.play(CRUNCH);
        } else
            dropped.release(pose, toss, -s);
    }
    if (mounted || strength > 6) {
        wreck = Tape{};
        wreck.last.assign(tape.lead.begin(), tape.lead.end());
        wreck.inPoint = now;
        wreck.outPoint = now + 1.25f;
        wreck.tail = 1.66f;
        wreck.award = int(max(strength, speed) * 2.237f + .5f);
        wreck.title = motorcycling() ? string(models[pose.vehicleType]) + "   /   WIPEOUT"
                      : onBoard()    ? "SKATE   /   WIPEOUT"
                      : mounted      ? "BMX   /   WIPEOUT"
                                     : "ON FOOT   /   IMPACT";
        wipeout = true;
        waitingForCrash = queuedReplay;
    }
    tape.current.clear();
    tape.recording = false;
    tape.tail = 0;
    queuedReplay = false;
    line = {};
    chainTime = feedback = 0;
    chain = 0;
    railIndex = -1;
    contact = PAVEMENT;
    slope = hopBuffer = lipTime = ySpeed = landDip = 0;
    spin = flip = bar = {};
    velocity = {};
    steering = 0;
    pose.travel = ON_FOOT;
    pose.arcade.active = false;
    pose.arcade.flash = 0;
    pose.skeleton = std::make_shared<const Bones>(riderFall.points);
    pose.lean = pose.air = pose.pitch = pose.flip = pose.spin = pose.pedal = pose.grind = pose.tuck =
        pose.bar = pose.speed = pose.steer = 0;
    fight.cancel();
    fight.down = mounted ? 2.43f : 1.85f;
    fight.quiet = 3.2f;
    mercy = fight.down + .56f;
    if (mounted || strength > 6) say("WIPEOUT    /    Z   REPLAY", 1.84f);
    audio.play(THUD);
}

void Game::updateFall() {
    if (fight.down <= 0) {
        pose.skeleton.reset();
        pose.combat = {};
        pose.p = standAt;
        pose.p.y = ground(pose.p);
        cameraYaw = pose.yaw;
        hintTime = 4.8f;
        if (motorbike(pose.vehicleType)) {
            say("BACK UP   /   4  NEARBY MOTORCYCLE", 2.f);
            pose.vehicleType = TAXI;
        } else if (dropped.active)
            say("BACK UP   /   2  BMX     3  SKATE", 2.f);
        return;
    }
    if (fight.down > .61f) {
        FallWorld scene(riderFall.points[BELLY], street.cars);
        if (riderFall.tick(scene)) audio.play(BUMP);
        V pelvis = middle(riderFall.points, HIP);
        pose.p = pelvis;
        pose.p.y = max(floorLevel(pelvis), pelvis.y - .91f);
        if (fight.down <= .61f + step) {
            standAt = recoverySpot(pelvis, street.cars);
            V ahead = forward(pose.yaw);
            if (hardObstacle(standAt + ahead * .85f, .38f)) pose.yaw += PI;
        }
    } else {
        Pose up;
        up.travel = ON_FOOT;
        up.p = standAt;
        up.yaw = pose.yaw;
        standUp(riderFall, placed(riderBones(up, bike), rideFrame(up)), fight.down);
        pose.p = mix(pose.p, standAt, follow(12, step));
    }
    pose.skeleton = std::make_shared<const Bones>(riderFall.points);
    velocity = {};
}

bool Game::clearReach(V a, V b) const {
    for (float part : {.25f, .5f, .75f}) {
        V p = mix(a, b, part);
        if (hardObstacle(p, .085f, 1.13f)) return false;
        for (auto& car : street.cars) {
            V d = p - car.p;
            if (abs(d.x) > 2.69f || abs(d.z) > 2.69f) continue;
            V f = car.facingDir();
            if (motorcycling() && street.controlled >= 0 && &car == &street.cars[street.controlled]) continue;
            if (abs(dot(d, f)) < car.halfLength() - .034f && abs(dot(d, rightOf(f))) < car.halfWidth() - .039f)
                return false;
        }
    }
    return true;
}

void Game::spatter(V p, V dir) {
    if (!blood || overWater(p)) return;
    auto marks = std::make_shared<vector<SplashMark>>();
    if (pose.marks)
        for (auto& mark : *pose.marks)
            if (now - mark.time < 5) marks->push_back(mark);
    if (marks->size() >= 12) marks->erase(marks->begin());
    dir = unit(dir.flat());
    if (len(dir) < .5f) dir = forward(pose.yaw);
    V point = p.flat() + dir * .47f;
    point.y = ground(point) + .025f;
    marks->push_back({p, dir, point, now});
    pose.marks = marks;
}

void Game::toggleArcade() {
    if (contact != PAVEMENT) {
        say("LAND FIRST");
        return;
    }
    if (motorized()) {
        if (abs(pose.speed) > 1.5f) {
            say("STOP TO GET OUT");
            return;
        }
        dismount(ON_FOOT);
        if (!walking()) return;
    }
    if (!walking()) changeTravel(ON_FOOT);
    fight.cancel();
    pose.combat = {};
    auto& a = pose.arcade;
    a.active = !a.active;
    a.turn = a.flash = 0;
    hintTime = 6;
    say(a.active ? "9MM    /    J OR CLICK" : "ON FOOT   /   UNARMED", 1.5f);
    audio.play(TICK);
}

float Game::clipLine(V from, V to, int& vehicle) const {
    V d = to - from;
    float fraction = 1, distance = len(d), reach = (distance + 3) * (distance + 3);
    vehicle = -1;
    for (int i = 0; i < (int)street.cars.size(); i++) {
        auto& c = street.cars[i];
        V offset = from - c.p;
        if (dot(offset, offset) > reach) continue;
        float entry = 0, exit = fraction;
        auto axis = [&](float start, float delta, float half) {
            if (abs(delta) < .00001f) return abs(start) <= half;
            float lo = (-half - start) / delta, hi = (half - start) / delta;
            entry = max(entry, min(lo, hi));
            exit = min(exit, max(lo, hi));
            return entry <= exit;
        };
        V f = c.facingDir(), r = rightOf(f);
        float height = motorbike(c.kind) ? (c.spill        ? .5f
                                            : c.occupied() ? 1.75f
                                                           : 1.12f)
                                         : silhouetteOf(c.kind).roof;
        if (axis(dot(offset, f), dot(d, f), c.halfLength()) &&
            axis(dot(offset, r), dot(d, r), c.halfWidth()) &&
            axis(offset.y - height * .5f, d.y, height * .5f) && entry < fraction) {
            fraction = entry;
            vehicle = i;
        }
    }
    int steps = max(1, int(ceilf(distance * fraction / .2f)));
    for (int i = 1; i <= steps; i++) {
        float t = fraction * i / steps;
        V p = from + d * t;
        if (hardObstacle(p, .06f, p.y) || p.y < ground(p)) {
            vehicle = -1;
            return fraction * (i - 1) / steps;
        }
    }
    return fraction;
}

void Game::updateArcade(const Input& in) {
    auto& a = pose.arcade;
    a.flash = max(0.f, a.flash - step);
    a.delay = max(0.f, a.delay - step);
    if (a.refill > 0) {
        a.refill = max(0.f, a.refill - step);
        if (!a.refill) a.charges = 10;
    }
    if (!a.active || !walking() || pose.skeleton) return;
    V from = pose.p + Y * 1.32f, f = forward(pose.yaw), r = rightOf(f);
    int person = -1;
    float best = 100;
    a.focus = from + f * 26;
    for (int i = 0; i < (int)street.people.size(); ++i) {
        auto& w = street.people[i];
        if (w.fall || w.mode == SEATED || w.mode == ENTERING || w.mode == LEAVING) continue;
        V aim = w.p + Y * 1.1f, gap = aim - from;
        float depth = dot(gap, f), off = abs(dot(gap, r));
        if (depth < .1f || depth > 32 || off > .42f + depth * .148f || abs(gap.y) > 2.8f) continue;
        float rank = off * 1.82f + depth * .17f + off / (.38f + depth);
        if (rank >= best) continue;
        int car;
        if (clipLine(from, aim, car) < 1) continue;
        best = rank;
        person = i;
        a.focus = aim;
    }
    // LAN players (#6) are targets too; friendly fire mirrors single-player.
    aimedPeer = 0;
    if (net::lan.node.online()) {
        float t = net::lan.now();
        for (int slot = 1; slot <= net::kMaxPlayers; slot++) {
            net::Avatar r;
            if (!net::lan.node.sample(slot, t, r) || (r.flags & (net::AV_HIDDEN | net::AV_RAGDOLL)) ||
                r.travel == DRIVER)
                continue;
            V aim = r.p + Y * 1.1f, gap = aim - from;
            float depth = dot(gap, f), off = abs(dot(gap, rightOf(f)));
            if (depth < .1f || depth > 32 || off > .42f + depth * .148f || abs(gap.y) > 2.8f) continue;
            float rank = off * 1.82f + depth * .17f + off / (.38f + depth);
            int car;
            if (rank >= best || clipLine(from, aim, car) < 1) continue;
            best = rank;
            person = -1;
            aimedPeer = slot;
            a.focus = aim;
        }
    }
    a.locked = person >= 0 || aimedPeer;
    V dir = unit((a.focus - from).flat());
    a.turn = angleDiff(heading(dir), pose.yaw);
    if (a.delay || !a.charges || fight.down || fight.hurt || fight.attack || fight.blocking ||
        !(in.held[PUNCH] || in.tap[PUNCH] || in.tap[CLICK]))
        return;
    audio.play(POP);
    street.gunshot(pose.p);
    a.delay = .265f;
    a.flash = .14f;
    if (--a.charges == 0) a.refill = 1.05f;
    a.hit = person >= 0;
    a.spark = false;
    bool major = false, incident = false;
    if (aimedPeer) {
        a.contact = a.focus;
        a.hit = true;
        incident = true;
        spatter(a.contact, dir);
        net::Event e;
        e.kind = net::EV_HIT;
        e.value = aimedPeer;
        e.at = a.contact;
        net::lan.node.send(e);
    } else if (person >= 0) {
        auto& w = street.people[person];
        a.contact = a.focus;
        major = w.patrol >= 0;
        incident = true;
        spatter(a.contact, dir);
        Street::knockDown(w, dir * 5.65f, true);
    } else {
        int index;
        float part = clipLine(from, a.focus, index);
        a.contact = mix(from, a.focus, part);
        if (index >= 0) {
            auto& c = street.cars[index];
            major = policeVehicle(c.kind);
            incident = true;
            if (motorbike(c.kind) && c.occupied()) {
                spillBike(index, dir * 6.f);
                spatter(a.contact, dir);
                a.hit = true;
            } else {
                c.brake = max(c.brake, .85f);
                c.speed *= .68f;
                c.addDamage(3.5f);
                a.hit = true;
            }
        }
        a.spark = part < 1;
    }
    street.crash(incident ? a.contact : pose.p, 7.4f);
    if (incident) report(major ? 2 : 1);
    if (net::lan.node.online()) {
        net::Event e;
        e.kind = net::EV_SHOT;
        e.at = a.contact;
        net::lan.node.send(e);
    }
}

void Game::brawl(const Input& in) {
    Fighter& me = fight;
    auto& anim = pose.combat;
    auto decay = [](float& t) { t = max(0.f, t - step); };
    decay(me.hurt);
    decay(me.invulnerable);
    decay(me.quiet);
    decay(me.chainTime);
    decay(me.focus);
    decay(me.buffer);
    if (!me.chainTime) me.chain = 0;
    if (!me.buffer) me.queued = 0;
    if (!me.quiet && !me.down) me.health = min(100.f, me.health + step * 12);
    if (me.down > 0) {
        decay(me.down);
        if (!me.down) {
            me.health = max(me.health, 65.f);
            me.invulnerable = 1.56f;
            me.quiet = 2;
        }
    }
    bool ready = walking() && contact == PAVEMENT && !me.down;
    if (!ready) me.cancel();
    if (ready) {
        if ((!pose.arcade.active && in.tap[PUNCH]) || in.tap[KICK]) {
            me.queued = in.tap[KICK] ? 4 : 1;
            me.buffer = .24f;
        }
        if (!me.attack && !me.hurt) {
            int action = me.queued                                 ? me.queued
                         : in.held[KICK]                           ? 4
                         : (!pose.arcade.active && in.held[PUNCH]) ? 1
                                                                   : 0;
            if (action) {
                me.attack = action == 4 ? 4 : 1 + me.chain % 3;
                me.queued = 0;
                me.clock = 0;
                me.focus = 2.12f;
                audio.play(SWISH);
            }
        }
    }
    me.blocking = ready && !me.attack && !me.hurt && in.held[GUARD];
    me.guardTime = me.blocking ? me.guardTime + step : 0;
    if (me.blocking) me.focus = .44f;
    int target = -1;
    V facingNow = forward(pose.yaw);
    float best = 10;
    if (ready && me.focus > 0)
        for (int i = 0; i < (int)street.people.size(); i++) {
            auto& w = street.people[i];
            V gap = w.p - pose.p;
            float distance = len(gap.flat()), angle = dot(unit(gap.flat()), facingNow);
            if (w.mode == SEATED || w.mode == ENTERING || w.mode == LEAVING) continue;
            if (w.fall > 0 || abs(gap.y) > .73f || distance > 3.74f || angle < .05f) continue;
            float cost = distance - .46f * angle - (w.aggro > 0 ? .42f : 0.f);
            if (cost < best && clearReach(pose.p, w.p)) {
                target = i;
                best = cost;
            }
        }
    me.opponent = target;
    if (target >= 0 && (me.attack || me.blocking)) {
        V dir = street.people[target].p - pose.p;
        pose.yaw += angleDiff(heading(dir), pose.yaw) * follow(23, step);
    }
    bool boot = me.attack == 4;
    float duration = boot ? .667f : me.attack == 3 ? .485f : .337f;
    float strike = boot ? .298f : me.attack == 3 ? .206f : .147f;
    float power = 0;
    if (me.attack) {
        me.clock += step;
        power = smooth(me.clock / strike) * smooth((duration - me.clock) / (duration - strike));
        if (me.clock >= strike && me.clock - step < strike && target >= 0) {
            auto& w = street.people[target];
            V d = w.p - pose.p, dir = unit(d.flat());
            if (len(d.flat()) < (boot ? 1.55f : 1.29f) && dot(dir, forward(pose.yaw)) > .55f &&
                abs(d.y) < .64f) {
                bool finish = me.attack == 3;
                w.health -= boot ? 56 : finish ? 47 : 29;
                w.yaw = heading(-dir);
                w.stun = boot ? .435f : .261f;
                w.aggro = 7.4f;
                w.swing = 0;
                w.delay = .405f;
                w.impulse = dir * (boot ? 3.56f : 1.37f);
                me.chain = boot ? 0 : me.attack;
                me.chainTime = .95f;
                me.quiet = 2;
                audio.play(THUD);
                if (!heat && w.health <= 0) report(1);
                if (w.health <= 0) {
                    spatter(w.p + Y * 1.23f, dir);
                    Street::knockDown(w, dir * (boot ? 6.9f : 4.96f));
                    me.chain = 0;
                    say("KNOCKDOWN", 1.16f);
                } else
                    say(boot ? "KICK" : me.attack == 1 ? "JAB" : "CROSS", .43f);
            }
        }
        if (me.clock >= duration) {
            me.attack = 0;
            power = 0;
        }
    }
    anim.left = me.attack == 1 ? power : 0;
    anim.right = me.attack == 2 || me.attack == 3 ? power : 0;
    anim.kick = boot ? power : 0;
    anim.guard = mix(anim.guard, me.blocking ? 1.f : 0.f, follow(24, step));
    anim.stance = mix(anim.stance, ready && me.focus > 0 ? 1.f : 0.f, follow(12, step));
    anim.reel = limit(me.hurt * 3.9f);
    anim.down = smooth((1.85f - me.down) / .32f) * smooth(me.down / .57f);
    for (auto& w : street.people)
        if (w.aggro > 0 && w.mode != SEATED) {
            w.idle = w.escapeTime = w.startle = w.combat.flinch = 0;
            w.combat.stride = 1;
            decay(w.aggro);
            decay(w.delay);
            decay(w.stun);
            V d = pose.p - w.p;
            float distance = len(d.flat());
            V dir = unit(d.flat());
            // Road rage (#20): an angered driver keeps after the car. He cannot
            // reach through the bodywork, so he pounds on it until the player
            // stops and steps out, then the on-foot fight takes over.
            bool inCar = false;
            float reach = inCar ? 16.f : 8.2f;
            if (me.down || w.fall || !w.aggro || distance > reach || abs(d.y) > (inCar ? 1.7f : 1.1f)) {
                w.combat = {};
                w.aggro = w.swing = 0;
                w.panic = 2.38f;
                w.health = 100;
                continue;
            }
            w.yaw += angleDiff(heading(dir), w.yaw) * follow(14, step);
            float pace = w.stun || w.swing ? 0 : limit((distance - .89f) * 4, -1.6f, 3.5f);
            V next = w.p + (dir * pace + w.impulse) * step;
            w.impulse *= expf(-9.7f * step);
            if (!hardObstacle(next, .32f) && clearReach(w.p, next)) {
                w.phase += dot(dir, next - w.p) * 4.89f;
                w.p = next;
            }
            w.p.y = ground(w.p);
            float attackAt = inCar ? 3.4f : 1.24f;
            if (!w.swing && !w.stun && !w.delay && distance < attackAt && clearReach(w.p, pose.p)) {
                w.swing = .704f;
                w.delay = 1.26f;
            }
            float old = w.swing;
            decay(w.swing);
            if (inCar) {
                if (old > .225f && w.swing <= .225f && distance < 3.5f && abs(pose.speed) < 2.5f) {
                    street.cars[street.controlled].addDamage(.35f);
                    audio.play(BUMP);
                    say("ROAD RAGE   /   GET OUT AND FIGHT", .9f);
                }
            } else if (old > .225f && w.swing <= .225f && distance < 1.32f && ready && !me.invulnerable &&
                       clearReach(w.p, pose.p)) {
                bool guarded = me.blocking && dot(-dir, forward(pose.yaw)) > .39f;
                bool parry = guarded && me.guardTime < .26f;
                if (guarded) {
                    audio.play(TICK);
                    say(parry ? "PARRY" : "BLOCK", .57f);
                    if (parry) {
                        w.stun = .69f;
                        w.swing = 0;
                        w.impulse = -dir * 2.8f;
                    }
                } else {
                    audio.play(THUD);
                    me.hurt = .294f;
                    me.attack = 0;
                    // Issue #33: the stagger after a landed punch is what breaks
                    // a punch chain. It used to be a flat .42 s, shorter than the
                    // attacker's 1.26 s recovery, so a thug could keep you pinned
                    // hit-after-hit while you could never act. Now the player
                    // gets a clear window, and repeated hits in one beating
                    // (me.quiet still running) extend it further.
                    float stagger = me.quiet > 0 ? .95f : .68f;
                    me.invulnerable = stagger;
                    me.quiet = 3.4f;
                    me.focus = 2.42f;
                    me.health = max(0.f, me.health - 23.f);
                    velocity += dir * 3.62f;
                    w.impulse = -dir * 2.4f;  // attacker recoils a step: no corner pinning
                    if (me.health <= 0) {
                        bail(dir * 4.6f, dir, 4.6f);
                        say("DOWN   /   GETTING BACK UP", 1.65f);
                    } else
                        say("HIT", .42f);
                }
            }
            w.combat.stance = 1;
            w.combat.guard = smooth((w.swing - .23f) / .16f);
            w.combat.right = smooth((.43f - w.swing) / .205f) * smooth(w.swing / .225f);
            w.combat.reel = mix(w.combat.reel, limit(w.stun * 4.6f), follow(28, step));
        }
    if (target >= 0) me.targetHealth = street.people[target].fall ? 0 : street.people[target].health;
}

float Game::supportHeight(const V& p, int& car) const {
    float h = ground(p);
    car = -1;
    for (int i = 0; i < (int)street.cars.size(); i++) {
        const auto& c = street.cars[i];
        if (i == street.controlled || motorbike(c.kind) || c.spill) continue;
        V f = c.facingDir(), r = rightOf(f), d = p - c.p;
        if (abs(dot(d, f)) > c.halfLength() + .05f || abs(dot(d, r)) > c.halfWidth() + .05f) continue;
        float roof = c.p.y + silhouetteOf(c.kind).roof;
        // Only a body at or above roof height stands on it; walking beside
        // the car stays on the pavement. Issue #35: a body still rising
        // engages the roof only near the roofline (a small scramble step
        // up), while a falling body keeps the forgiving #25 band so a
        // jump cresting just short of the roof still lands on it.
        float engage = roof - (ySpeed > 0 ? .3f : .4f);
        if (p.y >= engage && roof > h) {
            h = roof;
            car = i;
        }
    }
    return h;
}

void Game::walk(const Input& in) {
    V f = forward(pose.yaw);
    float speed = (int(in.up()) - int(in.down())) * (in.held[BOOST] ? 7.15f : 3.46f);
    if (speed < 0) speed *= .7f;
    V desired = f * speed;
    if (fight.down || fight.hurt)
        desired = {};
    else if (fight.attack || fight.blocking) {
        float forwardDrive = (int(in.up()) - int(in.down())) * 1.87f;
        if (fight.opponent >= 0) {
            float gap = len((street.people[fight.opponent].p - pose.p).flat());
            float ideal = fight.attack == 4 ? 1.05f : .881f;
            if (fight.attack)
                forwardDrive = limit((gap - ideal) * 18.f, -1.92f, 6.58f);
            else if (gap < .92f)
                forwardDrive = min(forwardDrive, 0.f);
        } else if (fight.attack)
            forwardDrive = 1.f;
        desired = f * forwardDrive + rightOf(f) * (in.steer() * (fight.blocking ? 2.27f : .38f));
    }
    velocity = mix(velocity, desired,
                   follow(fight.hurt || fight.down ? 6.3f
                          : fight.attack           ? 34.f
                          : contact == AIR         ? 4.4f
                                                   : 14.f,
                          step));
    if (contact == PAVEMENT && hopBuffer > 0 && !fight.down && !fight.hurt && !fight.attack) {

        contact = AIR;
        // Issue #35: the old 5.52 hop crested at ~0.95 m, below every
        // roof-engagement line, so no on-foot jump could ever reach a
        // roof. 6.54 matches the bike/rail hops and crests at ~1.34 m,
        // enough for ordinary car roofs (not vans/trucks).
        ySpeed = 6.54f;
        hopBuffer = 0;
        audio.play(JUMP);
    }
    move();
    int support = -1;
    float floor = supportHeight(pose.p, support);
    // Standing on a moving car carries the rider with it (#25).
    if (contact == PAVEMENT && support >= 0) {
        surf = support;
        const auto& c = street.cars[support];
        pose.p += c.facingDir() * (c.speed * step) + c.rig.drift * step;
        floor = supportHeight(pose.p, support);
    } else if (contact != AIR)
        surf = -1;
    if (contact == PAVEMENT && floor < pose.p.y - .26f) {
        contact = AIR;
        ySpeed = 0;
    }
    if (contact == AIR) {
        ySpeed -= gravity * step;
        pose.p.y += ySpeed * step;
        if (pose.p.y <= floor) {
            contact = PAVEMENT;
            ySpeed = 0;
            pose.p.y = floor;
            audio.play(BUMP);
        }
    } else
        pose.p.y = floor;
    pose.speed = dot(velocity, f);
    pose.pedal += pose.speed * step * (in.held[BOOST] ? 1.87f : 2.66f);
    pose.lean = mix(pose.lean, steering * min(.19f, abs(speed) * .032f), follow(8, step));
    pose.steer = steering * .29f;
    pose.air = contact == AIR ? max(0.f, pose.p.y - floor) : 0;
}

void Game::collisions() {
    bool alertPatrol = false;
    V f = forward(pose.yaw);
    for (int k = 0; k < (int)street.cars.size(); k++) {
        auto& c = street.cars[k];
        if (k == street.controlled || len(c.p - pose.p) > 5.4f || pose.p.y > c.p.y + 1.46f) continue;
        // Walking above a body drops onto its roof instead of being shoved off
        // the side (#25). Issue #35: a player who jumped toward the car and
        // will crest over the roofline is not ejected sideways mid-jump
        // either; the roof support in walk() catches them on the way over.
        // A jump into the side that cannot clear the roof still bounces off.
        const auto& sil = silhouetteOf(c.kind);
        bool willClear = walking() && contact == AIR && ySpeed > 0 &&
                         pose.p.y >= c.p.y + sil.belt - .1f &&
                         pose.p.y + ySpeed * ySpeed / (2 * gravity) >= c.p.y + sil.roof - .32f;
        if (walking() && (k == surf || pose.p.y >= c.p.y + sil.roof - .32f || willClear)) continue;
        V front = c.facingDir(), side = rightOf(front);
        if (c.spill && c.spill->age < .72f) continue;
        if (c.spill && walking()) continue;
        float pad = driving() ? .91f : motorcycling() ? .334f : .36f;
        for (float x : {0.f, -1.f, 1.f}) {
            V q = pose.p + f * (x * (driving() ? 1.34f : motorcycling() ? .702f : walking() ? .08f : .38f));
            V d = q - c.p;
            float u = dot(d, front), v = dot(d, side);
            float depthX = c.halfLength() + pad - abs(u), depthZ = c.halfWidth() + pad - abs(v);
            if (depthX <= 0 || depthZ <= 0) continue;
            V normal = depthX < depthZ ? front * sign(u) : side * sign(v);
            V touch = c.p + front * limit(u, -c.halfLength(), c.halfLength()) +
                      side * limit(v, -c.halfWidth(), c.halfWidth());
            float depth = min(depthX, depthZ);
            if (driving()) {
                V patch = touch - pose.p, r = rightOf(f);
                V theirDent = c.rig.state.deformation({u, .58f, v});
                V ourDent =
                    street.cars[street.controlled].rig.state.deformation({dot(patch, f), .58f, dot(patch, r)});
                depth += limit(
                    dot(normal, front * theirDent.x + side * theirDent.z - f * ourDent.x - r * ourDent.z),
                    -.53f, 0);
                if (depth <= 0) continue;
                float closing = -dot(velocity - front * c.speed - c.rig.drift, normal);
                carImpact(touch, normal, closing, k);
                if (closing > 3 && policeVehicle(c.kind) && !c.chasing) alertPatrol = true;
            }
            V corrected = pose.p + normal * min(.43f, depth + .003f);
            if (driving() ? !solidCar(corrected, pose.yaw) : !blocked(corrected)) pose.p = corrected;
            float relative = dot(velocity - front * c.speed, normal);
            float closingSpeed = c.speed;
            if (motorbike(c.kind) && !c.spill && relative < -5.6f && mercy <= 0) {
                if (c.occupied() || policeVehicle(c.kind)) alertPatrol = true;
                spillBike(k, normal * relative);
            }
            if (!driving() && mercy <= 0 && relative < -(walking() ? 6.85f : 5.9f)) {
                V incoming = velocity + normal * max(0.f, dot(front * closingSpeed, normal) * .84f);
                if (motorcycling() && !motorbike(c.kind)) {
                    c.rig.hit({dot(touch - c.p, front), .571f, dot(touch - c.p, side)},
                              {-dot(normal, front), 0, -dot(normal, side)}, -relative * .372f);
                    c.rig.drift -= normal * min(2.f, -relative * .1f);
                }
                if (!c.chasing) {
                    c.brake = .72f;
                    c.speed = 0;
                }
                bail(incoming, normal, -relative);
                if (alertPatrol) reportCollision();
                return;
            }
            if (c.spill && driving() && relative < 0) {
                velocity += normal * (-relative * .144f);
                if (c.spill->age > .72f) {
                    c.spill->age = .04f;
                    c.spill->velocity -= normal * min(12.f, -relative * .5f);
                    c.spill->omega -= front * 2.48f;
                }
                break;
            }
            if (relative < 0) {
                // Project approaching velocity away from the contact normal.
                // A pursuing car may block the player but cannot launch them.
                float bounce = c.chasing ? -dot(velocity, normal) : -relative * 1.075f;
                velocity += normal * limit(bounce, 0, driving() ? 50 : 10);
            }
            if (!c.chasing && relative < -1.f) {
                if (driving() && c.track >= 0 && dot(f, front) > .74f && u < 0)
                    c.speed = min(c.cruise + 3.f, max(4.f, c.speed + 1.5f));
                else {
                    c.brake = .54f;
                    c.speed = 0;
                }
            }
            if (relative < -2.42f && impact <= 0) {
                if (!driving()) street.crash(touch, -relative);
                audio.play(BUMP);
                impact = .38f;
                if (policeVehicle(c.kind) && !c.chasing) alertPatrol = true;
            }
            break;
        }
    }
    if (motorized()) {
        auto& c = street.cars[street.controlled];
        if (driving()) pose.p.y = floorLevel(pose.p);
        c.p = pose.p;
        pose.speed = c.speed = dot(f, velocity);
    }
    if (alertPatrol) reportCollision();
    if (mercy > 0 || walking() || len(velocity) < 2.24f) return;
    for (auto& w : street.people) {
        V d = w.p - pose.p;
        if (w.mode == SEATED || w.mode == ENTERING || w.mode == LEAVING) continue;
        if (w.fall > 0 || abs(d.y) > 1.28f ||
            abs(dot(d, f)) > (driving()        ? 2.49f
                              : motorcycling() ? 1.19f
                              : onBoard()      ? .66f
                                               : .91f) ||
            abs(dot(d, rightOf(f))) > (driving() ? 1.17f : .53f))
            continue;
        float speed = len(velocity);
        bool hard = !driving() && speed > 8.72f && abs(dot(d, rightOf(f))) < .393f;
        if (speed > 5.4f) spatter(w.p + Y * 1.07f, velocity);
        // A car above city speed, or a fast motorbike, leaves a casualty for EMS.
        bool serious = (driving() && speed > 7.5f) || (motorcycling() && speed > 9.5f);
        Street::knockDown(w, unit(velocity) * limit(speed * .73f + 1.68f, 3, 12.f), serious);
        if (!hard) street.crash(w.p, speed);
        if (hard)
            bail(velocity, -unit(velocity), speed);
        else {
            velocity *= driving() ? .88f : .54f;
            mercy = .24f;
        }
        audio.play(BUMP);
        int oldHeat = heat;
        reportCollision();
        if (!hard && heat > oldHeat) say("COLLISION   /   POLICE ALERTED", 1.82f);
        break;
    }
}

void Game::relocate(int id, bool newSession) {
    if (newSession || street.routes.empty())
        reset(true);
    else {
        clearPursuit();
        reset();
    }
    if (id == stopCount - 2) {
        pose.p = {0, 0, 26};
        area = district();
        street.snapshot(pose);
        tape.lead.clear();
        tape.sample(pose);
        noticeTime = 0;
        return;
    }
    V at = stops[id].pos;
    if (!street.walkClear(at, .63f)) {
        for (int j = 1; j < 500; j++) {
            V trial = at + forward(j * 2.39996f) * (.54f * sqrtf(j));
            if (street.walkClear(trial, .63f)) {
                at = trial;
                break;
            }
        }
    }
    pose.p = at;
    pose.p.y = ground(at);
    pose.yaw = cameraYaw = stops[id].yaw;
    cameraY = pose.p.y;
    idleOrbit = 0;
    gaze = 0;
    camera = 0;
    area = stops[id].title;
    districtTime = 4;
    if ((midtown(at) || id == stopCount - 1) && !replicatedWorld()) {
        V f = forward(pose.yaw);
        for (V offset : {V(2.69f, 0, -2.1f), V(-2.66f, 0, -2.1f), V(2.66f, 0, .05f), V(-2.45f, 0, .13f)}) {
            V p = pose.p + rightOf(f) * offset.x - f * offset.z;
            if (street.nearest(at, true) >= 0) break;
            if (!street.walkClear(p, .59f) || hardObstacle(p - f, .5f) || hardObstacle(p + f, .5f)) continue;
            street.parked(p, f, id % 4 == 2 ? CRUISER : SPORTBIKE);
            break;
        }
        if (!replicatedWorld()) street.streamCity(pose.p);  // v4: host streams the city
    }
    street.snapshot(pose);
    tape.lead.clear();
    tape.sample(pose);
    noticeTime = 0;
    hintTime = 8.5f;
}

void Game::respawn() {
    if (midtown(pose.p))
        relocate(closestStop(pose.p));
    else
        reset();
}

void Game::rideSubway(int station) {
    const auto& list = stations();
    if (station < 0 || station >= (int)list.size()) return;
    V at = list[station].pos;
    // Step out beside the entrance, on the pavement.
    pose.p = at;
    if (!street.walkClear(pose.p, .5f)) {
        for (int j = 1; j < 300; j++) {
            V trial = at + forward(j * 2.39996f) * (.46f * sqrtf(j));
            if (street.walkClear(trial, .5f)) { pose.p = trial; break; }
        }
    }
    pose.p.y = floorLevel(pose.p);
    pose.yaw = cameraYaw = list[station].yaw;
    velocity = {};
    if (!replicatedWorld()) street.streamCity(pose.p);  // host streams the city on clients (v4)
    street.snapshot(pose);
    tape.lead.clear();
    tape.sample(pose);
    mode = RIDE;
    if (!list[station].name.empty())
        say(fmt("SUBWAY   /   %s", list[station].name.c_str()), 2.2f);
    else
        say(fmt("SUBWAY   /   %s", list[station].line.c_str()), 2.2f);
    audio.play(START);
    hintTime = 4.f;
}

// ---------------------------------------------------------------------------
// LAN multiplayer (issue #6). Everything below is inert until the player
// hosts or joins from the garage LAN menu (F9).

namespace {

// (issue #28) capsule radius + local-frame seat offset, shared by the
// pushout and shared-ride code below; pure helpers live in ragdoll.h.
float playerRadiusFor(const net::Avatar& a) {
    return a.travel == DRIVER ? 1.15f : a.travel == MOTO ? .5f : .45f;
}
const char* rideName(int travel) {
    switch (travel) {
    case BMX: return "ON THE BMX";
    case ON_FOOT: return "ON FOOT";
    case SKATE: return "ON A SKATEBOARD";
    case DRIVER: return "DRIVING";
    case MOTO: return "ON A MOTORCYCLE";
    }
    return "";
}

float wrapAngle(float a) {
    a = fmodf(a, TAU);
    return a < 0 ? a + TAU : a;
}

}  // namespace

string defaultPlayerName() {
    const char* env = getenv("USER");
    if (!env || !*env) env = getenv("USERNAME");
    string name;
    for (const char* c = env ? env : ""; *c && name.size() < net::kNameMax; c++)
        if (isalnum(uint8_t(*c)) || *c == ' ' || *c == '-' || *c == '_') name += char(toupper(uint8_t(*c)));
    return name.empty() ? string("PLAYER") : name;
}

net::Avatar Game::avatar() const {
    net::Avatar a;
    const Pose& p = pose;
    a.p = p.p;
    a.yaw = p.yaw;
    a.speed = p.speed;
    a.pitch = p.pitch;
    a.lean = p.lean;
    a.spin = p.spin;
    a.flip = p.flip;
    a.bar = p.bar;
    a.steer = p.steer;
    a.tuck = p.tuck;
    a.air = p.air;
    a.grind = p.grind;
    // Phases grow without bound over a long ride; only their angle matters.
    a.pedal = wrapAngle(p.pedal);
    a.wheel = wrapAngle(p.wheel);
    a.travel = uint8_t(p.travel);
    static_assert(net::kMaxVehicle == CONVERTIBLE && net::kMaxTravel == MOTO, "keep net bounds in step with the enums");
    a.vehicleType = uint8_t(p.vehicleType < 0 || p.vehicleType > CONVERTIBLE ? 0 : p.vehicleType);
    a.paint = uint8_t(p.paint < 0 || p.paint > net::kMaxPaint ? 0 : p.paint);
    // Shared ride (#28): seated in another player's vehicle. The local
    // driver keeps seat 0; a passenger reports the driver's travel kind
    // so peers draw the right seat (and skip their own vehicle copy).
    // Locally we are drawn with the driver's vehicle (pose.travel stays
    // ON_FOOT while riding along, and the driver ghost supplies the car
    // on every peer) — but the wire travel must name the seat kind.
    if (rideDriver) a.travel = uint8_t(rideSeat == 2 ? MOTO : DRIVER);
    if (rideDriver) {
        a.flags |= net::AV_PASSENGER;
        a.seat = uint8_t(rideDriver);
        a.vehicleType = uint8_t(p.vehicleType < 0 || p.vehicleType > CONVERTIBLE ? 0 : p.vehicleType);
    }
    a.bike = uint8_t(bike < 0 || bike > 2 ? 0 : bike);
    if (mode == GARAGE || mode == MULTIPLAYER || mode == SUBWAY || p.underground) a.flags |= net::AV_HIDDEN;
    if (p.braking) a.flags |= net::AV_BRAKING;
    if (p.burnout) a.flags |= net::AV_BURNOUT;
    if (p.arcade.active) a.flags |= net::AV_ARMED;
    if (p.skeleton) {
        a.flags |= net::AV_RAGDOLL;
        for (int i = 0; i < net::kJoints; i++) a.bones[size_t(i)] = (*p.skeleton)[size_t(i)];
    }
    return a;
}

void Game::lanSay(const string& text, int slot) {
    lanFeed.push_back({text, 0.f, slot});
    while (lanFeed.size() > 5) lanFeed.pop_front();
}

bool Game::replicatedWorld() const {
    // True on a seated client once the host's world has started arriving
    // (first complete generation). Before that the local street still
    // shows, so the join never flashes an empty city.
    return net::lan.node.followsHostWorld() && net::lan.node.npcGeneration() > 0;
}

void Game::pumpNpcWorld() {
    auto& node = net::lan.node;
    if (node.role() == net::Node::HOST) {
        // Hand this tick's street to the session (protocol v4): the host
        // simulates, clients render. vector<Npc> is rebuilt every frame;
        // Node copies what it sends and keeps nothing between calls.
        vector<net::Npc> world;
        street.gatherNpcs(world);
        node.setNpcs(world);
    } else if (replicatedWorld()) {
        // Sample every entity the host sent this generation. Applying is
        // a straight pool overwrite; the controlled car is skipped
        // inside, so the local ride (and its avatar) is never disturbed.
        street.applyReplicated(node.npcs(), net::lan.now());
    }
}

void Game::pumpNetwork() {
    auto& lan = net::lan;
    for (auto& line : lanFeed) line.age += step;
    while (!lanFeed.empty() && lanFeed.front().age > 6.f) lanFeed.pop_front();
    lan.browse(mode == MULTIPLAYER);
    lan.update(avatar(), dayNight.clockHours);
    pumpNpcWorld();
    auto& node = lan.node;
    string why;
    if (node.takeEnded(why)) {
        say(why, 3.f);
        lanFeed.clear();
    }
    if (!node.online()) return;
    // Shared world (v4): when the session ends the client is single
    // player again; clear the park flags so its street wakes up clean.
    if (!node.online() && !street.cars.empty() && street.cars[0].hidden)
        for (auto& c : street.cars) c.hidden = false;
    // The host owns the session clock: joiners see the same time of day.
    if (node.followsHostClock()) {
        dayNight.clockHours = node.clockHour();
        dayNight.evaluate();
    }
    if (!node.online() && rideDriver) { rideDriver = 0; rideSeat = 0; lanSeat = 0; peerSeat.fill(0); }
    net::Avatar spawn;
    if (node.takeSpawn(spawn)) spawnBeside(spawn);
    for (const auto& e : node.takeEvents()) lanEvent(e);
    if (mode == GARAGE || mode == MULTIPLAYER) return;
    // Announce our own discrete changes on the reliable channel.
    int travel = int(pose.travel), vehicle = driving() || motorcycling() ? pose.vehicleType : -1;
    if (travel != lanTravel || vehicle != lanVehicle) {
        if (lanTravel >= 0) {
            net::Event e;
            e.kind = net::EV_MOUNT;
            e.value = travel;
            e.extra = vehicle;
            e.at = pose.p;
            node.send(e);
        }
        lanTravel = travel;
        lanVehicle = vehicle;
    }
    // Shared rides (#28): announce seat changes on the reliable channel
    // so the host's relay ordering decides who sits where.
    int seatNow = rideDriver ? rideDriver : 0;
    if (seatNow != lanSeat) {
        net::Event e;
        e.kind = net::EV_SEAT;
        e.value = seatNow;
        e.extra = rideDriver ? rideSeat : 0;
        e.at = pose.p;
        node.send(e);
        lanSeat = seatNow;
    }
    bool down = pose.skeleton != nullptr;
    if (down && !lanDown) {
        net::Event e;
        e.kind = net::EV_BAIL;
        e.at = pose.p;
        node.send(e);
    }
    lanDown = down;
}

void Game::spawnBeside(const net::Avatar& host) {
    // A fresh run in the host's world, standing next to them.
    reset(true);
    V f = forward(host.yaw), r = rightOf(f), at = host.p.flat();
    for (V offset : {r * 2.6f, -r * 2.6f, -f * 3.4f, f * 3.4f, r * 4.6f, -r * 4.6f, -f * 6.f}) {
        V trial = at + offset;
        if (street.walkClear(trial, .63f) && !hardObstacle(trial, .5f)) {
            at = trial;
            break;
        }
    }
    pose.p = at;
    pose.p.y = ground(at);
    pose.yaw = cameraYaw = host.yaw;
    cameraY = pose.p.y;
    idleOrbit = 0;
    area = district();
    districtTime = 4;
    if (midtown(at) && !replicatedWorld()) street.streamCity(pose.p);
    street.snapshot(pose);
    tape.lead.clear();
    tape.sample(pose);
    lanTravel = -1;
    lanDown = false;
    say("JOINED   /   " + net::lan.node.peer(1).name + "'S GAME", 3.f);
}

void Game::lanEvent(const net::Event& e) {
    const auto& node = net::lan.node;
    string who = node.peer(e.origin).name;
    if (who.empty()) who = e.text.empty() ? "PLAYER" : e.text;
    switch (e.kind) {
    case net::EV_JOIN:
        lanSay(who + "   JOINED", e.origin);
        say(who + " JOINED THE GAME", 2.2f);
        audio.play(TICK);
        break;
    case net::EV_LEAVE:
        lanSay((e.text.empty() ? who : e.text) + "   LEFT", e.origin);
        break;
    case net::EV_MOUNT:
        lanSay(who + "   " + rideName(e.value), e.origin);
        break;
    case net::EV_BAIL:
        lanSay(who + "   BAILED", e.origin);
        break;
    case net::EV_SEAT: {
        // Mirror seat occupancy (#28); value 0 = left the vehicle.
        if (e.origin >= 1 && e.origin <= net::kMaxPlayers)
            peerSeat[size_t(e.origin)] = e.value;
        string seatName = e.extra == 2 ? "ON THE BACK" : "IN THE CAR";
        lanSay(who + (e.value ? "   CLIMBED " + seatName : "   GOT OUT"), e.origin);
        break;
    }
    case net::EV_TRICK:
        lanSay(who + "   " + e.text + fmt("   +%d", e.value), e.origin);
        break;
    case net::EV_SHOT: {
        net::Avatar a;
        if (net::lan.node.sample(e.origin, net::lan.now(), a)) {
            V from = a.p + Y * 1.32f;
            shot(from, e.at);
            if (len(a.p - pose.p) < 70.f) audio.play(POP);
            street.gunshot(a.p);
        }
        break;
    }
    case net::EV_HIT:
        if (e.value == node.slot()) {
            lanSay(who + "   SHOT YOU", e.origin);
            net::Avatar a;
            V dir = forward(pose.yaw + PI);
            if (net::lan.node.sample(e.origin, net::lan.now(), a) && len((pose.p - a.p).flat()) > .1f)
                dir = unit((pose.p - a.p).flat());
            if (!driving() && !pose.skeleton && mode == RIDE) {
                spatter(pose.p + Y * 1.1f, dir);
                bail(dir * 5.65f, dir, 4.f, false);
            }
        } else {
            string target = node.peer(e.value).name;
            lanSay(who + "   SHOT   " + (target.empty() ? string("PLAYER") : target), e.origin);
        }
        break;
    }
}

void Game::appendRemotePlayers(Pose& out) const {
    const auto& node = net::lan.node;
    if (!node.online() || mode == PLAYBACK) return;
    float t = net::lan.now();
    // First pass: sample every peer once so passengers can be seated
    // from their driver's (interpolated) avatar even when packet order
    // varies (#28).
    net::Avatar bySlot[net::kMaxPlayers + 1];
    bool hasSlot[net::kMaxPlayers + 1] = {};
    for (int s = 1; s <= net::kMaxPlayers; s++)
        hasSlot[s] = node.sample(s, t, bySlot[s]) && !(bySlot[s].flags & net::AV_HIDDEN);
    for (int slot = 1; slot <= net::kMaxPlayers; slot++) {
        net::Avatar a = bySlot[slot];
        if (!hasSlot[slot]) continue;
        // A passenger is carried by the driver's transform: its own
        // snapshot position is advisory, the seat offset is authoritative
        // so driver and passenger can never drift apart on screen.
        bool passenger = (a.flags & net::AV_PASSENGER) && a.seat >= 1 && a.seat <= net::kMaxPlayers;
        const net::Avatar* drv = passenger && hasSlot[a.seat] ? &bySlot[a.seat] : nullptr;
        if (passenger && drv && !(drv->flags & net::AV_RAGDOLL)) {
            int kind = a.travel;
            a.p = seatWorld(drv->p, drv->yaw, kind == MOTO, kind == MOTO ? 2 : 1);
            a.yaw = drv->yaw;
            a.speed = drv->speed;
        }
        if (len(a.p - out.p) > 260.f) continue;
        Extra e;
        e.p = a.p;
        e.yaw = a.yaw;
        e.id = 70000 + slot;
        // Issue #34: a passenger reports the driver's travel kind, so keying
        // off travel alone drew their car again on the driver's screen
        // (two cars). Passengers never spawn a vehicle extra; the driver's
        // own car (or ghost) is the one vehicle, and they fall through to
        // the seated-ghost path below.
        if (!passenger && a.travel == DRIVER && !(a.flags & net::AV_RAGDOLL)) {
            e.kind = a.vehicleType;
            e.paint = a.paint % max(1, paintChoices(a.vehicleType));
            e.wheel = a.wheel;
            e.action = (a.flags & net::AV_BRAKING) ? -1.f : 0.f;
            e.lightsOn = true;  // a peer at the wheel drives with lights on
            out.scene.push_back(e);
            continue;
        }
        // Riders, skaters, walkers and bails: rebuild the pose they sent and
        // draw it exactly like the local player, in their slot's colours.
        auto ghost = std::make_shared<Pose>();
        Pose& g = *ghost;
        g.p = a.p;
        g.yaw = a.yaw;
        g.speed = a.speed;
        g.pitch = a.pitch;
        g.lean = a.lean;
        g.spin = a.spin;
        g.flip = a.flip;
        g.bar = a.bar;
        g.steer = a.steer;
        g.tuck = a.tuck;
        g.air = a.air;
        g.grind = a.grind;
        g.pedal = a.pedal;
        g.wheel = a.wheel;
        // A car passenger must not draw a second car: draw them seated
        // (on-foot pose at the seat offset) inside the driver's vehicle.
        // A pillion keeps the MOTO pose so they read as on the bike (the
        // street-view ghost draw skips the duplicate motorcycle for them).
        g.travel = Travel(a.travel);
        if (passenger && a.travel == DRIVER) {
            // Seated in the driver's car: on-foot pose inside it. When the
            // driver snapshot is missing (or we are the driver, so our own
            // avatar is not in the peer sample) drv is null and a.p is the
            // advisory position the passenger broadcast — already seated by
            // their local ride-along sim — so no re-seating is needed.
            g.travel = ON_FOOT;
            g.pitch = 0;
            g.speed = 0;      // parked legs: seated, not walking in place
            if (drv) g.p.y -= .38f;  // settle onto the seat cushion
            g.seatDriver = a.seat;
            g.seatKind = 1;
        } else if (passenger && a.travel == MOTO) {
            // Pillion: keep the MOTO pose so they read as on the bike, but
            // the ghost draw (street_view) suppresses the duplicate bike
            // when seatKind says someone else's motorcycle carries them.
            g.seatDriver = a.seat;
            g.seatKind = 2;
        }
        g.vehicleType = a.vehicleType;
        g.paint = a.paint % max(1, paintChoices(a.vehicleType));
        g.braking = a.flags & net::AV_BRAKING;
        g.burnout = a.flags & net::AV_BURNOUT;
        g.arcade.active = (a.flags & net::AV_ARMED) && a.travel == ON_FOOT;
        g.time = out.time;
        if (a.flags & net::AV_RAGDOLL) {
            auto bones = std::make_shared<Bones>();
            for (int i = 0; i < net::kJoints; i++) (*bones)[size_t(i)] = a.bones[size_t(i)];
            g.skeleton = bones;
        }
        e.kind = -6;
        e.ghost = ghost;
        e.helmet = slot;
        e.action = a.bike;
        out.scene.push_back(e);
    }
}

// --- Shared rides + player collision (#28) ------------------------------
// A passenger's local sim is frozen in place: pose.p/yaw are driven from
// the driver's interpolated avatar each tick (the driver is the authority
// for the vehicle, exactly like ghost vehicles). Boarding happens when
// the local player reaches for a vehicle a remote player is driving:
// GRAB/ENTER near that ghost (within 2.6 m) seats them. While moving,
// GRAB/ENTER/FOOT keys (or a bail) drop them at the current position.

bool Game::rideAlong(const Input& in) {
    auto& node = net::lan.node;
    if (!node.online() || mode != RIDE || pose.skeleton) return false;
    float t = net::lan.now();
    bool exitKey = in.tap[GRAB] || in.tap[ENTER] || in.tap[FOOT_KEY] || in.tap[BAIL];
    if (rideDriver) {
        net::Avatar drv;
        bool ok = node.sample(rideDriver, t, drv) && !(drv.flags & net::AV_HIDDEN);
        bool usable = ok && (drv.travel == DRIVER || drv.travel == MOTO) && !(drv.flags & net::AV_RAGDOLL);
        if (!usable || exitKey) {
            leaveRide();
            return true;
        }
        bool moto = drv.travel == MOTO;
        V seat = seatWorld(drv.p, drv.yaw, moto, rideSeat);
        if (!moto) seat.y -= .38f;  // settle onto the seat cushion
        // Blend toward the seat in one step: the snapshot stream is
        // already interpolated, so snapping is smooth and drift-free.
        pose.p = seat;
        pose.yaw = drv.yaw;
        pose.speed = drv.speed;
        pose.vehicleType = drv.vehicleType;
        pose.paint = drv.paint;
        pose.lean = drv.lean;
        pose.pitch = drv.pitch;
        velocity = forward(drv.yaw) * drv.speed;
        contact = PAVEMENT;
        return true;
    }
    if (walking() && contact == PAVEMENT && (in.tap[GRAB] || in.tap[ENTER] || in.tap[MOTO_KEY])) {
        int best = 0;
        float bestD = 2.6f;
        for (int slot = 1; slot <= net::kMaxPlayers; slot++) {
            if (slot == node.slot()) continue;
            net::Avatar a;
            if (!node.sample(slot, t, a) || (a.flags & (net::AV_HIDDEN | net::AV_RAGDOLL))) continue;
            bool isCar = a.travel == DRIVER, isMoto = a.travel == MOTO;
            if (!isCar && !isMoto) continue;
            // One passenger per seat (#28): front car seat / pillion.
            if (peerSeat[size_t(slot)] == slot) continue;
            bool taken = false;
            for (int s = 1; s <= net::kMaxPlayers; s++)
                if (s != node.slot() && peerSeat[size_t(s)] == slot) taken = true;
            if (taken) continue;
            float d = len((a.p - pose.p).flat());
            // Prefer a peer vehicle over any parked local car in reach:
            // the ghost car is what the player is aiming at.
            if (d < bestD) { bestD = d; best = slot; }
        }
        if (best) {
            net::Avatar drv;
            if (node.sample(best, t, drv)) {
                rideDriver = best;
                rideSeat = drv.travel == MOTO ? 2 : 1;
                peerSeat[size_t(node.slot())] = best;
                pose.vehicleType = drv.vehicleType;
                pose.paint = drv.paint;
                say(drv.travel == MOTO ? "ON THE BACK   /   GRAB TO GET OUT" : "RIDING SHOTGUN   /   GRAB TO GET OUT", 2.2f);
                audio.play(TICK);
                return true;
            }
        }
    }
    return false;
}

void Game::leaveRide(bool announce) {
    if (!rideDriver) return;
    // Drop at the current position (safe while moving): step out sideways
    // if that spot is clear, otherwise stand where we are.
    V f = forward(pose.yaw), r = rightOf(f);
    V spot = pose.p;
    for (V off : {r * 1.4f, -r * 1.4f, -f * 2.2f, f * 2.2f}) {
        V trial = pose.p + off;
        if (!hardObstacle(trial, .45f) && ground(trial) <= pose.p.y + .5f) { spot = trial; break; }
    }
    peerSeat[size_t(net::lan.node.slot())] = 0;
    rideDriver = 0;
    rideSeat = 0;
    pose.p = spot.flat();
    pose.p.y = ground(spot);
    changeTravel(ON_FOOT);
    velocity = f * min(3.f, abs(pose.speed) * .25f);
    mercy = .35f;
    if (announce) say("OUT   /   ON FOOT", 1.4f);
}

// Player-player pushout (#28): the local player is the only body we can
// move, so resolve overlap by moving the local player (and, when driving,
// nudging ghosts via the same circle test on their avatar position for
// the *next* sample — cosmetic only). Cheap, stable, no-op offline.
void Game::resolvePlayerPushout() {
    const auto& node = net::lan.node;
    if (!node.online() || mode != RIDE || pose.skeleton || rideDriver) return;
    float t = net::lan.now();
    Body2 me{pose.p, .45f, pose.yaw, pose.speed};
    if (driving()) me.radius = 1.15f;
    else if (motorcycling()) me.radius = .55f;
    bool pushed = false;
    for (int slot = 1; slot <= net::kMaxPlayers; slot++) {
        if (slot == node.slot()) continue;
        net::Avatar a;
        if (!node.sample(slot, t, a) || (a.flags & net::AV_HIDDEN)) continue;
        // Skip our own passenger's driver and anyone we are carrying.
        if ((a.flags & net::AV_PASSENGER) && a.seat == node.slot()) continue;
        Body2 other{a.p, playerRadiusFor(a), a.yaw, a.speed};
        if (a.travel == DRIVER && !(a.flags & net::AV_RAGDOLL)) {
            // Vehicle-aware: push the local player out of the ghost car's
            // oriented box when on foot/bike; when themselves driving,
            // fall back to the circle test (car-vs-car is handled by the
            // ghost vehicle only visually — see limitations).
            if (!driving()) {
                float hl = 2.24f, hw = .94f;
                if (a.vehicleType == VAN || a.vehicleType == TRUCK) { hl = 2.9f; hw = 1.16f; }
                V corr = vehiclePushout(me.p, a.p, a.yaw, hl, hw, me.radius);
                if (len(corr) > 0) {
                    V trial = me.p + corr;
                    if (!blocked(trial)) { me.p = trial; pushed = true; }
                }
                continue;
            }
        }
        V before = me.p;
        if (pushApart(me, other)) {
            V trial = me.p;
            trial.y = pose.p.y;
            if (!blocked(trial)) pushed = true;
            else me.p = before;
        }
    }
    if (pushed) {
        pose.p = me.p;
        // Kill inward velocity into the ghost so we don't vibrate.
        V f = forward(pose.yaw);
        float closing = dot(velocity, f);
        if (driving() && closing > 0) velocity -= f * closing * .5f;
    }
}

void Game::lanStart(int choice) {
    string err;
    auto& lan = net::lan;
    auto hosts = lan.hosts();
    bool ok = true;
    if (choice == 0) {
        if (lan.node.active()) say("BACK TO SINGLE PLAYER", 2.f);
        lan.leave();
        lanFeed.clear();
    } else if (choice == 1) {
        ok = lan.host(mpName, err);
        if (ok) say(lan.node.status(), 3.f);
    } else if (choice == 2) {
        if (hosts.empty()) {
            say("NO HOSTS FOUND   /   TRY JOIN BY IP", 2.f);
            return;
        }
        const auto& h = hosts[size_t(min(mpHostSpot, int(hosts.size()) - 1))];
        ok = lan.join(net::toString(h.at, h.at.port != net::kPort), mpName, err);
    } else {
        ok = lan.join(mpIp, mpName, err);
    }
    if (!ok) {
        say((choice == 1 ? "HOST FAILED   /   " : "JOIN FAILED   /   ") + err, 2.6f);
        return;
    }
    lanTravel = -1;
    lanDown = false;
    // Joiners stay in the menu until seated, then spawn beside the host.
    if (choice != 2 && choice != 3) mode = beforeMultiplayer;
}

bool Game::multiplayer(const Input& in) {
    if (mode != MULTIPLAYER) {
        if (mode != GARAGE || !in.tap[MULTIPLAYER_KEY]) return false;
        beforeMultiplayer = GARAGE;
        mpChoice = net::lan.node.active() ? 0 : 1;
        mpHostSpot = 0;
        mpTyping = 0;
        mode = MULTIPLAYER;
        audio.play(TICK);
        return true;
    }
    if (mpTyping) {
        string& text = mpTyping == 1 ? mpName : mpIp;
        size_t maxLen = mpTyping == 1 ? net::kNameMax : 21;
        if (in.tap[BACKSPACE_KEY] && !text.empty()) text.pop_back();
        for (char ch : in.typed) {
            bool ok = mpTyping == 1 ? (isalnum(uint8_t(ch)) || ch == ' ' || ch == '-' || ch == '_')
                                    : (isdigit(uint8_t(ch)) || ch == '.' || ch == ':');
            if (ok && text.size() < maxLen) text.push_back(char(toupper(uint8_t(ch))));
        }
        if (in.tap[ENTER]) {
            int field = mpTyping;
            mpTyping = 0;
            if (mpName.empty()) mpName = defaultPlayerName();
            if (field == 2) lanStart(3);
            audio.play(TICK);
        } else if (in.tap[ESCAPE]) {
            mpTyping = 0;
            if (mpName.empty()) mpName = defaultPlayerName();
        }
        return true;
    }
    const auto& hosts = net::lan.hosts();
    if (mpHostSpot >= int(hosts.size())) mpHostSpot = 0;
    if (in.tap[ESCAPE] || in.tap[MULTIPLAYER_KEY]) {
        mode = beforeMultiplayer;
        audio.play(TICK);
        return true;
    }
    const int rows = 5;  // single, host, join found, join by IP, name
    int delta = (in.tap[DOWN] || in.tap[S]) - (in.tap[UP] || in.tap[W]);
    if (delta) {
        mpChoice = (mpChoice + delta + rows) % rows;
        audio.play(TICK);
        return true;
    }
    if (mpChoice == 2 && !hosts.empty() && (in.tap[LEFT] || in.tap[A] || in.tap[RIGHT] || in.tap[D])) {
        int dir = (in.tap[RIGHT] || in.tap[D]) - (in.tap[LEFT] || in.tap[A]);
        mpHostSpot = (mpHostSpot + dir + int(hosts.size())) % int(hosts.size());
        audio.play(TICK);
        return true;
    }
    if (in.tap[ENTER] || in.tap[SPACE]) {
        audio.play(TICK);
        if (mpChoice == 3) mpTyping = 2;
        else if (mpChoice == 4) mpTyping = 1;
        else lanStart(mpChoice);
        return true;
    }
    return true;
}

bool Game::subway(const Input& in) {
    const auto& list = stations();
    if (mode != SUBWAY) {
        // On foot at a station entrance: GRAB rides the subway.
        if (list.empty() || !walking() || pose.skeleton || !in.tap[GRAB]) return false;
        float d;
        int here = nearestStation(pose.p, d);
        if (here < 0 || d > 4.f) return false;
        subwaySpot = here;
        subwayStation = here;
        subwayDepth = 0;
        subwayTime = 0;
        subwayTrainOff = subwayTrainOffset(0);
        buildSubwayStation(list[here].pos, list[here].yaw, list[here].line);
        pose.p = subwayStand(pose.yaw);
        mode = SUBWAY;
        audio.play(TICK);
        say("DOWN TO THE PLATFORM", 1.8f);
        return true;
    }
    subwayDepth = min(1.f, subwayDepth + step * 1.75f);
    subwayTime += step;
    // Keep the train arriving on its cycle (issue #29): rebuild the hall
    // mesh only when the offset band changes meaningfully (cheap: the
    // hall is a few hundred boxes, and this runs at most a few times a
    // second while the player is underground).
    {
        float off = subwayTrainOffset(subwayTime);
        if (abs(off - subwayTrainOff) > 1.5f) {
            subwayTrainOff = off;
            if (subwayStation >= 0 && subwayStation < (int)list.size())
                buildSubwayStation(list[subwayStation].pos, list[subwayStation].yaw, list[subwayStation].line);
        }
    }
    if (in.tap[GRAB] || in.tap[SPOTS] || in.tap[ESCAPE] || in.tap[PAUSE]) {
        mode = RIDE;
        subwayDepth = 0;
        // Back out at the street entrance we came in, not underground.
        if (subwayStation >= 0 && subwayStation < (int)list.size()) {
            pose.p = list[subwayStation].pos;
            pose.p.y = floorLevel(pose.p);
            pose.yaw = cameraYaw = list[subwayStation].yaw;
            velocity = {};
            if (!replicatedWorld()) street.streamCity(pose.p);  // host streams the city on clients (v4)
            street.snapshot(pose);
            tape.lead.clear();
            tape.sample(pose);
        }
        audio.play(TICK);
        say("BACK ON THE STREET", 1.4f);
        return true;
    }
    // Walk the hall on foot (issue #29): A/D turn, W/S move. Held keys are
    // used so the player strolls the platform while the picker stays handy.
    float turn = (in.held[A] || in.held[LEFT] ? -1 : 0) + (in.held[D] || in.held[RIGHT] ? 1 : 0);
    if (turn) pose.yaw += turn * step * 2.2f;
    float drive = (in.up() ? 1 : 0) - (in.down() ? 1 : 0);
    if (drive || turn) {
        V f = forward(pose.yaw);
        V want = pose.p + f * drive * step * 3.4f;
        // Clamp to the hall: along the platform, across the platform, never
        // into the track trench or through the walls.
        float along = dot(want - subwayFloor, forward(subwayYaw));
        float across = dot(want - subwayFloor, rightOf(forward(subwayYaw)));
        along = limit(along, -15.f, 15.f);
        across = limit(across, -2.4f, 3.f);
        pose.p = subwayFloor + forward(subwayYaw) * along + rightOf(forward(subwayYaw)) * across;
        pose.p.y = subwayFloor.y;
    }
    if ((in.tap[ENTER] || in.tap[SPACE]) && !list.empty()) {
        // Cycle with W/S taps happens below; ENTER boards to the selection.
        if (subwaySpot == subwayStation) {
            // Boarding the train you arrived on: ride to the next station.
            subwaySpot = (subwaySpot + 1) % (int)list.size();
        }
        rideSubway(subwaySpot);
        return true;
    }
    // W/S tap cycles the destination (nearest-first ordering lives in the
    // picker; here we step through the station list).
    int delta = (in.tap[DOWN] || in.tap[S]) - (in.tap[UP] || in.tap[W]);
    if (delta && !list.empty()) {
        vector<int> order;
        order.reserve(list.size());
        for (int i = 0; i < (int)list.size(); i++)
            if (i != subwayStation) order.push_back(i);
        sort(order.begin(), order.end(), [&](int a, int b) {
            float da = len((list[a].pos - list[subwayStation].pos).flat());
            float db = len((list[b].pos - list[subwayStation].pos).flat());
            return da < db;
        });
        order.insert(order.begin(), subwaySpot);
        int sel = 0;
        for (int i = 0; i < (int)order.size(); i++)
            if (order[i] == subwaySpot) { sel = i; break; }
        sel = (sel + delta + (int)order.size()) % (int)order.size();
        subwaySpot = order[sel];
        audio.play(TICK);
    }
    return true;
}

bool Game::directory(const Input& in) {
    if (in.tap[SPOTS] && mode != PLAYBACK && mode != DIRECTORY) {
        beforeDirectory = mode;
        spot = mode == GARAGE ? 0 : closestStop(pose.p);
        mode = DIRECTORY;
        audio.play(TICK);
        return true;
    }
    if (mode != DIRECTORY) return false;
    if (in.tap[SPOTS] || in.tap[ESCAPE] || in.tap[PAUSE]) {
        mode = beforeDirectory;
        audio.play(TICK);
        return true;
    }
    int delta = (in.tap[DOWN] || in.tap[S]) - (in.tap[UP] || in.tap[W]);
    if (in.tap[A] || in.tap[D] || in.tap[LEFT] || in.tap[RIGHT]) delta += stopCount / 2;
    if (delta) {
        spot = (spot + delta + stopCount) % stopCount;
        audio.play(TICK);
    }
    if (in.tap[ENTER] || in.tap[SPACE]) {
        relocate(spot, beforeDirectory == GARAGE);
        audio.play(START);
    }
    return true;
}

void Game::reset(bool fresh) {
    bool west = !fresh && !midtown(pose.p) && pose.p.x < (westBank + eastBank) * .5f;
    moto = {};
    if (motorized() && street.controlled >= 0) street.cars[street.controlled].speed = 0;
    street.controlled = -1;
    wreck = Tape{};
    orbit = crashView = waitingForCrash = false;
    if (fresh || street.cars.empty()) {
        street.start();
        clearPursuit();
    }
    mercy = .54f;
    rearView = false;
    if (fresh) {
        score = best = 0;
        tape = Tape{};
        runTime = 0;
    }
    contact = PAVEMENT;
    mode = RIDE;
    pose = {};
    riderFall = {};
    dropped = {};
    wipeout = false;
    fight = Fighter{};
    pose.p = west ? V(-342, .105f, 7) : V(0, 0, 26);
    area = district();
    districtTime = 3;
    street.snapshot(pose);
    pose.time = now;
    velocity = {};
    ySpeed = airTime = railAlong = railCool = hopBuffer = 0;
    railIndex = -1;
    chain = lastChain = 0;
    chainTime = feedback = noticeTime = impact = 0;
    steering = 0;
    lipTime = landDip = slope = cameraYaw = cameraY = 0;
    idleOrbit = 1;
    queuedReplay = false;
    line = {};
    spin = flip = bar = {};
    tape.lead.clear();
    tape.current.clear();
    tape.recording = false;
    tape.tail = 0;
    tape.sample(pose);
    if (!fresh) say(west ? "JERSEY DOCK PARK" : "BACK AT THE SQUARE");
}

void Game::choose(int offset) {
    bike = (bike + offset + 3) % 3;
    change = .36f;
    audio.play(TICK);
}

void Game::planBikeReplay() {
    float best = 1e8f;
    for (float height : {0.f, 1.25f, 2.4f})
        for (float side : {1.f, -1.f}) {
            float cost = height * 3;
            for (int i = 0; i <= 18; i++) {
                float t = i / 18.f;
                const Pose& p = tape.last[size_t((tape.last.size() - 1) * t)];
                V target = bikeFocus(p), eye = bikeShot(p, t, side, height);
                V delta = eye - target;
                cost += (1 - clearPath(target, eye)) * 16;
                for (auto& e : p.scene) {
                    V d = e.p - target;
                    if (dot(d, d) > 54) continue;
                    float at = limit(dot(d.flat(), delta.flat()) / dot(delta.flat(), delta.flat()));
                    V gap = delta * at - d;
                    if (e.kind < 0) {
                        if (gap.y < 2.f && len(gap.flat()) < .68f) cost += 2;
                    } else {
                        V f = forward(e.yaw);
                        float length = motorbike(e.kind) ? 1.38f : 2.69f;
                        float width = motorbike(e.kind) ? .789f : 1.347f;
                        if (gap.y < 2.1f && abs(dot(gap, f)) < length && abs(dot(gap, rightOf(f))) < width)
                            cost += 4;
                    }
                }
            }
            if (cost < best) {
                replaySide = side;
                replayHeight = height;
                best = cost;
            }
            if (best == 0) return;
        }
}

void Game::playTape() {
    crashView = (driving() || wipeout) && !wreck.last.empty();
    if (crashView && now - wreck.inPoint < (wipeout ? 1.58f : .58f) && mode == RIDE) {
        waitingForCrash = true;
        say("IMPACT REPLAY", .7f);
        return;
    }
    if (playback().last.empty()) {
        say("LAND A TRICK FIRST");
        return;
    }
    waitingForCrash = false;
    (crashView ? wreck : tape).read = 0;
    if (!crashView && tape.last.back().travel == MOTO) planBikeReplay();
    mode = PLAYBACK;
    queuedReplay = false;
    audio.play(REWIND);
}

void Game::finish() {
    int points = line.value();
    if (points > 0) {
        chain = chainTime > 0 ? min(8, chain + 1) : 1;
        chainTime = 2.65f;
        lastChain = chain;
        awarded = points * chain;
        score += awarded;
        best = max(best, awarded);
        feedbackName = line.name();
        feedback = 2.26f;
        audio.play(LAND);
        if (net::lan.node.online()) {
            net::Event e;
            e.kind = net::EV_TRICK;
            e.value = awarded;
            e.text = line.name();
            e.at = pose.p;
            net::lan.node.send(e);
        }
    }
    tape.save(pose, line.name(), points * chain);
    line = {};
    if (queuedReplay) {
        queuedReplay = false;
        if (points > 0) playTape();
    }
}

void Game::launch(float v, bool hop) {
    if (contact == GRIND) {
        railCool = .26f;
        railIndex = -1;
    }
    tape.begin(pose.time);
    lipTime = 0;
    contact = AIR;
    ySpeed = v;
    airTime = 0;
    hopBuffer = 0;
    pose.grind = 0;
    spin = flip = bar = {};
    pose.spin = pose.flip = pose.bar = 0;
    if (hop) line.hops++;
    if (v > 1.5f) audio.play(JUMP);
}

void Game::finishRotations() {
    auto end = [&](Rotation& r) {
        if (r.direction && r.elapsed >= .60f * r.duration) return r.direction;
        return 0;
    };
    if (end(spin)) line.spins++;
    if (end(flip) > 0) line.backs++;
    if (end(flip) < 0) line.fronts++;
    if (end(bar)) line.bars++;
    spin = flip = bar = {};
    pose.spin = pose.flip = pose.bar = 0;
}

void Game::tricks(const Input& in) {
    float height = max(0.f, pose.p.y - ground(pose.p));
    float left = (ySpeed + sqrtf(ySpeed * ySpeed + 2 * gravity * height)) / gravity;
    auto action = [&](Rotation& rot, int dir, float period) {
        if (dir && !rot.direction && left > .205f) {
            rot.begin(dir, min(period, left * .89f));
            audio.play(SPIN);
        }
        return rot.advance(step);
    };
    auto key = [&](int k) { return int(in.held[k] || in.tap[k]); };
    if (action(spin, key(E) - key(Q), .488f)) line.spins++;
    int f = action(flip, key(B) - key(F), .61f);
    if (f > 0) line.backs++;
    if (f < 0) line.fronts++;
    if (action(bar, key(BAR), .385f)) line.bars++;
    pose.spin = spin.amount;
    pose.flip = flip.amount;
    pose.bar = bar.amount;
}

bool Game::lockRail(float oldH) {
    if (railCool > 0 || ySpeed > 0 || len(velocity) < 1.82f) return false;
    for (int id = 0; id < (int)rails.size(); id++) {
        auto& r = rails[id];
        float u = dot(pose.p - r.a, r.f), lateral = dot(pose.p - r.a, rightOf(r.f));
        float speed = dot(velocity, r.f), direction = sign(speed);
        if (abs(lateral) > .68f || abs(speed) < .71f * len(velocity) || u < -.72f || u > r.length + .72f)
            continue;
        if ((direction > 0 ? r.length - u : u) < .23f) continue;
        V center = mix(r.a, r.b, limit(u / r.length));
        float peg = center.y + (onBoard() ? .02f : -.192f);
        if (oldH < peg - .17f || pose.p.y > peg + .118f) continue;
        railIndex = id;
        railAlong = limit(u, 0, r.length);
        railDir = direction;
        contact = GRIND;
        finishRotations();
        line.locks++;
        pose.p = onBoard() ? center + Y * .02f : center - rightOf(r.f) * (sideOfPeg() * direction) - Y * .192f;
        pose.yaw += angleDiff(heading(r.f * direction), pose.yaw);
        velocity = r.f * speed;
        ySpeed = 0;
        pose.grind = 1;
        audio.play(LOCK);
        return true;
    }
    return false;
}

bool Game::blocked(V p) const {
    if (midtown(p)) return !ny.edge(p, .39f) || ny.obstacle(p, .35f, p.y + .23f) || ground(p) > p.y + .236f;
    if (!withinWorld(p, .39f)) return true;
    for (auto& b : blocks) {
        float pad = b.top > 4 ? .48f : .09f;
        if (abs(p.x - b.p.x) < b.w + pad && abs(p.z - b.p.z) < b.d + pad && p.y + .23f < b.top) return true;
    }
    return ground(p) > p.y + .236f;
}

void Game::move() {
    // Resolve each horizontal axis independently so glancing the edge of
    // a car or a ledge preserves tangential momentum.
    V v = velocity, q = pose.p;
    q.x += v.x * step;
    if (blocked(q)) {
        velocity.x = 0;
        q.x = pose.p.x;
    }
    q.z += v.z * step;
    if (blocked(q)) {
        velocity.z = 0;
        q.z = pose.p.z;
    }
    pose.p = q;
    float lost = len(v - velocity);
    if (!walking() && !driving() && lost > 6.54f && lipTime <= 0 && mercy <= 0) {
        bail(v, unit(velocity - v), lost);
        return;
    }
    if (len(v - velocity) > 3.92f && impact <= 0) {
        if (!walking()) street.crash(pose.p, lost);
        impact = .4f;
        audio.play(BUMP);
        if (len(velocity) < 1.3f) {
            velocity = -v * .165f;
            if (contact == AIR && pose.p.y - floorLevel(pose.p) > 1.7f) {
                pose.yaw += PI;
                velocity = -v * .71f;
            }
        }
    }
}

void Game::updateContact(const Input& in) {
    V f = forward(pose.yaw);
    float dt = step;
    if (contact == GRIND) {
        auto& r = rails[railIndex];
        float grade = (r.b.y - r.a.y) / r.length * railDir;
        float speed =
            limit(len(velocity) + ((in.up() ? 1.86f : -.69f) - (in.down() ? 10.f : 0) - gravity * grade) * dt,
                  0, 15);
        railAlong += speed * dt * railDir;
        float t = limit(railAlong / r.length);
        V pt = mix(r.a, r.b, t);
        pose.p = onBoard() ? pt + Y * .02f : pt - rightOf(f) * sideOfPeg() - Y * .192f;
        line.distance += speed * dt;
        velocity = f * speed;
        slope = atanf(grade);
        if (hopBuffer > 0 || railAlong < 0 || railAlong > r.length || speed < 1.1f) {
            bool jump = hopBuffer > 0;
            launch(jump ? 6.52f : .42f, jump);
            velocity += rightOf(f) * in.steer() * (jump ? 2.45f : 1.03f);
        }
        return;
    }
    float oldH = pose.p.y;
    if (contact == PAVEMENT) {
        float forwardSpeed = dot(velocity, f);
        float grade = limit((ground(pose.p + f * .18f) - ground(pose.p - f * .18f)) / .36f, -.94f, .94f);
        float accel = 0;
        if (in.up()) accel = forwardSpeed < 0 ? 14.7f : in.held[BOOST] ? 12.35f : 9.48f;
        if (in.down()) accel = forwardSpeed > .35f ? -17.5f : -5.4f;
        float maxSpeed = onBoard() ? (in.held[BOOST] ? 12.75f : 11.16f) : (in.held[BOOST] ? 14.7f : 11.45f);
        if (onBoard() && accel > 0) accel *= .76f;
        if (forwardSpeed >= maxSpeed && accel > 0) accel = 0;
        forwardSpeed += (accel - forwardSpeed * (in.up() ? .151f : .253f) - grade * 4.26f) * dt;
        if (!in.down() && !in.up()) {
            float drag = (1.04f + .034f * abs(forwardSpeed)) * dt;
            forwardSpeed = sign(forwardSpeed) * max(0.f, abs(forwardSpeed) - drag);
        }
        if (forwardSpeed > maxSpeed) forwardSpeed = max(maxSpeed, forwardSpeed - 6 * dt);
        forwardSpeed = max(-3.78f, forwardSpeed);
        V side = rightOf(f);
        float lateral = dot(velocity, side) * expf(-(wet(pose.p) ? 6.7f : 16.4f) * dt);
        velocity = f * forwardSpeed + side * lateral;
        if (hopBuffer > 0) launch(6.54f + limit(grade * forwardSpeed * .61f, 0, 3.2f), true);
    } else {
        float speed = len(velocity);
        if (lipTime > 0) {
            // A transition redirects momentum over its coping. Follow the
            // half-turn through the apex, then return control to the rider.
            lipTime = max(0.f, lipTime - dt);
            float t = smooth(1 - lipTime / .61f);
            pose.yaw = lipYaw + PI * t;
            f = forward(pose.yaw);
            velocity = forward(lipYaw) * mix(1.41f, -lipSpeed, t);
        } else if (speed > .1f)
            velocity = mix(velocity, f * speed * sign(dot(f, velocity)), follow(2.06f, dt));
        if (in.up()) velocity += f * dt * .98f;
    }
    move();
    if (pose.skeleton) return;
    float floorY = ground(pose.p);
    if (contact == PAVEMENT) {
        float rise = floorY - oldH, dist = len(velocity) * dt;
        for (auto& q : ramps)
            if (q.curved) {
                float s = dot(pose.p - q.o, q.f);
                if (s > 4.21f && s < 4.55f && abs(dot(pose.p - q.o, q.r)) < q.width * .5f &&
                    dot(velocity, q.f) > 3.18f) {
                    float speed = len(velocity);
                    pose.p.y = q.profile.back().y;
                    launch(limit(4.2f + .275f * speed, 5.4f, 8.55f), false);
                    line.turns++;
                    lipTime = .61f;
                    lipYaw = heading(q.f);
                    lipSpeed = limit(speed * .76f, 4.2f, 10.2f);
                    velocity = q.f * 1.41f;
                    return;
                }
            }
        if (rise < -.225f) {
            float boost =
                limit(tanf(abs(slope)) * len(velocity) * .94f + (onBoard() ? 1.56f : .97f), .55f, 8.37f);
            launch(slope * dot(velocity, f) > .06f ? boost : .39f, false);
            if (boost > 2.6f && ySpeed > 1.1f) line.hops++;
        } else {
            pose.p.y = floorY;
            float next = atan2f(rise * sign(dot(velocity, f)), max(.001f, dist));
            if (abs(rise) > .085f) next = 0;
            if (dist < .003f) next = slope;
            slope = mix(slope, limit(next, -.81f, .81f), follow(24, dt));
        }
    }
    if (contact == AIR) {
        airTime += dt;
        ySpeed -= gravity * dt;
        pose.p.y += ySpeed * dt;
        tricks(in);
        if (lockRail(oldH)) return;
        if (pose.p.y <= floorY) {
            pose.p.y = floorY;
            if (-ySpeed > 11.9f && line.turns == 0 && mercy <= 0) {
                bail(velocity, Y, -ySpeed);
                return;
            }
            finishRotations();
            contact = PAVEMENT;
            landDip = limit(-ySpeed * .116f, .14f, .98f);
            if (airTime > .24f) audio.play(BUMP);
            ySpeed = slope = 0;
            pose.grind = 0;
            finish();
        }
    }
}

void Game::update(const Input& in) {
    pumpNetwork();
    // Shared rides (#28): a passenger's sim is frozen to the driver's
    // avatar. Checked before gear-switching so GRAB exits instead of
    // entering the driver's (non-local) car.
    if (rideDriver && mode == RIDE) {
        rideAlong(in);
        // Keep the tape/audio bookkeeping the render path expects. Also
        // ends the tick when we just got out, so the same GRAB tap can't
        // immediately re-enter a car via switchGear below.
        if (!replicatedWorld()) street.streamCity(pose.p);  // v4: host streams the city
        street.snapshot(pose);
        light(pose);
        appendRemotePlayers(pose);
        tape.sample(pose);
        return;
    }
    if (multiplayer(in)) return;
    if (subway(in)) return;
    if (directory(in)) return;
    if (mode == MULTIPLAYER) return;
    if (mode != PAUSED && mode != PLAYBACK) {
        dayNight.advance(step);
        street.nightDensity = mix(1.f, .45f, dayNight.night);
    }

    if (mode == RIDE && in.tap[SKYLINE_KEY]) {
        mode = SKYLINE;
        skyAngle = pose.yaw + .51f;
        skyHeight = 387;
        audio.play(TICK);
        return;
    }
    if (mode == SKYLINE) {
        if (in.tap[SKYLINE_KEY] || in.tap[ESCAPE] || in.tap[ENTER]) {
            mode = RIDE;
            audio.play(TICK);
            return;
        }
        skyAngle += step * (in.steer() ? in.steer() * .711f : .034f);
        skyHeight = limit(skyHeight + step * (int(in.up()) - int(in.down())) * 110.f, 88.f, 514.f);
        return;
    }
    if (in.tap[TIME_KEY]) {
        dayNight.clockHours = fmodf(dayNight.clockHours + 1.f, 24.f);
        say(fmt("TIME   /   %s", dayNight.label().c_str()), 1.4f);
    }
    if (in.tap[BLOOD_KEY]) {
        blood = !blood;
        if (!blood) pose.marks.reset();
        say(blood ? "BLOOD FX ON" : "BLOOD FX OFF");
    }
    if (in.tap[MUTE]) {
        audio.muted = !audio.muted;
        say(audio.muted ? "SOUND OFF" : "SOUND ON");
    }
    if (in.tap[MUSIC]) {
        audio.music = !audio.music;
        say(audio.music ? "BEAT ON" : "BEAT OFF");
    }
    if (in.tap[HELP]) {
        if (!hideKeys && (runTime < 10 || hintTime > 0)) {
            hideKeys = true;
            hintTime = 0;
        } else {
            hideKeys = false;
            hintTime = 36000;
        }
    }
    if (mode == GARAGE) {
        showcase += step;
        change = max(0.f, change - step);
        noticeTime -= step;
        if (in.tap[A] || in.tap[LEFT]) choose(-1);
        if (in.tap[D] || in.tap[RIGHT]) choose(1);
        if (in.tap[ENTER] || in.tap[SPACE]) {
            relocate(spot, true);
            audio.play(START);
        }
        return;
    }
    if (mode == PLAYBACK) {
        auto& tape = crashView ? wreck : this->tape;
        float t = tape.last.front().time + tape.read;
        float fast = 1 - limit(min(t - tape.inPoint, tape.outPoint - t) * 5 + .39f);
        float scale = mix(.39f, .76f, fast);
        if (tape.duration() > 3.55f) scale += .24f;
        tape.read += step * scale;
        if (in.tap[REPLAY] || in.tap[ESCAPE] || in.tap[ENTER] || tape.read >= tape.duration() + .162f) {
            mode = RIDE;
            audio.play(TICK);
        }
        return;
    }
    if (mode == PAUSED) {
        if (in.tap[ENTER] || in.tap[PAUSE] || in.tap[ESCAPE]) {
            mode = RIDE;
            audio.play(TICK);
        } else if (in.tap[B]) {
            mode = GARAGE;
            audio.play(TICK);
        } else if (in.tap[RESET])
            respawn();
        else if (in.tap[REPLAY])
            playTape();
        return;
    }
    if (in.tap[ESCAPE] || in.tap[PAUSE]) {
        mode = PAUSED;
        return;
    }
    if (in.tap[RESET]) {
        respawn();
        return;
    }
    if (in.tap[ORBIT] && motorized()) {
        orbit = !orbit;
        orbitAngle = 1.06f;
        say(orbit ? "BODY CAM" : "BACK TO DRIVE");
    }
    if (orbit) orbitAngle += step * .727f;
    if (in.tap[CAM]) {
        orbit = false;
        camera = (camera + 1) % 3;
        say(camera == 0 ? "CHASE CAM" : camera == 1 ? "WIDE CAM" : driving() ? "HOOD CAM" : "SIDE CAM");
    }
    if (in.tap[REPLAY]) {
        if (contact == PAVEMENT && !moto.stunt) {
            playTape();
            if (mode == PLAYBACK) return;
        } else {
            queuedReplay = !queuedReplay;
            say(queuedReplay ? "REPLAY ON LANDING" : "REPLAY CANCELLED");
        }
    }
    float dt = step;
    gaze = mix(gaze, in.held[LOOK_UP] ? 1.f : 0.f, follow(7, step));
    runTime += dt;
    collisionTime = max(0.f, collisionTime - dt);
    incidentTime = max(0.f, incidentTime - dt);
    if (!incidentTime) incidents = 0;
    hintTime -= dt;
    now += dt;
    pose.time = now;
    feedback -= dt;
    noticeTime -= dt;
    if (contact == PAVEMENT && !moto.stunt) {
        chainTime = max(0.f, chainTime - dt);
        if (!chainTime) chain = 0;
    }
    railCool -= dt;
    hopBuffer -= dt;
    impact -= dt;
    if (!fight.down && !pose.skeleton) {
        if (in.tap[ARCADE_KEY])
            toggleArcade();
        else if (rideAlong(in)) {
            // Boarded a peer's vehicle this tick (#28): stay seated.
            if (!replicatedWorld()) street.streamCity(pose.p);
            street.snapshot(pose);
            light(pose);
            appendRemotePlayers(pose);
            tape.sample(pose);
            return;
        } else
            switchGear(in);
    }
    if (in.tap[BAIL] && (pose.travel == BMX || onBoard() || motorcycling()))
        bail(velocity, V{}, max(6.25f, len(velocity)), true);
    if (!replicatedWorld()) street.streamCity(pose.p);  // v4: host owns the street
    street.traffic(pose);
    street.playerAt = pose.p;
    street.playerVel = velocity;
    street.playerMounted = !walking();
    street.playerCyclist = !walking() && !driving();
    street.playerSpeed = abs(pose.speed);
    if (!replicatedWorld()) street.pedestrians();  // peds are replicated on clients (v4)
    // Thug grab: a thug who reaches a mounted player yanks them off. Runs
    // before brawl(), which would otherwise clear aggro while mounted.
    if (!walking() && !driving() && !pose.skeleton && contact == PAVEMENT) {
        for (auto& w : street.people) {
            if (!w.thug || w.fall || w.thugCool > 0) continue;
            if (len((w.p - pose.p).flat()) < 1.6f && abs(w.p.y - pose.p.y) < 1.4f) {
                V dir = unit((pose.p - w.p).flat());
                w.aggro = 6.f;
                w.thugCool = 14.f;  // #33: breather before this thug menaces again
                bail(dir * 3.4f, -dir, 3.4f);
                say("THUG   /   STOPPED!", 1.6f);
                break;
            }
        }
    }
    brawl(in);
    mercy -= step;
    if (in.tap[SPACE] && !motorized() && !pose.skeleton) hopBuffer = .145f;
    int turn = in.steer();
    float speed = len(velocity);
    steering = mix(steering, float(turn), follow(motorized() ? 9.f : 15.f, dt));
    if (!motorized() && contact != GRIND && lipTime <= 0 && !fight.down &&
        !(fight.blocking && fight.opponent >= 0)) {
        float rate = contact == AIR ? .987f
                     : walking()    ? (pose.arcade.active ? 2.16f : 3.23f)
                                    : mix(2.76f, 1.92f, limit(speed / 13));
        pose.yaw += steering * rate * dt;
    }
    if (pose.skeleton)
        updateFall();
    else if (driving())
        drive(in);
    else if (motorcycling())
        rideMotorcycle(in);
    else if (walking())
        walk(in);
    else {
        line.skate = onBoard();
        updateContact(in);
        float power = dot(velocity, forward(pose.yaw));
        pose.speed = power;
        if (contact == PAVEMENT) {
            pose.wheel += power * dt / (onBoard() ? .031f : tireR);
            if (in.up() || power < -.1f)
                pose.pedal -= power * dt * 1.28f;
            else
                pose.pedal += angleDiff(roundf(pose.pedal / PI) * PI, pose.pedal) * follow(6, dt);
        } else if (contact == AIR)
            pose.wheel += power * dt * .68f / tireR;
        else
            pose.pedal += angleDiff(roundf(pose.pedal / PI) * PI, pose.pedal) * follow(22, dt);
        pose.air = contact == AIR ? max(0.f, pose.p.y - ground(pose.p)) : 0;
        float pitch = contact == AIR ? limit(ySpeed * .045f, -.21f, .285f) : slope;
        pose.pitch = mix(pose.pitch, pitch, follow(contact == AIR ? 8.f : 21.f, dt));
        float tilt = steering * limit(speed * .069f, 0, onBoard() ? .23f : .45f);
        if (contact == GRIND) tilt = -.066f + .045f * sinf(now * 6.6f);
        pose.lean = mix(pose.lean, tilt, follow(9, dt));
        pose.steer = mix(pose.steer, contact == GRIND ? 0 : steering * .293f, follow(14, dt));
        landDip *= expf(-8.64f * dt);
        float tuck = contact == AIR     ? .81f
                     : contact == GRIND ? .44f
                                        : landDip + (in.held[BOOST] ? .25f : .02f);
        pose.tuck = mix(pose.tuck, tuck, follow(19, dt));
    }
    if (!pose.skeleton) collisions();
    resolvePlayerPushout();  // LAN ghost bodies (#28); no-op offline
    updateArcade(in);
    if (motorcycling()) motorcycleTrick();
    if (dropped.active && dropped.age <= 5.2f) {
        dropped.tick(street.cars, bike);
        pose.loose = std::make_shared<const LoosePose>(dropped.pose);
    }
    if (contact == PAVEMENT && wet(pose.p) && abs(pose.speed) > 1.43f) {
        if (pose.wetness <= 0) audio.play(SPLASH);
        pose.wetness = .23f;
    } else
        pose.wetness = max(0.f, pose.wetness - dt);
    if (walking() && contact == PAVEMENT && queuedReplay) {
        queuedReplay = false;
        playTape();
    }
    if (!replicatedWorld()) {
        pursue();
        street.emergency(pose.p, forward(cameraYaw));
    }
    if (!street.ems.news.empty()) {
        if (noticeTime <= 0 && mode == RIDE) say(street.ems.news, 2.2f);
        street.ems.news.clear();
    }
    for (int i = 0; i < (int)street.cars.size(); ++i) {
        auto& c = street.cars[i];
        bool mine = i == street.controlled;
        if (c.medic >= 0 && !c.driven) continue;  // ambulance away at the hospital
        if (motorbike(c.kind)) {
            if (c.spill && c.spill->age <= 5.2f) {
                c.spill->tick(street.cars, bike, &c);
                c.p = c.spill->center;
                c.p.y = ground(c.p);
                if (len(c.spill->pose.frame.x.flat()) > .25f) c.yaw = heading(c.spill->pose.frame.x);
                c.fallen = std::make_shared<const LoosePose>(c.spill->pose);
            }
            auto& rig = c.rig;
            if (mine)
                rig.state = pose.chassis;
            else {
                float yawRate = rig.fresh ? 0 : limit(angleDiff(c.yaw, rig.lastYaw) / step, -2.9f, 2.9f);
                float acceleration = rig.fresh ? 0 : limit((c.speed - rig.lastSpeed) / step, -18, 17);
                float lean = limit(atanf(yawRate * c.speed / 14), -.68f, .68f);
                float steer = atanf(2 * motoAxle * yawRate / max(6.f, c.speed));
                rig.state.steer = mix(rig.state.steer, steer, follow(14, step));
                rig.state.roll = mix(rig.state.roll, lean, follow(8, step));
                rig.state.rise = mix(rig.state.rise, -abs(acceleration) * .00184f, follow(14, step));
            }
            rig.fresh = false;
            rig.lastYaw = c.yaw;
            rig.lastSpeed = c.speed;
            continue;
        }
        c.rig.tick(c.p, c.yaw, c.speed, c.kind, c.rig.state.steer, mine, mine && in.held[SPACE],
                   mine && pose.burnout ? 27.f : 0.f);
        if (mine) pose.chassis = c.rig.state;
    }
    updateDistrict();
    idleOrbit = mix(idleOrbit, contact == PAVEMENT && !turn ? 1 - smooth(abs(pose.speed) * .33f) : 0.f,
                    follow(abs(pose.speed) > .1f ? 3.64f : 1.f, dt));
    rearView = in.held[REAR];
    cameraYaw += angleDiff(pose.yaw, cameraYaw) * follow(motorized() ? 6.32f : 8.4f, dt);
    cameraY = mix(cameraY, pose.p.y, follow(contact == AIR ? 8.2f : 11.f, dt));
    street.snapshot(pose);
    // Stamped before recording so a replay shows the event's own time of day.
    light(pose);
    appendRemotePlayers(pose);
    tape.sample(pose);
    if ((driving() || wipeout) && wreck.tail > 0) {
        wreck.last.push_back(pose);
        wreck.tail -= step;
        if (waitingForCrash && now - wreck.inPoint >= (wipeout ? 1.58f : .58f)) playTape();
    }
}

void Game::light(Pose& p) const {
    dayNight.evaluate();
    p.clockHour = dayNight.clockHours;
    p.sunDir = dayNight.sunDir;
    p.sunTint = dayNight.sunColor;
    p.sunAmt = dayNight.sunAmt;
    p.skyZenith = dayNight.skyZenith;
    p.skyHorizon = dayNight.skyHorizon;
    p.fogTint = dayNight.fogColor;
    p.fogDensity = dayNight.fogDensity;
    p.ambient = dayNight.ambient;
    p.nightAmt = dayNight.night;
}

Pose Game::displayPose() const {
    if (mode == PLAYBACK) return playback().get();
    if (mode == SUBWAY) {
        Pose p = pose;
        // pose.p already sits in the hall (set on entry, moved by subway()).
        p.travel = ON_FOOT;
        p.skeleton.reset();
        p.underground = true;
        p.time = now;
        p.nightAmt = .15f;
        p.sunAmt = .1f;
        p.ambient = 1.f;
        return p;
    }
    if (mode != GARAGE) {
        Pose lit = pose;
        light(lit);
        return lit;
    }
    Pose p;
    p.p = {-6.36f, .017f, -7.8f};
    p.time = showcase;
    p.yaw = -2.146f + .155f * sinf(.55f * showcase) + .59f * smooth(change / .36f);
    p.steer = .175f + .075f * cosf(.53f * showcase);
    p.pedal = -.38f;
    return p;
}

float Game::clearPath(V target, V eye) {
    V path = eye - target;
    float safe = 1;
    for (auto& b : blocks)
        if (b.top > target.y - .9f) {
            float a = 0, bound = 1;
            auto clip = [&](float q, float delta, float margin) {
                if (abs(delta) < .00001f) {
                    if (abs(q) > margin) a = 2;
                    return;
                }
                float u = (-margin - q) / delta, v = (margin - q) / delta;
                a = max(a, min(u, v));
                bound = min(bound, max(u, v));
            };
            clip(target.x - b.p.x, path.x, b.w + .22f);
            clip(target.z - b.p.z, path.z, b.d + .22f);
            if (a <= bound && a > 0 && target.y + path.y * a < b.top + .26f) safe = min(safe, a);
        }
    for (int i = 1; i <= 15; i++) {
        float t = i / 15.f;
        V p = target + path * t;
        if (!withinWorld(p) || ground(p) > p.y - .21f || (midtown(p) && ny.obstacle(p, .22f, p.y - .15f))) {
            safe = min(safe, t - .067f);
            break;
        }
    }
    // The trunks are solid, but the much wider crowns can also hide a
    // low tracking shot as it swings out over a sidewalk.
    if (max(target.y, eye.y) > 1.51f) {
        V flat = path.flat();
        float length2 = max(.001f, dot(flat, flat));
        for (auto& tree : treeCrowns) {
            float t = limit(dot(tree.first - target, flat) / length2);
            V q = target + path * t - tree.first;
            float reach = 3.11f * tree.second;
            if (q.y > 3.59f - 1.49f * tree.second && q.y < 7.4f && dot(q.flat(), q.flat()) < reach * reach)
                safe = min(safe, max(.1f, t - reach / sqrtf(length2)));
        }
    }
    return max(.03f, safe);
}

Camera Game::getCamera(const Pose& p, float aspect) const {
    if (mode == GARAGE) {
        float d = max(1.f, 1.77778f / aspect);
        V eye = p.p + (forward(-1.046f + .025f * sinf(.33f * showcase)) * 2.736f +
                       Y * (.554f + .047f * cosf(.66f * showcase))) *
                          d;
        return {eye, p.p + Y * .504f, 34};
    }
    V focus = p.p + Y * .831f;
    if ((mode == PLAYBACK && crashView && wipeout) || p.skeleton) {
        bool cinema = mode == PLAYBACK;
        float t = cinema ? playback().phase() : .5f;
        V target = p.skeleton ? (*p.skeleton)[BELLY] : p.p + Y * .93f;
        target.y = max(target.y, ground(target) + .49f);
        float sep = 0;
        auto loose = p.loose;
        if (motorbike(p.vehicleType) && p.skeleton) {
            float best = 17;
            for (auto& e : p.scene)
                if (e.kind == p.vehicleType && e.wrecked && len(e.p - p.p) < best) {
                    loose = e.wrecked;
                    best = len(e.p - p.p);
                }
        }
        if (loose) {
            V gear = loose->frame.o;
            sep = limit(len((gear - target).flat()), 0, 7.f);
            target += capped((gear - target).flat() * .36f, 2.3f);
        }
        float yaw = cinema ? playback().last.back().yaw : cameraYaw;
        float angle = cinema ? mix(1.14f, 2.06f, smooth(t)) : 2.21f;
        auto viewFrom = [&](float angle) {
            float distance = (cinema ? 4.31f : 4.81f) + sep * .53f;
            return target + forward(yaw + angle) * distance + Y * ((cinema ? 1.17f : 1.64f) + .17f * sep);
        };
        V eye = viewFrom(angle);
        if (clearPath(target, eye) < .8f) {
            for (float offset : {PI * .34f, -PI * .32f, PI * .72f, -PI * .88f}) {
                auto probe = viewFrom(angle + offset);
                if (clearPath(target, probe) > clearPath(target, eye)) eye = probe;
                if (clearPath(target, eye) > .96f) break;
            }
        }
        float safe = clearPath(target, eye);
        eye = mix(target, eye, safe);
        eye.y += 2.78f * (1 - safe);
        return {eye, target, cinema ? 48.f : 55.f};
    }

    if (p.travel == MOTO) {
        float pace = limit(abs(p.speed) / 44);
        float lifted = smooth(abs(p.pitch) * 1.25f);
        float yaw = mode == PLAYBACK ? p.yaw : cameraYaw;
        V f = forward(yaw), r = rightOf(f);
        V aim = p.p + Y * (.896f + .292f * lifted) - f * (.197f * p.pitch);
        V eye;
        float field = 55 + 11 * pace;
        if (mode == PLAYBACK || orbit) {
            if (mode == PLAYBACK)
                eye = bikeShot(p, tape.phase(), replaySide, replayHeight);
            else
                eye = aim + forward(yaw + orbitAngle) * 4.56f + Y * (.45f + .61f * cosf(2.9f * orbitAngle));
            field = 42.5f;
        } else if (rearView) {
            eye = aim + f * 3.22f + r * 1.82f + Y * 1.036f;
            aim -= f * 3.2f;
            field = 62;
        } else if (camera == 2) {
            eye = aim + r * 4.08f - f * 1.67f + Y * .41f;
            aim += f * .61f;
            field = 49;
        } else {
            bool wide = camera == 1;
            eye = p.p.flat() + Y * (cameraY + (wide ? 3.85f : 2.16f) + .27f * pace + .13f * lifted) -
                  f * ((wide ? 7.28f : 4.72f) + pace * .68f) + r * ((wide ? .43f : 1.04f) + 1.11f * lifted);
            aim += f * (1.66f + pace * 1.1f);
        }
        float safe = clearPath(focus, eye);
        if (safe < 1) {
            eye = mix(focus, eye, safe) + Y * (1 - safe) * 3.11f;
            aim = mix(focus, aim, safe);
        }
        return {eye, aim, field + 14 * (1 - safe), .083f * p.lean};
    }
    if (p.travel == DRIVER && (mode == PLAYBACK || (orbit && !rearView))) {
        bool replay = mode == PLAYBACK;
        float t = replay ? smooth(wreck.phase()) : 0;
        V contact = replay ? wreck.last.back().chassis.hit : V();
        bool pair = replay && multiple;
        float angle = orbitAngle;
        if (replay)
            angle = (contact.x < -.3f ? PI : 0) +
                    sign(contact.z) * (pair ? mix(1.86f, 1.098f, t) : mix(1.218f, 1.57f, t));
        V push = (forward(p.yaw) * contact.x + rightOf(forward(p.yaw)) * contact.z) / 2.25f;
        V aim = p.p + Y * (.79f + p.chassis.rise) + push * (pair ? 2.05f : .39f);
        float range = (pair ? 7.55f : 5.36f - (replay ? .52f * sinf(t * PI) : 0.f)) * max(1.f, 1.69f / aspect);
        auto angleEye = [&](float a) {
            return aim + forward(p.yaw + a) * range +
                   Y * (.93f + (replay ? .79f + .6f * cosf(PI * t) : .42f * sinf(angle * 2)));
        };
        V eye = angleEye(angle);
        float safe = clearPath(aim, eye);
        // Rotate around a blocked view before bringing the camera inward.
        // Leave a margin for awnings and shop trim that extend past a wall.
        if (safe < .985f) {
            for (int i = 1; i <= 7 && safe < .985f; i++) {
                for (int side : {1, -1}) {
                    V probe = angleEye(angle + side * .245f * i);
                    float span = clearPath(aim, probe);
                    if (span > safe + .003f) {
                        safe = span;
                        eye = probe;
                    }
                    if (safe > .985f) break;
                }
            }
        }
        if (safe < 1) {
            eye = mix(aim, eye, safe);
            eye.y += 4.24f * (1 - safe);
        }
        return {eye, aim, 42.4f + (1 - safe) * 20};
    }
    if (mode == PLAYBACK) {
        float v = tape.phase(), t = smooth(v);
        float heading0 = tape.last[tape.last.size() / 2].yaw;
        float a = heading0 + mix(.82f, 2.69f, t);
        float dist = 3.64f + .45f * cosf(v * TAU) + max(0.f, 1.5f - aspect);
        V eye = focus + forward(a) * dist + Y * (.34f + .69f * cosf(5.5f * t) - .37f * limit(p.air));
        eye.y = max(eye.y, ground(eye) + .38f);
        float free = clearPath(focus, eye);
        if (free < .77f) {
            V other = focus + forward(heading0 * 2 - a) * dist + Y * .38f;
            if (clearPath(focus, other) > free + .15f) eye = other;
        }
        eye = mix(focus, eye, clearPath(focus, eye));
        eye.y = max(eye.y, .33f);
        return {eye, focus - Y * .057f, 47 + .83f * cosf(5 * v), .035f * sinf(6 * v)};
    }
    if (p.travel == DRIVER) {
        float pace = limit(abs(p.speed) / 33);
        if (rearView) {
            // A rear-window view keeps close pursuit vehicles visible over the trunk.
            bool tall = p.vehicleType == VAN || p.vehicleType == WAGON;
            V back = -forward(p.yaw);
            float height = tall ? 2.26f : 1.92f;
            V eye = p.p + Y * height + back * (tall ? 1.72f : .95f);
            return {eye, eye + back * 12 + Y * (12 * slopeAngle(p.p, back) - 2.03f), 70};
        }
        V f = forward(cameraYaw), r = rightOf(f);
        if (camera == 2) {
            V eye = p.p + Y * 1.54f + forward(p.yaw) * 1.15f;
            return {eye, eye + forward(p.yaw) * 13 - Y * .91f, 73.5f + pace * 6};
        }
        float shake = p.chassis.energy * p.chassis.flash * p.chassis.flash;
        float distance = camera == 1 ? 9.56f : 6.73f;
        V eye = p.p.flat() + Y * (cameraY + (camera == 1 ? 5.5f : 2.96f) + pace * .59f) -
                f * (distance + pace * .61f) + r * .25f;
        eye += Y * (shake * sinf(p.time * 79) + p.chassis.rise * .26f) + r * (shake * cosf(p.time * 91));
        V center = p.p + Y * 1.12f, aim = center + f * 2.49f;
        float safe = clearPath(center, eye);
        if (safe < 1) {
            eye = mix(center, eye, safe);
            eye.y += (1 - safe) * 4.66f;
            aim = mix(center, aim, safe);
        }
        return {eye, aim, 61.5f + pace * 7.6f + (1 - safe) * 12, p.lean * .16f};
    }
    if (rearView) {
        if (heat) {
            V f = forward(cameraYaw), r = rightOf(f);
            V eye = focus + f * 2.55f + r * 1.62f + Y * 1.089f;
            return {mix(focus, eye, clearPath(focus, eye)), focus - f * 3.52f + Y * .19f, 60};
        }
        V eye = focus + forward(cameraYaw) * 3.86f + Y * .93f;
        return {mix(focus, eye, clearPath(focus, eye)), focus, 63};
    }
    if (p.arcade.active && camera == 0) {
        V f = forward(p.yaw), r = rightOf(f);
        V anchor = p.p + Y * 1.38f;
        V eye = anchor - f * 2.33f + r * .799f + Y * (.57f + .26f * p.arcade.flash);
        float free = clearPath(anchor, eye);
        eye = mix(anchor, eye, free) + Y * (1 - free) * 1.12f;
        return {eye, anchor + f * 5.33f + r * .44f - Y * .34f, 55 + (1 - free) * 8};
    }
    float pace = limit(abs(p.speed) / 13);
    float yaw = cameraYaw;
    V f = forward(yaw), r = rightOf(f);
    float idle = camera == 0 ? idleOrbit : 0;
    float dist = camera == 1 ? 5.46f : 3.87f - .41f * idle;
    float rise = camera == 1 ? 3.22f : 2.1f;
    V eye = p.p.flat() + Y * (cameraY + rise + .23f * pace - .31f * idle) - f * dist +
            r * (.77f - .25f * pace + 1.21f * idle);
    V target = p.p.flat() + Y * (.99f + mix(cameraY, p.p.y, .57f)) + f * (1.24f + pace * .39f);
    float fightView = 0;
    if (p.travel == ON_FOOT && camera == 0) {
        fightView = p.combat.stance;
        eye = mix(eye, p.p.flat() + Y * (cameraY + 1.54f) + r * 3.22f - f * 1.12f, fightView);
        target = mix(target, focus + f * .55f + Y * .123f, fightView);
    }
    if (camera == 2) {
        eye = p.p.flat() + Y * (cameraY + 1.38f) + r * 3.24f - f * 1.55f;
        target = focus + f * .48f;
    }
    float safe = clearPath(focus, eye);
    if (safe < 1) {
        eye = mix(focus, eye, max(.1f, safe));
        eye.y += 2.28f * (1 - safe);
        target = mix(focus, target, safe);
    }
    return {eye, target, 56.5f + 5.5f * pace + (1 - safe) * 11 - fightView * 8.8f, .048f * p.lean};
}
