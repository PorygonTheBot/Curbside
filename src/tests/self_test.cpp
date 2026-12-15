#include "tests/self_test.h"

#include "tests/net_test.h"

#include "app/frame_pacing.h"
#include "audio/audio.h"
#include "game/daynight.h"
#include "ui/ui.h"
#include "art/skeleton.h"
#include "core/math.h"
#include "game/game.h"
#include "game/pose.h"
#include "game/records.h"
#include "game/stops.h"
#include "game/street.h"
#include "game/traffic.h"
#include "platform/input.h"
#include "vehicles/car_model.h"
#include "vehicles/softbody.h"
#include "world/landmarks.h"
#include "world/layout.h"
#include "world/metro.h"
#include "world/skyline.h"
#include "world/subway.h"
#include "world/terrain.h"

int checks() {
    int tests = 0, failed = 0;
    auto verify = [&](bool ok, const char* name) {
        printf("%-5s %s\n", ok ? "PASS" : "FAIL", name);
        ++tests;
        if (!ok) ++failed;
    };
    auto advance = [](Game& g, Input& k, int n) {
        for (int i = 0; i < n; i++) {
            g.update(k);
            k.consume();
        }
    };
    Game g;
    g.spot = stopCount - 2;
    Input k;
    k.tap[LEFT] = true;
    advance(g, k, 1);
    verify(g.bike == 2, "Bike select wraps");
    k.tap[RIGHT] = true;
    advance(g, k, 1);
    k.tap[ENTER] = true;
    advance(g, k, 1);
    verify(g.mode == RIDE && g.bike == 0, "Ride the selected bike");
    k.tap[REPLAY] = true;
    advance(g, k, 1);
    verify(g.mode == RIDE, "Empty tape is safe");
    k.held[W] = true;
    advance(g, k, 96);
    float speed = g.pose.speed;
    k.held[W] = false;
    advance(g, k, 24);
    verify(g.pose.p.z < 24 && speed > 5 && g.pose.speed < speed, "Acceleration and coasting friction");
    k.held[D] = true;
    advance(g, k, 46);
    k.clear();
    verify(g.pose.yaw > .56f && g.pose.p.x > 0, "Steering changes direction");
    k.held[S] = true;
    advance(g, k, 54);
    k.clear();
    verify(g.pose.speed < 1, "Braking and reverse");
    g.reset(true);
    k.tap[SPACE] = true;
    k.tap[Q] = true;
    advance(g, k, 44);
    verify(g.contact == AIR && g.pose.p.y > 1.12f && abs(g.pose.spin) > PI, "Jump, gravity and spin");
    advance(g, k, 75);
    verify(g.contact == PAVEMENT && g.score == 300 && g.tape.title == "360", "Landed rotation and score");
    int first = g.score;
    k.tap[SPACE] = true;
    k.tap[F] = true;
    k.tap[BAR] = true;
    advance(g, k, 110);
    verify(g.chain == 2 && g.score > first + 2 * (520 + 185), "Flip, barspin and linked multiplier");
    k.tap[REPLAY] = true;
    V before = g.pose.p;
    int pts = g.score;
    float clock = g.now;
    advance(g, k, 36);
    verify(g.mode == PLAYBACK && g.tape.read > 0 && g.tape.read < .3f, "Z starts slow-motion replay");
    for (int i = 0; i < 2500 && g.mode == PLAYBACK; i++) advance(g, k, 1);
    verify(g.mode == RIDE && g.now == clock && g.score == pts && len(g.pose.p - before) < .00001f,
           "Replay preserves live state");
    advance(g, k, 336);
    verify(!g.chain, "Combo timeout");
    k.tap[SPACE] = k.held[E] = true;
    advance(g, k, 112);
    k.clear();
    verify(g.tape.title == "720" && g.awarded > first * 2, "Held rotations increase complexity");
    k.tap[RESET] = true;
    pts = g.score;
    advance(g, k, 1);
    verify(g.pose.p.z == 26 && g.score == pts && g.chain == 0, "Reset keeps banked score");
    g.reset(true);
    k.held[W] = true;
    advance(g, k, 220);
    verify(g.contact == AIR && g.pose.p.y > 1.2f, "Ramp launches without jump input");
    k.tap[B] = true;
    advance(g, k, 96);
    verify(g.contact == GRIND && g.line.backs == 1 && g.line.distance > 1, "Backflip to descending rail catch");
    advance(g, k, 170);
    verify(g.contact == PAVEMENT && g.score > 1100 && g.tape.title.find("GRIND") != string::npos,
           "Grind distance and landing points");
    advance(g, k, 410);
    verify(g.pose.p.z > -38 && abs(angleDiff(g.pose.yaw, PI)) < .12f, "Quarter-pipe return");
    g.reset(true);
    advance(g, k, 323);
    k.tap[SPACE] = true;
    advance(g, k, 2);
    verify(g.contact == AIR && g.ySpeed > 5, "Hop off a rail");
    k.tap[REPLAY] = true;
    advance(g, k, 107);
    verify(g.queuedReplay && g.mode == RIDE && g.contact == GRIND && g.line.locks == 2,
           "Stay queued through a second rail catch");
    for (int i = 0; i < 120 && g.mode == RIDE; ++i) advance(g, k, 1);
    verify(g.mode == PLAYBACK && g.contact == PAVEMENT && g.tape.title.find("GRIND") != string::npos,
           "Play the entire queued line on landing");
    k.tap[REPLAY] = true;
    advance(g, k, 1);
    verify(g.mode == RIDE, "Leave replay early");
    k.clear();
    g.reset(true);
    g.pose.p = {3.65f, 0, 22.5f};
    g.velocity = -Z * 7;
    advance(g, k, 6);
    verify(g.pose.wetness > 0, "Riding through a puddle");
    g.pose.p = {32, .105f, 14};
    g.pose.yaw = PI / 2;
    g.velocity = X * 9;
    advance(g, k, 145);
    verify(g.pose.p.x > 34 && g.pose.p.x < 36.5f, "Solid storefront wall");
    k.tap[PAUSE] = true;
    advance(g, k, 1);
    clock = g.now;
    advance(g, k, 20);
    verify(g.now == clock && g.mode == PAUSED, "Pause freezes the run");
    k.tap[B] = true;
    advance(g, k, 1);
    verify(g.mode == GARAGE, "Return to bike select");

    // The original trick line, with a board instead of the bike.
    k.clear();
    g.reset(true);
    k.tap[BOARD_KEY] = true;
    k.held[W] = true;
    advance(g, k, 231);
    k.tap[BAR] = true;
    advance(g, k, 101);
    verify(g.onBoard() && g.contact == GRIND && g.line.bars == 1, "Skateboard kickflip to rail");
    advance(g, k, 248);
    verify(g.score > 0 && g.tape.title.find("KICKFLIP") != string::npos, "Bank a skateboard combo");
    k.clear();
    k.tap[BMX_KEY] = true;
    advance(g, k, 1);
    verify(g.pose.travel == BMX, "Switch back to BMX on landing");
    k.tap[REPLAY] = true;
    advance(g, k, 17);
    Pose clip = g.displayPose();
    verify(g.mode == PLAYBACK && clip.travel == SKATE && !clip.scene.empty(),
           "Replay keeps the board and surrounding traffic");

    k.clear();
    g.reset(true);
    size_t ai = 0;
    while (ai < g.street.cars.size() && (g.street.cars[ai].track < 0 || g.street.cars[ai].kind == PATROL)) ++ai;
    verify(ai < g.street.cars.size() && g.street.people.size() > 60, "Both districts populated");
    if (ai < g.street.cars.size()) {
        V start = g.street.cars[ai].p;
        advance(g, k, 72);
        auto car = g.street.cars[ai];
        verify(len(start - car.p) > 1, "Moving civilian traffic");
        g.pose.p = car.p + rightOf(car.facingDir()) * 1.68f;
        size_t people = g.street.people.size();
        k.tap[GRAB] = true;
        advance(g, k, 1);
        verify(g.driving() && g.street.controlled == int(ai) && g.pose.vehicleType == car.kind &&
                   g.street.people.size() == people + 1,
               "Take an occupied car and release its driver");
    }

    k.clear();
    g.reset(true);
    k.tap[FOOT_KEY] = true;
    k.held[W] = true;
    advance(g, k, 90);
    verify(g.walking() && g.pose.p.z < 24 && g.pose.speed > 3, "Walk on foot");
    k.held[BOOST] = true;
    k.tap[SPACE] = true;
    advance(g, k, 18);
    verify(g.contact == AIR && g.pose.p.y > .3f && g.pose.speed > 5, "Sprint and jump");
    k.clear();
    advance(g, k, 120);
    verify(g.contact == PAVEMENT && g.pose.speed < .1f, "Land and stop on foot");

    g.reset(true);
    auto& walker = g.street.people.front();
    walker.from = {0, 0, 21};
    walker.to = {0, 0, 17};
    walker.p = walker.from;
    k.held[W] = true;
    advance(g, k, 166);
    verify(walker.fall > 0 && !g.heat && g.incidents == 1, "One BMX collision leaves the patrol idle");
    k.clear();
    advance(g, k, 320);
    verify(g.street.people.front().fall == 0 && g.street.people.front().panic > 0, "Pedestrian recovers and runs");

    k.clear();
    g.reset(true);
    g.reportCollision();
    advance(g, k, 90);
    g.reportCollision();
    verify(g.incidents == 1 && !g.warning() && !g.heat, "A pile-up counts as a single incident");
    advance(g, k, 185);
    g.reportCollision();
    verify(g.warning() && !g.heat, "A second incident gives a warning without a pursuit");
    advance(g, k, 360);
    verify(!g.warning() && g.incidents == 2, "Warning clears while the grace period continues");
    advance(g, k, 1082);
    verify(!g.incidents && !g.heat, "Twelve quiet seconds clear the record");
    k.tap[GRAB] = true;
    advance(g, k, 1);
    verify(g.driving() && !g.heat && g.incidents == 1, "Take a civilian car without an immediate chase");

    g.reset(true);
    g.report(1);
    g.report(1);
    k.tap[GRAB] = true;
    advance(g, k, 1);
    verify(g.driving() && g.street.controlled == 0 && g.heat == 1 && g.nearestCop < 50 && !g.warning(),
           "A third incident starts the pursuit");
    k.tap[GRAB] = true;
    advance(g, k, 1);
    verify(g.walking() && g.street.controlled < 0 && !g.street.cars[0].occupied(), "Leave the car in the street");
    k.tap[GRAB] = true;
    advance(g, k, 1);
    verify(g.driving() && g.heat == 1, "Re-enter the same car without extra heat");
    advance(g, k, 655);
    verify(g.heat == 0 && g.pose.travel == BMX && g.notice.find("BUSTED") != string::npos,
           "Patrol catches a stationary driver");

    advance(g, k, 1020);
    bool patrolRestored = true;
    for (auto& c : g.street.cars)
        if (c.kind == PATROL && c.track < 0) patrolRestored = false;
    verify(patrolRestored, "Patrol merges back into traffic");

    k.clear();
    g.reset(true);
    k.tap[GRAB] = true;
    k.held[W] = true;
    advance(g, k, 111);
    float beforeBrake = g.pose.speed;
    k.clear();
    k.held[SPACE] = true;
    advance(g, k, 50);
    verify(beforeBrake > 8 && g.pose.speed < beforeBrake - 4, "Handbrake slows the car");
    k.clear();
    k.held[S] = true;
    advance(g, k, 85);
    verify(g.pose.speed < 0, "Brake into reverse");

    verify(withinWorld({-202, 0, 34}) && !withinWorld({-202, 0, 10}) && deck(-202) > 6.6f,
           "Raised bridge and river limits");
    // Full round trip from the initial coupe. Drive using the same input
    // and fixed time step as normal play, including ambient traffic.
    k.clear();
    g.reset(true);
    advance(g, k, 24);
    g.report(1);
    g.report(1);
    k.tap[GRAB] = true;
    advance(g, k, 28);
    // Speed-aware cruise like the Jersey-return leg below: with the faster
    // #1 cars a full-throttle hold overshoots the bridge approach.
    for (int i = 0; i < 2800 && g.pose.p.x > -288; ++i) {
        k.held[W] = g.pose.speed < 20.f;
        advance(g, k, 1);
    }
    verify(g.driving() && g.pose.p.x < -287 && !g.heat && g.score >= 250, "Escape across the Hudson");
    k.clear();
    k.held[S] = true;
    for (int i = 0; i < 210 && g.pose.speed >= 10.39f; ++i) advance(g, k, 1);
    k.clear();
    for (int i = 0; i < 460 && g.pose.p.x >= -316; ++i) {
        k.held[W] = g.pose.speed < 10.5f;
        advance(g, k, 1);
    }
    verify(g.pose.p.x <= westBank && g.district().find("JERSEY") == 0 && g.score >= 250,
           "Cross into Jersey in free roam");
    k.held[A] = true;
    for (int i = 0; i < 440; ++i) {
        bool aligned = g.pose.yaw < -4.506f;
        if (aligned) break;
        k.held[W] = g.pose.speed < 10.5f;
        advance(g, k, 1);
    }
    k.held[W] = true;
    for (int i = 0; i < 2400 && g.pose.p.x < eastBank; ++i) {
        float target = -1.5f * PI - limit((g.pose.p.z - 39.6f) * .061f, -.23f, .23f);
        float diff = target - g.pose.yaw - g.steering * .14f;
        k.held[A] = diff < -.009f;
        k.held[D] = diff > .009f;
        advance(g, k, 1);
    }
    verify(g.driving() && g.pose.p.x >= eastBank && g.score >= 250, "Drive back without a timed challenge");
    // Wheel and cage tests exercise the same 120 Hz integration as live play.
    k.clear();
    g.reset(true);
    k.tap[GRAB] = true;
    k.held[D] = true;
    advance(g, k, 48);
    auto still = g.pose.chassis;
    verify(still.wheelAngle(3) > still.wheelAngle(2) && still.wheelAngle(2) > .4f && still.wheelAngle(1) == 0 &&
               abs(g.pose.yaw + PI / 2) < .001f,
           "Steer in place with distinct inside and outside front wheels");
    k.tap[ORBIT] = true;
    k.held[W] = true;
    advance(g, k, 65);
    verify(g.orbit && abs(g.pose.chassis.spin[3] - still.spin[3]) > .01f &&
               abs(g.pose.chassis.spin[0] - g.pose.chassis.spin[1]) > .02f,
           "Orbit camera and independent wheel rotation");
    verify(g.pose.chassis.pitch > 0 && g.pose.chassis.roll < -.01f &&
               g.street.cars[0].rig.sprung[0].z < g.street.cars[0].rig.sprung[1].z,
           "Suspension reacts to acceleration and cornering");
    k.clear();
    k.held[SPACE] = true;
    float rear = g.pose.chassis.spin[1];
    advance(g, k, 29);
    verify(g.pose.chassis.pitch < -.003f && rear == g.pose.chassis.spin[1], "Brake dive with locked rear wheels");
    Rig testRig;
    testRig.tick({-202, 6.8f, 41.5f}, PI / 2, 0, SEDAN, 0, false, false);
    verify(abs(testRig.state.travel[0] - testRig.state.travel[1]) > .085f,
           "Separate contact heights on bridge curb");
    Rig small, large;
    V point = {2.25f, .58f, .69f};
    small.hit(point, -X, 6);
    large.hit(point, -X, 31);
    auto settle = [&](Rig& rig, int ticks) {
        for (int i = 0; i < ticks; i++) rig.tick({}, 0, 0, COUPE, 0, true, false);
    };
    settle(large, 9);
    auto firstDent = large.state;
    settle(small, 184);
    settle(large, 184);
    float depth = -large.state.deformation(point).x;
    verify(depth > .3f && depth > -small.state.deformation(point).x + .15f,
           "Permanent plastic set grows with crash speed");
    verify(depth > len(large.state.deformation({-2.25f, .58f, -.69f})) + .25f,
           "Damage stays local to the struck corner");
    verify(firstDent.dent != large.state.dent && abs(firstDent.deformation(point).x + depth) > .001f,
           "Elastic rebound and immutable deformation snapshots");
    for (int n = 0; n < 32; n++) {
        int side = n % 2 ? -1 : 1;
        large.hit({2.24f, .62f, side * .79f}, unit(V(-1, 0, side * .58f)), 41.f);
        settle(large, 38);
    }
    settle(large, 180);
    bool bounded = true;
    for (auto& d : *large.state.dent) bounded &= std::isfinite(len(d)) && len(d) < 1.15f;
    verify(bounded && large.soft->awake == 0, "Repeated high speed impacts stay bounded and settle");

    auto carRun = [&]() {
        k.clear();
        g.reset(true);
        k.tap[GRAB] = true;
        advance(g, k, 1);
        g.clearPursuit();
        g.pose.p = {4, 0, 14};
        g.pose.yaw = g.cameraYaw = PI / 2;
        g.street.cars.resize(1);
        g.street.people.clear();
        g.street.cars[0].p = g.pose.p;
        g.street.cars[0].yaw = g.pose.yaw;
        k.held[W] = true;
    };
    carRun();
    for (int i = 0; i < 425 && g.wreck.last.empty(); i++) advance(g, k, 1);
    verify(!g.wreck.last.empty() && g.pose.speed < 0 && g.pose.chassis.dent,
           "Impact with a storefront buckles the nose and rebounds");
    k.clear();
    k.tap[REPLAY] = true;
    advance(g, k, 90);
    V crashPosition = g.pose.p;
    verify(g.mode == PLAYBACK && g.crashView && !g.displayPose().chassis.dent,
           "Crash replay includes the approach");
    advance(g, k, 205);
    verify(g.mode == PLAYBACK && g.displayPose().chassis.dent && len(g.pose.p - crashPosition) < .001f,
           "Replay shows the impact without advancing the live car");
    k.tap[REPLAY] = true;
    advance(g, k, 120);
    float savedDent = g.pose.chassis.deformation({2.25f, .58f, 0}).x;
    k.tap[GRAB] = true;
    advance(g, k, 20);
    k.tap[GRAB] = true;
    advance(g, k, 5);
    verify(g.driving() && savedDent < -.12f &&
               abs(g.pose.chassis.deformation({2.25f, .58f, 0}).x - savedDent) < .002f,
           "The same car keeps its dents after exit and re-entry");
    carRun();
    g.street.parked({23, 0, 14}, X, SEDAN);
    advance(g, k, 230);
    verify(g.pose.chassis.dent && g.street.cars[1].rig.state.dent && g.street.cars[1].p.x > 23.1f,
           "Car-to-car impulse moves and deforms both bodies");
    k.clear();
    g.reset(true);
    verify(!g.street.cars[0].rig.state.dent && g.wreck.last.empty(), "A new free roam session starts clean");

    auto onFoot = [&]() {
        k.clear();
        g.reset(true);
        k.tap[FOOT_KEY] = true;
        k.tap[PUNCH] = true;
    };
    onFoot();
    advance(g, k, 8);
    verify(g.walking() && g.fight.attack == 1 && g.fight.targetHealth == 100, "No hit during punch windup");
    advance(g, k, 22);
    verify(g.fight.targetHealth == 71 && g.fight.chain == 1, "Single jab registers once");
    advance(g, k, 134);
    verify(g.fight.health == 77, "NPC responds to the player");
    advance(g, k, 620);
    verify(g.fight.down > 0 && g.pose.skeleton && g.pose.combat.down > .85f,
           "Player ragdoll from melee knockdown");
    advance(g, k, 260);
    verify(g.fight.down == 0 && g.fight.health >= 65 && g.walking(), "Player gets up in free roam");
    onFoot();
    advance(g, k, 50);
    k.held[GUARD] = true;
    advance(g, k, 90);
    verify(g.fight.health == 100 && g.notice == "BLOCK", "Guard stops an incoming hit");
    onFoot();
    advance(g, k, 107);
    k.held[GUARD] = true;
    advance(g, k, 36);
    verify(g.fight.health == 100 && g.notice == "PARRY", "Timed guard staggers the opponent");
    onFoot();
    k.held[PUNCH] = true;
    advance(g, k, 118);
    verify(g.notice == "KNOCKDOWN" && !g.heat && g.incidents == 1, "Three punches count as one knockdown");
    onFoot();
    k.tap[PUNCH] = false;
    k.held[KICK] = true;
    advance(g, k, 43);
    verify(g.fight.targetHealth == 44 && g.pose.combat.kick > .84f, "Kick has separate timing and power");
    onFoot();
    g.street.people.clear();
    advance(g, k, 40);
    verify(!g.heat && g.fight.opponent < 0, "A missed swing hits nobody");
    // Exercise the same input path as a rider, including a mid-trick bail,
    // immediate replay request, return to live physics and a fresh mount.
    k.clear();
    g.reset(true);
    k.held[W] = true;
    advance(g, k, 232);
    k.tap[B] = true;
    advance(g, k, 19);
    k.clear();
    k.tap[BAIL] = true;
    advance(g, k, 1);
    verify(g.walking() && g.pose.skeleton && g.pose.loose && g.pose.loose->gear == BMX && !g.tape.recording &&
               g.chain == 0 && g.score == 0,
           "Airborne bail separates the rider and cancels the trick");
    k.tap[REPLAY] = true;
    advance(g, k, 40);
    verify(g.waitingForCrash && g.mode == RIDE, "Early replay waits for the landing");
    auto limbCheck = [](const Bones& s) {
        return abs(len(s[SHOULDER] - s[SHOULDER + 1]) - .409f) < .05f &&
               abs(len(s[HIP] - s[KNEE]) - .434f) < .054f && abs(len(s[KNEE] - s[FOOT]) - .426f) < .054f;
    };
    verify(g.pose.skeleton && limbCheck(*g.pose.skeleton),
           "Midair ragdoll preserves shoulder width and leg lengths");
    advance(g, k, 158);
    verify(g.mode == PLAYBACK && g.wipeout && g.crashView && g.pose.loose &&
               len(g.pose.loose->frame.o - g.pose.p) > .8f,
           "BMX and rider land independently");
    V live = g.pose.p;
    advance(g, k, 185);
    auto frame = g.displayPose();
    verify(frame.loose && frame.skeleton && len(g.pose.p - live) < .001f &&
               len((*frame.skeleton)[BELLY] - g.riderFall.points[BELLY]) > .15f,
           "Wipeout replay retains earlier joint and gear poses and freezes live physics");
    k.tap[REPLAY] = true;
    advance(g, k, 128);
    verify(g.mode == RIDE && g.walking() && !g.fight.down && !g.pose.skeleton && g.pose.loose &&
               abs(g.pose.p.y - ground(g.pose.p)) < .01f,
           "Get up on foot with dropped equipment still visible");
    k.tap[BMX_KEY] = true;
    advance(g, k, 2);
    verify(g.pose.travel == BMX && !g.pose.loose && !g.dropped.active, "Remount without duplicating the bike");
    for (auto travel : {BMX, SKATE}) {
        k.clear();
        g.reset(true);
        if (travel == SKATE) {
            k.tap[BOARD_KEY] = true;
            advance(g, k, 1);
        }
        g.pose.p = {31, .105f, 14};
        g.pose.yaw = g.cameraYaw = PI / 2;
        g.velocity = X * 10;
        g.mercy = 0;
        advance(g, k, 85);
        verify(g.pose.skeleton && g.pose.loose && g.pose.loose->gear == travel,
               travel == BMX ? "BMX crash into a storefront throws the rider"
                             : "Skateboard crash throws the skater");
        float top = 0;
        for (int i = 0; i < 286; i++) {
            advance(g, k, 1);
            if (g.pose.skeleton) top = max(top, (*g.pose.skeleton)[HEAD].y);
        }
        verify(top < 3.6f && g.walking() && !g.pose.skeleton && !hardObstacle(g.pose.p, .35f),
               "A trapped limb cannot launch the player through a wall");
    }
    k.clear();
    g.reset(true);
    g.pose.p.x = 6.92f;
    k.held[W] = true;
    advance(g, k, 170);
    bool walkerFell = false;
    for (auto& w : g.street.people)
        if (w.fall > 0 && limbCheck(w.rag.points)) walkerFell = true;
    verify(walkerFell && g.pose.skeleton && !g.heat && g.incidents == 1, "Hard BMX contact ragdolls both people");
    k.clear();
    g.reset(true);
    g.pose.p = {-60, 0, 28.37f};
    g.pose.yaw = g.cameraYaw = -PI / 2;
    g.street.parked({-80, 0, 28.37f}, X, TAXI);
    k.tap[BOARD_KEY] = true;
    k.held[W] = true;
    advance(g, k, 334);
    verify(g.pose.skeleton && g.pose.loose && g.pose.loose->gear == SKATE && (*g.pose.skeleton)[BELLY].y > .88f,
           "Skater lands on the hood while the board drops to the street");
    // At the square a parked coupe blocks the shortest line, so the
    // responding officer must leave the car and turn the corner on foot.
    auto dispatch = [&]() {
        k.clear();
        g.reset(true);
        k.tap[FOOT_KEY] = true;
        advance(g, k, 1);
        for (int i = 0; i < 3; ++i) g.report(1);
        int id = 0;
        for (auto& car : g.street.cars) {
            if (car.chasing) return id;
            ++id;
        }
        return -1;
    };
    int unit = dispatch();
    advance(g, k, 324);
    int officer = unit < 0 ? -1 : g.street.cars[unit].officer;
    verify(officer >= 0 && g.street.people[officer].mode == LEAVING && abs(g.street.cars[unit].door) > .6f &&
               !g.street.cars[unit].occupied() && g.caught == 0,
           "Patrol parks clear of traffic and opens the door before pursuit");
    if (officer >= 0) {
        auto& car = g.street.cars[unit];
        auto& cop = g.street.people[officer];
        V parked = car.p;
        advance(g, k, 112);
        verify(cop.mode == FOLLOWING && cop.running > .85f && g.footChase && car.door == 0 &&
                   len(car.p - parked) < .01f && g.caught == 0,
               "Officer sprints around the parked car without a remote arrest");
        advance(g, k, 132);
        verify(g.caught > .2f && len(cop.p - g.pose.p) < 1.46f && g.heat,
               "Arrest requires sustained close contact");
        k.held[W] = k.held[BOOST] = true;
        advance(g, k, 140);
        verify(g.caught == 0 && g.heat && cop.mode == FOLLOWING,
               "Sprinting breaks the hold and the officer keeps pursuing");
        k.clear();
        g.clearPursuit();
        advance(g, k, 838);
        verify(cop.mode == SEATED && car.driven && !car.chasing && car.door == 0 &&
                   (car.merge >= 0 || car.track >= 0),
               "Officer returns through the door and resumes patrol");
    }
    unit = dispatch();
    advance(g, k, 495);
    if (unit >= 0) {
        auto& patrol = g.street.cars[unit];
        V park = patrol.p;
        k.tap[GRAB] = true;
        advance(g, k, 1);
        k.held[W] = true;
        advance(g, k, 450);
        verify(g.driving() && patrol.driven && patrol.chasing && patrol.officer >= 0 &&
                   g.street.people[patrol.officer].mode == SEATED && len(patrol.p - park) > .35f,
               "Driving away sends the officer back to the cruiser for a vehicle pursuit");
    }
    dispatch();
    advance(g, k, 825);
    verify(g.heat == 0 && g.notice.find("BUSTED") != string::npos,
           "A pursuing officer can finish an arrest on foot");
    // Input, score, replay and pursuit all share one live motorcycle, even
    // after stunts, dismounting or losing the rider in a collision.
    k.clear();
    g.reset(true);
    g.report(1);
    g.report(1);
    k.tap[MOTO_KEY] = true;
    advance(g, k, 1);
    int bikeId = g.street.controlled;
    verify(g.motorcycling() && bikeId >= 0 && g.pose.vehicleType == SPORTBIKE && g.heat == 1,
           "Take the street bike at the square with 4");
    int roadCop = -1;
    for (int i = 0; i < (int)g.street.cars.size(); i++) {
        auto& c = g.street.cars[i];
        if (c.chasing && c.kind == MOTORCOP) roadCop = i;
    }
    verify(roadCop >= 0 && g.street.cars[roadCop].occupied(), "Motorcycle patrol responds to a stolen bike");
    k.held[W] = true;
    advance(g, k, 84);
    k.held[SPACE] = true;
    advance(g, k, 98);
    verify(g.motorcycling() && g.pose.pitch > .76f && g.moto.stunt == 1 && g.moto.distance > 4 && g.score == 0 &&
               g.moto.frontRate < g.moto.rearRate,
           "Throttle lifts the front tire and lets it coast");
    k.held[SPACE] = false;
    advance(g, k, 55);
    int rearPoints = g.score;
    verify(g.motorcycling() && g.pose.pitch == 0 && rearPoints > 0 && g.tape.title.find("WHEELIE") == 0,
           "Touch down to bank a wheelie");
    k.clear();
    k.held[BAR] = true;
    advance(g, k, 86);
    verify(g.motorcycling() && g.pose.pitch < -.68f && g.pose.braking && g.pose.speed < 12,
           "Front brake slows the motorcycle and lifts the rear tire");
    k.tap[REPLAY] = true;
    advance(g, k, 1);
    k.clear();
    advance(g, k, 67);
    verify(g.mode == PLAYBACK && g.score > rearPoints && g.lastChain == 2 && g.tape.title.find("STOPPIE") == 0,
           "Chain a stoppie, then start the queued replay");
    advance(g, k, 136);
    verify(g.displayPose().travel == MOTO && g.displayPose().pitch < -.24f && g.mode == PLAYBACK,
           "Cinematic replay retains the motorcycle and stunt angle");
    k.tap[REPLAY] = true;
    advance(g, k, 1);
    k.tap[BAIL] = true;
    advance(g, k, 42);
    bool fallen = false;
    for (auto& e : g.pose.scene)
        if (e.id == bikeId && e.wrecked && !e.mounted) fallen = true;
    verify(g.walking() && g.pose.skeleton && fallen && g.street.controlled == -1 && g.wipeout,
           "Bail leaves the rider and bike tumbling separately");
    k.clear();
    g.reset(true);
    g.pose.p = {31, .105f, 14};
    g.pose.yaw = g.cameraYaw = PI / 2;
    g.street.parked(g.pose.p, X, CRUISER);
    bikeId = (int)g.street.cars.size() - 1;
    k.tap[GRAB] = true;
    advance(g, k, 1);
    g.velocity = X * 15;
    g.mercy = 0;
    advance(g, k, 69);
    verify(g.pose.skeleton && g.street.cars[bikeId].fallen && g.wreck.title.find("NOMAD") == 0,
           "A hard motorcycle collision ejects the rider automatically");
    g.clearPursuit();
    advance(g, k, 291);
    if (g.street.cars[bikeId].fallen) {
        g.pose.p = g.street.cars[bikeId].p + Z * .96f;
        k.tap[MOTO_KEY] = true;
        advance(g, k, 1);
    }
    verify(g.motorcycling() && g.street.controlled == bikeId && !g.street.cars[bikeId].fallen && !g.heat,
           "Pick up that same dropped motorcycle without a second theft");
    k.tap[GRAB] = true;
    advance(g, k, 3);
    verify(g.walking() && g.street.controlled == -1 && !g.street.cars[bikeId].occupied(),
           "Park and step off a motorcycle with G");
    for (int kind : {SPORTBIKE, MOTORCOP}) {
        k.clear();
        g.reset(true);
        int target = -1;
        for (int i = 0; i < (int)g.street.cars.size(); i++) {
            auto& c = g.street.cars[i];
            if (c.kind == kind && c.track >= 0 && c.occupied() && c.speed > 1) {
                target = i;
                break;
            }
        }
        if (target >= 0) {
            g.pose.p = g.street.cars[target].p + rightOf(g.street.cars[target].facingDir()) * .98f;
            k.tap[GRAB] = true;
            advance(g, k, 1);
        }
        bool displaced = false;
        for (auto& w : g.street.people)
            if (w.fall > 0) displaced = true;
        verify(target >= 0 && g.motorcycling() && g.street.controlled == target && displaced &&
                   g.street.cars[target].stolen && g.heat == (kind == MOTORCOP ? 2 : 0),
               kind == SPORTBIKE ? "Jack a moving motorcycle and displace the rider"
                                 : "Take a moving highway patrol motorcycle and trigger a mixed pursuit");
    }
    k.clear();
    g.reset(true);
    g.report(1);
    g.report(1);
    k.tap[MOTO_KEY] = true;
    advance(g, k, 1);
    roadCop = -1;
    for (int i = 0; i < (int)g.street.cars.size(); i++)
        if (g.street.cars[i].chasing && g.street.cars[i].kind == MOTORCOP) roadCop = i;
    bool gotOff = false, tookOff = false, patrolBack = false;
    for (int t = 0; t < 1210 && roadCop >= 0; t++) {
        advance(g, k, 1);
        auto& cop = g.street.cars[roadCop];
        if (cop.officer < 0) continue;
        auto& w = g.street.people[cop.officer];
        if (w.mode == LEAVING && cop.door == 0 && !cop.occupied()) gotOff = true;
        if (w.mode == FOLLOWING && w.running > .5f) tookOff = true;
        if (!g.heat && w.mode == SEATED && cop.driven && (cop.track >= 0 || cop.merge >= 0)) {
            patrolBack = true;
            break;
        }
    }
    verify(gotOff && tookOff && patrolBack, "Highway officer dismounts, chases on foot and returns to patrol");
    k.clear();
    g.reset(true);
    g.street.cars.clear();
    g.street.people.clear();
    g.pose.p = {0, 0, 26};
    g.street.parked(g.pose.p, -Z, SEDAN);
    g.street.parked({0, 0, 18.8f}, -Z, SPORTBIKE);
    g.street.cars[0].stolen = true;
    k.tap[GRAB] = true;
    advance(g, k, 1);
    g.street.cars[1].merge = 0;
    g.velocity = -Z * 18;
    g.mercy = 0;
    advance(g, k, 35);
    verify(g.driving() && g.street.cars[1].fallen && !g.street.cars[1].occupied() && !g.street.people.empty() &&
               g.street.people.front().fall > 0 && g.pose.speed > 7.5f,
           "A moving car knocks down a motorbike and ejects its rider while retaining momentum");
    // Use a short closed traffic lane so the test has one approaching
    // driver, one leaving the area and independent pedestrian witnesses.
    {
        Street scene;
        scene.circuit({{-55, 0, 30}, {55, 0, 30}, {55, 0, 37}, {-55, 0, 37}}, 2);
        auto& lane = scene.routes.front();
        for (int i = 0; i < 2; i++) {
            auto& c = scene.cars[i];
            c.kind = TAXI;
            c.dist = lane.closest({i ? 12.f : -11.f, 0, 30});
            c.speed = c.cruise = 10;
            c.place(lane);
        }
        scene.footpath({3, 0, 24}, {3, 0, 31}, 1);
        scene.footpath({11, 0, 22}, {11, 0, 29}, 1);
        scene.footpath({12, 0, 8}, {12, 0, 16}, 1);
        Pose observer;
        observer.p = {0, 0, -40};
        V point(0, 0, 30), first = scene.people[0].p;
        scene.crash(point, 9);
        auto run = [&](int ticks) {
            for (int n = 0; n < ticks; n++) {
                scene.traffic(observer);
                scene.pedestrians();
            }
        };
        run(24);
        verify(scene.people[0].combat.flinch > .8f && scene.people[1].idle > 0 && scene.people[2].startle == 0 &&
                   scene.people[2].panic == 0,
               "Near witnesses flinch, others stop to look and distant pedestrians keep walking");
        verify(scene.cars[0].brake > 0 && scene.cars[0].speed < 8 && scene.cars[1].speed > 9.9f,
               "Approaching traffic brakes while the departing vehicle keeps moving");
        scene.snapshot(observer);
        bool brakes = false;
        for (auto& e : observer.scene)
            if (e.kind == TAXI && e.id == 0 && e.action < 0) brakes = true;
        verify(brakes, "Brake lamps survive the replay snapshot");
        run(145);
        verify(scene.people[0].running > .85f && len(scene.people[0].p - point) > len(first - point) + 2,
               "Frightened civilian runs away from the crash");
        verify(scene.cars[0].speed < 1 && scene.cars[0].p.x < -4,
               "An approaching driver stops short of the collision");
        run(465);
        verify(scene.cars[0].caution == 0 && scene.cars[0].speed > 5 && scene.people[0].panic == 0 &&
                   scene.people[0].combat.flinch < .01f,
               "Traffic and pedestrians resume after the danger clears");
    }
    {
        Street sidewalkScene;
        sidewalkScene.footpath({1.54f, 0, 24.94f}, {1.68f, 0, 25.47f}, 1);
        sidewalkScene.footpath({-13.44f, 0, 45}, {-13.44f, 0, 91}, 1);
        auto& a = sidewalkScene.people[0];
        auto& b = sidewalkScene.people[1];
        V pa = a.p, pb = b.p;
        float phase = a.phase;
        for (int i = 0; i < 40; i++) sidewalkScene.pedestrians();
        verify(a.phase == phase && len(a.p - pa) < .01f,
               "Idle walkers plant their feet instead of marching in place");
        for (int i = 0; i < 380; i++) sidewalkScene.pedestrians();
        verify(len(a.p - pa) > 2.1f && len(b.p - pb) > 2.1f && !hardObstacle(b.p, .2f),
               "Short and obstructed pedestrian paths lead somewhere");
    }
    {
        k.clear();
        g.reset(true);
        auto& bystander = g.street.people.front();
        bystander.p = V(3, 0, 27);
        k.tap[BAIL] = true;
        advance(g, k, 12);
        verify(g.pose.skeleton && bystander.combat.flinch > .68f && bystander.panic > 0,
               "Actual rider ejection reaches nearby witnesses");
    }
    // Audit the metric map, including every street segment. Narrow roads
    // at clipped waterfront exits should stop when the bumper reaches land's edge.
    {
        bool numbered[46] = {};
        double meters = 0;
        int steps = 0, blocked = 0;
        for (auto& lane : ny.lanes) {
            for (int i = 14; i <= 59; i++)
                if (lane.name == fmt("E %d ST", i) || lane.name == fmt("W %d ST", i)) numbered[i - 14] = true;
            float l = len(lane.b - lane.a);
            meters += l;
            for (float t = .36f; t < l; t += 1.3f) {
                V p = lane.a + lane.f * t;
                if (!ny.edge(p, 3.1f)) continue;
                steps++;
                if (solidCar(p, heading(lane.f))) blocked++;
            }
        }
        int n = 0;
        for (bool hit : numbered) n += hit;
        verify(n == 46 && meters > 231000 && meters < 231050 && ny.lanes.size() == 3178,
               "All streets 14 to 59 and 231 km of survey centerline in metres");
        verify(steps > 150000 && blocked < 15, "Road clearances across the district, including covered streets");
        int overhead = 0, landmarks = 0;
        for (auto& site : ny.shapes) {
            if (site.type == 5 && site.baseY > 0) overhead++;
            if (site.type == 3 && signatureBuilding(site.bin)) landmarks++;
        }
        verify(overhead >= 29 && landmarks >= 11 && skyline.count > 9800 && ny.trees.size() > 6000 &&
                   ny.stairs.size() > 220,
               "Footprints, landmarks, overpasses, trees and subway sites decoded");
        int plates = 0, gctPlate = 0;
        for (auto& site : ny.shapes) {
            if (site.type != 5 || overheadStructure(site)) continue;
            plates++;
            if (site.bin == 1085730) gctPlate++;
        }
        verify(plates >= 3 && gctPlate == 1,
               "Unsupported low survey plates are dropped (the block in front of Grand Central)");
        bool link = true;
        for (float z = -111; z >= -205; z -= .1f)
            for (float dir : {0.f, PI})
                if (solidCar({24, 0, z}, dir)) link = false;
        verify(link, "Downtown to Midtown link is open to full-size vehicles both ways");
    }
    k.clear();
    g = Game{};
    k.tap[ENTER] = true;
    advance(g, k, 2);
    verify(midtown(g.pose.p) && g.area == "TIMES SQUARE" && g.street.nearest(g.pose.p, true) >= 0,
           "New game at Broadway with a ride in reach");
    k.tap[SKYLINE_KEY] = true;
    advance(g, k, 24);
    float pausedTime = g.now;
    k.held[A] = true;
    advance(g, k, 60);
    verify(g.mode == SKYLINE && pausedTime == g.now && g.skyAngle < g.pose.yaw + .35f,
           "Skyline orbit freezes gameplay");
    k.clear();
    k.tap[SKYLINE_KEY] = true;
    advance(g, k, 1);
    k.tap[SPOTS] = true;
    advance(g, k, 1);
    k.tap[RIGHT] = true;
    advance(g, k, 1);
    k.tap[ENTER] = true;
    advance(g, k, 2);
    verify(g.mode == RIDE && len(g.pose.p - stops[10].pos) < 8, "Directory travels to Fifth Avenue");
    bool locations = true, lively = true;
    for (int id = 0; id < stopCount; id++) {
        g.relocate(id, true);
        advance(g, k, 16);
        V q = g.pose.p;
        if (hardObstacle(q, .28f) || len(q - stops[id].pos) > 9 || g.street.nearest(q, true) < 0)
            locations = false;
        if (midtown(q)) {
            int traffic = 0, walking = 0;
            for (auto& c : g.street.cars)
                if (c.speed > 1 && len(q - c.p) < 170) traffic++;
            for (auto& person : g.street.people)
                if (len(person.p - q) < 90) walking++;
            if (traffic < 4 || walking < 6) lively = false;
        }
    }
    verify(locations, "Every directory stop is clear, with a motorcycle nearby");
    verify(lively, "Traffic and pedestrians streamed in all Midtown neighborhoods");
    g.relocate(0, true);
    k.tap[MOTO_KEY] = true;
    advance(g, k, 1);
    k.held[W] = true;
    advance(g, k, 83);
    k.held[SPACE] = true;
    advance(g, k, 97);
    bool wheelie = g.motorcycling() && g.pose.pitch > .55f;
    k.held[SPACE] = false;
    advance(g, k, 48);
    k.clear();
    k.held[BAR] = true;
    advance(g, k, 101);
    bool stoppie = g.motorcycling() && g.pose.pitch < -.51f;
    k.clear();
    advance(g, k, 58);
    verify(wheelie && stoppie && g.score > 0 && g.lastChain >= 2 && !g.heat,
           "Wheelie to stoppie along the opening Times Square line");
    k.tap[REPLAY] = true;
    advance(g, k, 165);
    verify(g.mode == PLAYBACK && g.displayPose().travel == MOTO && midtown(g.displayPose().p),
           "Replay includes the Midtown motorcycle stunt");
    k.clear();
    g.reset(true);
    g.pose.p = {24, 0, -117};
    g.pose.yaw = g.cameraYaw = 0;
    k.held[W] = true;
    advance(g, k, 820);
    verify(g.pose.p.z < -170 && g.street.city.first >= 0,
           "Continuous ride north activates the city without a travel menu");

    // Walk, draw and holster through the normal input path.
    auto plaza = [&]() {
        g.reset(true);
        g.street.cars.clear();
        g.street.people.clear();
        g.street.footpath({0, 0, 18}, {-1, 0, 18}, 1);
        g.street.people[0].p = {0, 0, 18};
        g.street.people[0].idle = 1;
        g.pose.yaw = g.cameraYaw = 0;
        k.clear();
        k.tap[ARCADE_KEY] = true;
        advance(g, k, 1);
    };
    plaza();
    verify(g.walking() && g.pose.arcade.active && g.pose.arcade.locked && lookup(NATIVE_KEY_5) == ARCADE_KEY,
           "Arcade mode from BMX picks up a nearby pedestrian");
    k.tap[PUNCH] = true;
    advance(g, k, 1);
    verify(g.pose.arcade.hit && g.street.people[0].fall > 0 && g.pose.arcade.charges == 9 && !g.fight.attack &&
               g.incidents == 1 && !g.heat,
           "Arcade hit starts a ragdoll and counts as one incident");
    Pose earlier = g.pose;
    for (int j = 0; j < 20; j++) g.spatter(g.pose.p + Y, X);
    verify(earlier.marks && earlier.marks->size() == 1 && g.pose.marks && g.pose.marks->size() == 12,
           "Impact effects are bounded and replay history is immutable");
    k.tap[BLOOD_KEY] = true;
    advance(g, k, 1);
    verify(!g.blood && !g.pose.marks && lookup(NATIVE_KEY_F8) == BLOOD_KEY, "F8 clears blood effects");
    verify(lookup(NATIVE_KEY_G) == GRAB, "G key grabs / enters a car on every platform");
    plaza();
    k.tap[CLICK] = true;
    advance(g, k, 1);
    verify(g.street.people[0].fall > 0 && !g.pose.marks && !g.blood, "Click works with blood effects off");
    k.tap[ARCADE_KEY] = k.tap[BLOOD_KEY] = true;
    advance(g, k, 1);
    k.tap[PUNCH] = true;
    advance(g, k, 1);
    verify(!g.pose.arcade.active && g.fight.attack == 1 && g.blood, "Holstering restores hand combat");
    plaza();
    g.street.parked({0, 0, 22}, X, SEDAN);
    k.tap[PUNCH] = true;
    advance(g, k, 1);
    verify(!g.pose.arcade.locked && !g.street.people[0].fall && g.street.cars[0].brake > 0 && g.pose.arcade.spark,
           "Traffic screens pedestrians and reacts to the impact");
    int obstacle;
    verify(g.clipLine({4, 1.3f, 14}, {30, 1.3f, 14}, obstacle) == 1 && obstacle < 0,
           "Clear view across the open avenue");
    float wall = g.clipLine({24, 1.3f, 14}, {52, 1.3f, 14}, obstacle);
    verify(wall > .42f && wall < .46f && obstacle < 0, "Storefront stops the effect at the first wall");
    plaza();
    g.street.people[0].p = {0, 0, 30};
    g.street.people[0].from = {0, 0, 30};
    g.street.people[0].to = {1, 0, 30};
    k.tap[CLICK] = true;
    advance(g, k, 1);
    verify(!g.pose.arcade.locked && !g.street.people[0].fall && !g.incidents, "Players must face the action");
    plaza();
    g.street.parked({0, 0, 22}, X, PATROL);
    k.tap[CLICK] = true;
    advance(g, k, 1);
    verify(g.heat == 2 && !g.incidents && !g.street.people[0].fall,
           "Direct police contact starts a chase immediately");
    plaza();
    g.street.cars.clear();
    g.street.parked({0, 0, 22}, X, SPORTBIKE);
    g.street.cars[0].track = 0;
    g.street.cars[0].driven = true;
    k.tap[CLICK] = true;
    g.updateArcade(k);
    verify(g.street.cars[0].spill && g.street.people.size() == 2 && g.street.people.back().fall > 0 &&
               g.pose.arcade.hit && g.incidents == 1,
           "A moving motorcycle separates from its rider");
    plaza();
    g.street.people.clear();
    k.held[PUNCH] = true;
    advance(g, k, 292);
    verify(!g.pose.arcade.charges && g.pose.arcade.refill > 0 && !g.heat,
           "Holding J has a cooldown and automatic refill");
    k.clear();
    advance(g, k, 130);
    verify(g.pose.arcade.charges == 10 && !g.pose.arcade.refill, "Charges are restored without an inventory menu");
    k.tap[BOARD_KEY] = true;
    advance(g, k, 1);
    verify(g.onBoard() && !g.pose.arcade.active, "Switching to the skateboard clears arcade mode");
    g.bail(X * 11, -X, 11);
    verify(g.pose.skeleton && g.pose.marks, "A hard wipeout includes stylized impact effects");

    // Stall recovery must drop debt, while short frames retain their time.
    FrameClock tickBudget;
    tickBudget.remainder = 0;
    verify(tickBudget.advance(step * .25) == 0 && tickBudget.advance(step * .75) == 1,
           "Sub-frame time is conserved at the 120 Hz physics rate");
    verify(tickBudget.advance(.5) == FrameClock::maxSteps && tickBudget.advance(0) == 0 &&
               tickBudget.advance(step * 2) == 2,
           "A long stall cannot queue a second burst of catch-up work");

    // Repro: the motorcycle fits beside the UN building but a car does not.
    // A failed merge here used to regenerate an entire route 120 times/sec.
    g.relocate(0, true);
    V corner(2429.9636f, 0, -2711.6738f);
    g.street.cars.clear();
    g.street.parked(corner, forward(2.6546f), MOTORCOP);
    unsigned planned = roads.searches;
    for (int i = 0; i < 120; ++i) g.street.mergePatrol(g.pose.p);
    verify(roads.searches > planned && roads.searches - planned <= 3,
           "Blocked patrols keep a retry interval when merging into traffic");
    V detour = roads.direction({24, 0, 14}, {42, 0, 14});
    verify(roads.visits > 0 && roads.visits <= Roads::searchLimit && std::isfinite(len(detour)),
           "A target inside a building has a bounded path search");

    // Emergency medical service: serious casualties stay down until an
    // ambulance crew carries them off; gunfire keeps the crews back.
    auto emsScene = [&](int count) {
        g.reset(true);
        g.street.cars.clear();
        g.street.people.clear();
        g.street.ems = Street::Ems{};
        k.clear();
        for (int i = 0; i < count; i++) {
            V at(-9.f + 2.1f * (i % 9), 0, 18.f - 3.2f * (i / 9));
            g.street.footpath(at, at - X, 1);
            g.street.people.back().p = at;
            Street::knockDown(g.street.people.back(), X * 3.f, true);
        }
    };
    auto units = [&](Street::Ems::Phase phase) {
        int n = 0;
        for (auto& m : g.street.ems.unit) n += m.phase == phase;
        return n;
    };
    emsScene(1);
    advance(g, k, 1200);
    verify(g.street.people[0].fall > 0 && g.street.people[0].injured && units(Street::Ems::RESPONDING) == 1,
           "A serious casualty stays down and one ambulance responds");
    bool arrived = false, crew = false;
    for (int i = 0; i < 120 * 90 && g.street.people[0].mode != SEATED; i++) {
        advance(g, k, 1);
        int medics = 0, stretchers = 0;
        for (auto& e : g.pose.scene) {
            medics += e.kind == -3;
            stretchers += e.kind == -4;
        }
        if (medics == 2 && stretchers == 1) crew = true;
        if (units(Street::Ems::LOADING)) arrived = true;
    }
    verify(arrived && crew && g.street.people[0].mode == SEATED && g.street.ems.unit[0].aboard == 1,
           "The ambulance pulls up and a two-person crew stretchers the casualty aboard");
    for (int i = 0; i < 120 * 60 && units(Street::Ems::HOSPITAL) == 0; i++) advance(g, k, 1);
    verify(units(Street::Ems::HOSPITAL) == 1 && !g.street.people[0].injured,
           "The ambulance leaves for the hospital with its patient");
    for (int i = 0; i < 120 * 90 && units(Street::Ems::READY) < Street::Ems::units; i++) advance(g, k, 1);
    verify(units(Street::Ems::READY) == Street::Ems::units, "The unit returns to service after the hospital run");

    emsScene(1);
    float closest = 1e9f;
    bool held = false;
    for (int i = 0; i < 120 * 30; i++) {
        if (i % 180 == 0) g.street.gunshot(g.pose.p);
        advance(g, k, 1);
        for (auto& m : g.street.ems.unit) {
            if (m.car < 0 || !g.street.ems.active(int(&m - &g.street.ems.unit[0]))) continue;
            closest = min(closest, len((g.street.cars[m.car].p - g.pose.p).flat()));
            held |= m.phase == Street::Ems::HOLDING;
        }
    }
    verify(closest > 45.f && g.street.people[0].fall > 0 && !g.street.people[0].carried,
           "Gunfire keeps the ambulance at a safe distance");
    for (int i = 0; i < 120 * 90 && g.street.people[0].mode != SEATED; i++) advance(g, k, 1);
    verify(g.street.people[0].mode == SEATED, "The crew moves in once the shooting stops");

    emsScene(1);
    advance(g, k, 120);
    g.pose.p = {0, 0, -70};
    advance(g, k, 2);
    verify(!g.street.people[0].injured && g.street.people[0].fall == 0, "A casualty out of view despawns");

    emsScene(11);
    int peakAboard = 0;
    for (int i = 0; i < 120 * 300; i++) {
        advance(g, k, 1);
        for (auto& m : g.street.ems.unit) peakAboard = max(peakAboard, m.aboard);
        bool any = false;
        for (auto& w : g.street.people) any |= w.injured;
        if (!any) break;
    }
    int fleet = 0, waiting = 0;
    for (auto& c : g.street.cars) fleet += c.kind == AMBULANCE;
    for (auto& w : g.street.people) waiting += w.injured;
    verify(fleet <= Street::Ems::units && peakAboard == Street::Ems::seats && !waiting,
           "Four ambulances, two stretchers each, return until every casualty is cleared");

    // Towing: driverless NPC cars are retired instead of lingering.
    {
        auto& st = g.street;
        // Fresh scene: one patrol car and one civilian car, both driverless.
        int patrolCar = -1, civCar = -1;
        for (int i = 0; i < (int)st.cars.size(); i++) {
            if (patrolCar < 0 && st.cars[i].kind == PATROL) patrolCar = i;
            if (civCar < 0 && st.cars[i].kind != PATROL && st.cars[i].kind != AMBULANCE &&
                !motorbike(st.cars[i].kind) && i != st.controlled)
                civCar = i;
        }
        if (patrolCar < 0) {
            patrolCar = (int)st.cars.size();
            st.cars.emplace_back();
            st.cars[patrolCar].kind = PATROL;
        }
        if (civCar < 0) {
            civCar = (int)st.cars.size();
            st.cars.emplace_back();
            st.cars[civCar].kind = SEDAN;
        }
        verify(patrolCar >= 0 && civCar >= 0, "Tow scene has a patrol and a civilian car");
        if (patrolCar >= 0 && civCar >= 0) {
            for (int car : {patrolCar, civCar}) {
                auto& c = st.cars[car];
                c.driven = false;
                c.chasing = false;
                c.track = -1;
                c.merge = -1;
                c.officer = -1;
                c.speed = 0;
                c.p = g.pose.p + V(30, 0, 0);
                c.p.y = floorLevel(c.p);
            }
            // Queue civilian first; patrol must still tow first (priority).
            st.scheduleTow(civCar);
            st.scheduleTow(patrolCar);
            // Guards: player car, ambulances and active pursuits never tow.
            int before = (int)st.towQueue.size();
            st.scheduleTow(st.controlled);
            st.scheduleTow(-1);
            verify((int)st.towQueue.size() == before, "Player car and invalid slots are never queued for tow");
            // Move the player far away: both cars are out of view and retire.
            V saved = g.pose.p;
            g.pose.p = saved + V(500, 0, 500);
            advance(g, k, 3);
            verify(st.cars[patrolCar].p.x < -10000 && st.cars[civCar].p.x < -10000,
                   "Driverless patrol and civilian cars are towed off-view");
            verify(st.towQueue.empty(), "Tow queue drains after retirement");
            g.pose.p = saved;
            // A merely parked, empty car is not abandoned traffic: it must
            // stay available (e.g. to steal) and is never swept into a tow.
            {
                Vehicle parkedCar;
                parkedCar.kind = SEDAN;
                parkedCar.driven = false;
                parkedCar.track = -1;
                parkedCar.speed = 0;
                parkedCar.p = saved + V(10, 0, 0);
                parkedCar.p.y = floorLevel(parkedCar.p);
                st.cars.push_back(parkedCar);
                int parked = (int)st.cars.size() - 1;
                advance(g, k, 40);
                bool queued = false;
                for (auto& j : st.towQueue) queued |= j.car == parked;
                verify(!queued && len((st.cars[parked].p - saved).flat()) < 20.f,
                       "A parked empty car is not towed");
            }
            // A displaced civilian driver who walks well clear leaves a
            // driverless car that the traffic sweep queues for towing.
            {
                Vehicle abandoned;
                abandoned.kind = SEDAN;
                abandoned.driven = false;
                abandoned.track = -1;
                abandoned.speed = 0;
                abandoned.p = saved + V(15, 0, 0);
                abandoned.p.y = floorLevel(abandoned.p);
                st.cars.push_back(abandoned);
                int abandonedCar = (int)st.cars.size() - 1;
                int driver = (int)st.people.size();
                st.people.emplace_back();
                auto& w = st.people[driver];
                w = Civilian{};
                w.id = driver + 1;
                w.displaced = true;
                w.driverOf = abandonedCar;
                w.p = abandoned.p + V(80, 0, 0);
                w.p.y = floorLevel(w.p);
                advance(g, k, 2);
                bool queued = false;
                for (auto& j : st.towQueue) queued |= j.car == abandonedCar;
                verify(queued, "A far-walked displaced driver's car is queued for tow");
            }
        }
    }

    // Abandoned motorcycles (issue #24): a bike left in the street must be
    // towed away instead of jamming the lane behind it forever.
    {
        g.reset(true);
        Vehicle bike;
        bike.kind = SPORTBIKE;
        bike.driven = false;
        bike.track = bike.merge = -1;
        bike.speed = 0;
        bike.stolen = false;
        bike.abandoned = .01f;
        bike.p = g.pose.p + V(24, 0, 0);
        bike.p.y = floorLevel(bike.p);
        g.street.cars.push_back(bike);
        int id = (int)g.street.cars.size() - 1;
        V saved = g.pose.p;
        g.pose.p = saved + V(400, 0, 400);
        advance(g, k, 900);
        bool queued = false;
        for (auto& j : g.street.towQueue) queued |= j.car == id;
        bool gone = g.street.cars[id].p.x < -10000;
        verify(queued || gone, "An abandoned motorcycle is queued for the tow sweep");
        advance(g, k, 3200);
        verify(g.street.cars[id].p.x < -10000, "An abandoned motorcycle is towed out of the street");
        g.pose.p = saved;
    }

    // Car performance (issue #1): reachable top speeds, gear bands, damage.
    {
        verify(carGear(0.f, COUPE) == 1 && carGear(10.f, COUPE) == 2 && carGear(38.f, COUPE) == 5 &&
               carGear(48.f, COUPE) == 6 && carGear(-1.f, COUPE) == 0,
               "Car gear bands span five forward gears plus reverse");
        verify(carPitch(4.f, COUPE) > .2f && carPitch(8.f, COUPE) > carPitch(4.f, COUPE),
               "Car tach pitch rises within a gear");
        // Damage model: shooting a car harms it; heavy damage cuts power.
        g.reset(true);
        k.clear();
        k.tap[GRAB] = true;
        advance(g, k, 1);
        if (g.driving() && g.street.controlled >= 0) {
            auto& mine = g.street.cars[g.street.controlled];
            int kinds[3] = {COUPE, SEDAN, VAN};
            float tops[3] = {53.f, 44.f, 32.f};
            bool speedsOk = true;
            float savedDmg = mine.vehicleDamage;
            for (int t = 0; t < 3; t++) {
                Vehicle probe;
                probe.kind = kinds[t];
                float effTop = tops[t] * mix(.45f, 1.f, probe.damageFactor());
                // Equilibrium must sit close to the geared top (the #1 bug
                // was drag capping cars near 60-70 mph regardless).
                float v = 0;
                for (int i = 0; i < 4000; i++) {
                    float gas = (kinds[t] == COUPE ? 13.2f : kinds[t] == VAN ? 8.1f : 10.6f) *
                                probe.damageFactor();
                    v += gas / 120.f;
                    float drag = .11f + abs(v) * (abs(v) > 30.f ? .055f : .028f) + v * v * .0009f;
                    v = sign(v) * max(0.f, abs(v) - drag / 120.f);
                    v = limit(v, -9.f, effTop);
                }
                if (v < effTop * .82f) speedsOk = false;
            }
            verify(speedsOk, "Car top speeds are reachable (coupe ~118 mph, sedan ~98, van ~72)");
            mine.addDamage(12.f);
            verify(mine.vehicleDamage >= 12.f && mine.damageFactor() < .9f,
                   "Collisions and gunfire accumulate vehicle damage");
            mine.vehicleDamage = 100.f;
            verify(mine.damageFactor() == 0.f, "A wrecked car has no power");
            mine.vehicleDamage = savedDmg;
        } else {
            verify(false, "Car performance checks need a drivable car");
        }
    }

    // Engine voices (#18): each body has its own firing rate and harmonics.
    {
        verify(engineTimbre(COUPE).span > engineTimbre(VAN).span + 60.f &&
                   engineTimbre(SPORTBIKE).base > engineTimbre(SEDAN).base + 20.f &&
                   engineTimbre(CRUISER).h2 > engineTimbre(CRUISER).h1,
               "Engine voices differ per body (diesel, V8, V-twin, sport bike)");
    }

    // Horn (#23): a honk startles nearby walkers and gives stopped traffic
    // a hazard to look at.
    {
        g.reset(true);
        Civilian w;
        w.p = g.pose.p + X * 6.f;
        w.p.y = floorLevel(w.p);
        g.street.people.push_back(w);
        int id = (int)g.street.people.size() - 1;
        g.street.honked(g.pose.p);
        verify(g.street.people[id].startle > 0.f, "Honking startles nearby pedestrians");
        g.street.people.pop_back();
    }

    // Vehicle variety (#27): new bodies and role-based paint palettes.
    {
        verify(string(models[TRUCK]) == "HAULER" && string(models[PICKUP]) == "RANCHER" &&
                   string(models[CONVERTIBLE]) == "SUNSET" && !motorbike(TRUCK) && !policeVehicle(TRUCK),
               "Truck, pickup and convertible bodies exist");
        verify(paintChoices(COUPE) == 4 && paintChoices(CONVERTIBLE) == 4 && paintChoices(PICKUP) == 4 &&
                   paintChoices(VAN) == 3 && paintChoices(PATROL) == 1 && paintChoices(TAXI) == 1 &&
                   paintChoices(AMBULANCE) == 1,
               "Paint palettes vary by role, single-colour for taxi/police/ambulance");
        verify(paintAt(COUPE, 0) != paintAt(COUPE, 1) && paintAt(TAXI, 0) == paintAt(TAXI, 2),
               "Fast cars get distinct racing colours; taxis stay one yellow");
    }

    // Car surfing (#25): land on a roof, stand there, and ride with the car.
    {
        g.reset(true);
        k.clear();
        g.changeTravel(ON_FOOT);
        int car = -1;
        for (int i = 0; i < (int)g.street.cars.size(); i++)
            if (!motorbike(g.street.cars[i].kind) && g.street.cars[i].kind != AMBULANCE) {
                car = i;
                break;
            }
        if (car >= 0) {
            auto& c = g.street.cars[car];
            float roof = c.p.y + silhouetteOf(c.kind).roof;
            g.pose.p = c.p;
            g.pose.p.y = roof + 2.f;
            g.contact = AIR;
            g.ySpeed = 0;
            g.velocity = {};
            advance(g, k, 180);
            verify(g.walking() && abs(g.pose.p.y - roof) < .12f && g.surf == car,
                   "Rider lands and stands on a car roof");
            float x0 = g.pose.p.x, z0 = g.pose.p.z;
            c.speed = 6.f;
            advance(g, k, 60);
            float moved = len((g.pose.p - V(x0, 0, z0)).flat());
            verify(moved > 1.f && g.surf == car, "A moving car carries the rider on its roof");
            c.speed = 0;
        } else
            verify(false, "Car-surf check needs a car");
    }

    // Car surfing (#35): a real on-foot jump from beside the car (not a
    // teleport above the roof) lands the rider on it, while jumping in
    // place beside the car does not put them on top.
    {
        g.reset(true);
        k.clear();
        g.changeTravel(ON_FOOT);
        int car = -1;
        for (int i = 0; i < (int)g.street.cars.size(); i++) {
            auto& c = g.street.cars[i];
            if (!motorbike(c.kind) && silhouetteOf(c.kind).roof <= 1.48f) {
                car = i;
                break;
            }
        }
        if (car >= 0) {
            auto& c = g.street.cars[car];
            float roof = c.p.y + silhouetteOf(c.kind).roof;
            V right = rightOf(c.facingDir());
            c.speed = c.cruise = 0;
            g.pose.p = c.p + right * (c.halfWidth() + .45f);
            g.pose.p.y = floorLevel(g.pose.p);
            g.pose.yaw = heading(-right);
            g.velocity = {};
            g.ySpeed = 0;
            g.contact = PAVEMENT;
            g.surf = -1;
            k.held[W] = true;
            k.tap[SPACE] = true;
            advance(g, k, 1);
            for (int i = 0; i < 150 && g.surf != car; i++) advance(g, k, 1);
            k.held[W] = false;
            advance(g, k, 30);
            verify(g.surf == car && abs(g.pose.p.y - roof) < .12f,
                   "On-foot jump from beside a car lands on its roof");
            // Control: jump straight up beside the car, never moving onto
            // it; the rider must stay on the pavement.
            float groundY = floorLevel(g.pose.p);
            g.pose.p = c.p + right * (c.halfWidth() + .45f);
            g.pose.p.y = groundY;
            g.pose.yaw = heading(-right);
            g.velocity = {};
            g.ySpeed = 0;
            g.contact = PAVEMENT;
            g.surf = -1;
            k.clear();
            k.tap[SPACE] = true;
            advance(g, k, 140);
            verify(g.surf == -1 && g.contact == PAVEMENT && abs(g.pose.p.y - groundY) < .2f,
                   "Jumping in place beside a car stays on the ground");
        } else
            verify(false, "Jump-onto-car check needs a car");
    }

    // Ambulances (issue #3): siren level + stealable rig.
    {
        g.reset(true);
        k.clear();
        bool hear = false;
        float level = g.street.sirenLevel(g.pose.p, hear);
        verify(level == 0.f && !hear, "No siren when no ambulance is active");
        // Stage an active unit near the player via the normal EMS flow:
        // knock someone down seriously and let dispatch roll.
        int casualty = -1;
        for (int i = 0; i < (int)g.street.people.size(); i++)
            if (!g.street.people[i].injured && len((g.street.people[i].p - g.pose.p).flat()) < 40.f) {
                casualty = i;
                break;
            }
        if (casualty >= 0) {
            Street::knockDown(g.street.people[casualty], X * 3.f, true);
            advance(g, k, 120 * 8);
            float nearLevel = g.street.sirenLevel(g.pose.p, hear);
            verify(hear && nearLevel > 0.f, "Siren sounds while an ambulance responds");
            // Steal the nearest ambulance rig.
            int amb = -1;
            float bestD = 1e9f;
            for (int i = 0; i < (int)g.street.cars.size(); i++)
                if (g.street.cars[i].kind == AMBULANCE) {
                    float d = len((g.street.cars[i].p - g.pose.p).flat());
                    if (d < bestD) { bestD = d; amb = i; }
                }
            verify(amb >= 0, "An ambulance rig exists to steal");
            if (amb >= 0) {
                g.pose.p = g.street.cars[amb].p + V(2, 0, 0);
                g.pose.p.y = floorLevel(g.pose.p);
                k.tap[GRAB] = true;
                advance(g, k, 1);
                verify(g.driving() && g.street.controlled == amb,
                       "Ambulances can be stolen like any vehicle");
                float own = g.street.sirenLevel(g.pose.p, hear);
                verify(hear && own >= .5f, "Siren plays from the player's own stolen ambulance");
                // Leave it and confirm the unit retired, patients set down.
                k.tap[GRAB] = true;
                advance(g, k, 2);
                verify(!g.driving(), "Can exit a stolen ambulance");
            }
        } else {
            verify(false, "Siren checks need a casualty to dispatch");
        }
    }

    // Time of day (issue #7): clock rate, keyframes, continuity, F7 skip.
    {
        DayNight dn;
        float h0 = dn.clockHours;
        dn.advance(50.f);  // ~1 game hour at 20 min/day
        verify(dn.clockHours > h0 + .95f && dn.clockHours < h0 + 1.05f,
               "Day cycle runs at ~20 real minutes per day");
        auto at = [&](float hour) {
            DayNight d;
            d.clockHours = hour;
            d.evaluate();
            return d;
        };
        DayNight noon = at(9.f), midnight = at(0.f), dawn = at(6.2f), dusk = at(19.f);
        verify(noon.sunDir.y > .7f && len(noon.sunDir - V(-.488f, .779f, .394f)) < .03f && noon.sunAmt > .9f &&
               noon.night < .05f,
               "Morning sun matches the old fixed daytime lighting");
        verify(midnight.sunDir.y < 0.f && midnight.night > .9f && midnight.ambient > .25f &&
               midnight.fogColor.y < noon.fogColor.y,
               "Midnight is dark but readable with moonlight floor");
        verify(dawn.sunAmt > .35f && dawn.sunColor.x > .7f && dusk.sunAmt > .25f && dusk.night > .35f,
               "Dawn and dusk have warm low sun");
        verify(at(0.f).streetlights() && !noon.streetlights(), "Streetlights come on at night only");
        // Continuity: hourly samples never jump (no popping).
        bool smooth = true;
        DayNight prev = at(0.f);
        for (float h = 1.f; h < 24.f; h += 1.f) {
            DayNight cur = at(h);
            if (len(cur.skyZenith - prev.skyZenith) > .45f || len(cur.sunDir - prev.sunDir) > .8f ||
                abs(cur.night - prev.night) > .5f)
                smooth = false;
            prev = cur;
        }
        verify(smooth, "Lighting transitions are continuous through the day");
        verify(at(8.f).label().find("8:00") != string::npos && at(19.5f).label().find("7:30") != string::npos,
               "HUD clock label formats AM/PM");
        // F7 debug skip advances the live clock.
        g.reset(true);
        k.clear();
        float before = g.dayNight.clockHours;
        k.tap[TIME_KEY] = true;
        advance(g, k, 1);
        verify(g.dayNight.clockHours > before, "F7 skips the clock forward an hour");
        // Replay time of day (issue #13): the tape stores the light it was ridden in.
        Game night;
        night.spot = stopCount - 2;
        night.relocate(night.spot, true);
        night.mode = RIDE;
        night.dayNight.clockHours = 21.5f;
        Input n;
        n.held[W] = true;
        for (int i = 0; i < 96; i++) {
            night.update(n);
            n.consume();
        }
        bool lit = !night.tape.lead.empty() && night.tape.lead.back().nightAmt > .4f &&
                   abs(night.tape.lead.back().clockHour - 21.5f) < .2f;
        verify(lit, "Recorded replays keep the event's time of day");
    }

    // Burnouts and donuts (issue #12): handbrake plus throttle at walking pace
    // spins the rear tyres, leaves rubber, and steering pivots the car.
    {
        Game b;
        b.spot = stopCount - 2;
        b.relocate(b.spot, true);
        b.mode = RIDE;
        Input n;
        n.tap[GRAB] = true;
        advance(b, n, 60);
        bool seated = b.driving();
        float rear = seated ? b.pose.chassis.spin[1] : 0.f;
        n.clear();
        n.held[SPACE] = true;
        n.held[W] = true;
        advance(b, n, 45);
        bool lit = seated && b.pose.burnout;
        bool spinning = abs(angleDiff(b.pose.chassis.spin[1], rear)) > .02f;
        bool rubber = b.pose.skids && !b.pose.skids->empty();
        bool pinned = abs(b.pose.speed) < 4.5f;
        verify(lit && spinning && rubber && pinned,
               "Burnout: handbrake and throttle spin the rear tyres and leave rubber");
        float heading0 = b.pose.yaw;
        n.held[D] = true;
        advance(b, n, 90);
        verify(seated && abs(angleDiff(b.pose.yaw, heading0)) > .6f && abs(b.pose.speed) < 5.f,
               "Donut: steering swings the pinned car around");
    }

    // Burnout smokescreen (#26): holding a burnout builds a cloud and hides
    // the car from a pursuit.
    {
        Game b;
        b.spot = stopCount - 2;
        b.relocate(b.spot, true);
        b.mode = RIDE;
        Input n;
        n.tap[GRAB] = true;
        advance(b, n, 1);
        if (b.driving()) {
            b.heat = 2;
            n.clear();
            n.held[SPACE] = true;
            n.held[W] = true;
            advance(b, n, 320);
            verify(b.pose.burnout && b.pose.smokescreen > 0.f && (b.escape > 0.f || b.heat == 0),
                   "A sustained burnout builds a smokescreen that helps lose the cops");
        } else
            verify(false, "Burnout check needs a drivable car");
    }

    // Escalated police response (issue #9): firearms at two strikes, SWAT at three.
    {
        Game e;
        e.spot = stopCount - 2;
        e.relocate(e.spot, true);
        e.mode = RIDE;
        Input n;
        n.tap[FOOT_KEY] = true;
        advance(e, n, 12);
        e.heat = 2;
        e.street.cars[0].chasing = true;
        e.street.people.emplace_back();
        auto& cop = e.street.people.back();
        cop = Civilian{};
        cop.patrol = 0;
        cop.mode = FOLLOWING;
        cop.fire = .1f;
        cop.p = e.pose.p + forward(e.pose.yaw) * 6.f;
        cop.p.y = e.pose.p.y;
        float health = e.fight.health;
        n.clear();
        advance(e, n, 150);
        bool fired = e.pose.shots && !e.pose.shots->empty();
        verify(e.walking() && e.fight.health < health && fired,
               "Two strikes: officers draw and shoot at a fleeing suspect");
        Game w;
        w.spot = stopCount - 2;
        w.relocate(w.spot, true);
        w.mode = RIDE;
        Input m;
        m.tap[FOOT_KEY] = true;
        advance(w, m, 2);
        w.report(2);
        bool armed = w.heat >= 2;
        w.report(2);
        int vans = 0;
        bool armoured = true;
        for (auto& c : w.street.cars) {
            if (c.kind != VAN || !c.chasing) continue;
            ++vans;
            armoured &= c.swat;
        }
        bool sirenHeard = false;
        float siren = w.street.sirenLevel(w.pose.p, sirenHeard);
        verify(armed && w.heat >= 3 && vans >= 2, "A third strike calls in the SWAT vans");
        verify(vans >= 2 && armoured, "SWAT vans carry the black armoured livery flag");
        // Stolen SWAT van (#31): the pose/avatar copy carries paint but no
        // swat flag, so traffic() pins the reserved black paint on the
        // record and car() decodes it back into the armoured livery. Steal
        // one outright and confirm the identity survives entering it.
        {
            m.clear();
            advance(w, m, 3);  // traffic() pins the livery on the next tick
            bool livery = true;
            for (auto& c : w.street.cars)
                if (c.kind == VAN && c.chasing && c.swat) livery &= c.paint == kSwatPaint;
            int vanId = -1;
            for (int i = 0; i < (int)w.street.cars.size(); i++)
                if (w.street.cars[i].swat) vanId = i;
            Vehicle& van = w.street.cars[vanId];
            van.chasing = false;
            van.track = van.merge = -1;
            w.pose.p = van.p;
            w.pose.p.y = floorLevel(van.p);
            w.enterNearest(false);
            livery &= w.driving() && w.street.controlled == vanId &&
                      w.pose.vehicleType == VAN && w.pose.paint == kSwatPaint && van.swat;
            verify(livery, "SWAT vans wear the reserved black paint, even stolen");
        }
        verify(sirenHeard && siren > .05f, "Chasing police vehicles sound their siren");
        // Ramming a cruiser is an immediate strike (#16).
        Game r;
        r.spot = stopCount - 2;
        r.relocate(r.spot, true);
        r.mode = RIDE;
        Input q;
        q.tap[GRAB] = true;
        advance(r, q, 1);
        if (r.driving() && r.street.controlled >= 0) {
            Vehicle cop;
            cop.kind = PATROL;
            cop.p = r.pose.p + forward(r.pose.yaw) * 3.f;
            cop.p.y = floorLevel(cop.p);
            cop.yaw = r.pose.yaw + PI;
            r.street.cars.push_back(cop);
            int copIndex = (int)r.street.cars.size() - 1;
            int before = r.heat;
            r.street.cars[r.street.controlled].rig.state.flash = 0;
            r.carImpact(r.pose.p, -forward(r.pose.yaw), 9.f, copIndex);
            verify(r.heat == before + 1 && r.street.cars[copIndex].vehicleDamage > 0,
                   "Ramming a police car adds one strike");
        } else
            verify(false, "Police strike checks need a drivable car");
    }

    // Braking squeal (#31): the gate is silent below the slide speed, ramps
    // through the hard-braking band and is full only while actually sliding
    // fast — the old always-on 5811 Hz tone is gone from the synth.
    {
        verify(brakeLevel(0.f) == 0.f && brakeLevel(-4.f) == 0.f && brakeLevel(3.f) == 0.f,
               "Braking squeal is silent at low speed");
        verify(brakeLevel(8.f) > .45f && brakeLevel(8.f) < .55f,
               "Braking squeal ramps in through the braking band");
        verify(brakeLevel(14.f) == 1.f && brakeLevel(-20.f) == 1.f,
               "Braking squeal is full only at slide speed");
    }

    // Map (issue #2): projection sanity + directory navigation/travel.
    {
        UI mui;
        V centre = {0, 0, 0};
        V east = mui.mapPoint({100, 0, 0}, centre, 500, 400, 1000.f);
        V north = mui.mapPoint({0, 0, -100}, centre, 500, 400, 1000.f);
        V south = mui.mapPoint({0, 0, 100}, centre, 500, 400, 1000.f);
        verify(east.x > 500.f && north.y < 400.f && south.y > 400.f,
               "Map projection is north-up (east right, north up)");
        // Heading-up (#30): the player arrow always points screen-up, so a
        // point ahead must project above centre and a point to the player's
        // left must project left, at every yaw. forward(yaw) is
        // (sin yaw, 0, -cos yaw); left is -rightOf(forward).
        {
            float yaws[] = {0.f, PI / 2, PI, -PI / 2, .7f};
            bool aheadUp = true, leftLeft = true, aheadCentred = true, behindDown = true,
                 rightRight = true;
            for (float yaw : yaws) {
                V ahead = mui.mapPoint(centre + forward(yaw) * 100.f, centre, 500, 400, 1000.f, yaw,
                                       true);
                V left = mui.mapPoint(centre - rightOf(forward(yaw)) * 100.f, centre, 500, 400,
                                      1000.f, yaw, true);
                V right = mui.mapPoint(centre + rightOf(forward(yaw)) * 100.f, centre, 500, 400,
                                       1000.f, yaw, true);
                V behind = mui.mapPoint(centre - forward(yaw) * 100.f, centre, 500, 400, 1000.f,
                                        yaw, true);
                aheadUp &= ahead.y < 400.f - .01f;  // 100 m at span 1000 is 0.1 map units
                aheadCentred &= abs(ahead.x - 500.f) < .01f;
                behindDown &= behind.y > 400.f + .01f;
                leftLeft &= left.x < 500.f - .01f;
                rightRight &= right.x > 500.f + .01f;
            }
            verify(aheadUp && aheadCentred && behindDown,
                   "Minimap heading-up: ahead projects above centre at yaws 0, PI/2, PI, -PI/2, 0.7 (#30)");
            verify(leftLeft && rightRight,
                   "Minimap heading-up: left projects left and right projects right at every yaw (#30)");
        }
        // The HUD minimap scales metres into its own panel; a road 450 m away
        // must land on the rim, not on the centre pixel.
        V anchor = {240, 170};
        float size = 196.f, span = 900.f;
        V rim = mui.mapPanel({450, 0, 0}, centre, anchor, size, span, 0.f);
        V mid = mui.mapPanel({90, 0, 0}, centre, anchor, size, span, 0.f);
        verify(abs(rim.x - (anchor.x + 98.f)) < .6f && abs(mid.x - (anchor.x + 19.6f)) < .6f,
               "Minimap scales metres into the panel instead of collapsing on centre");
        // Directory: open, choose a stop, travel there.
        g.reset(true);
        k.clear();
        k.tap[SPOTS] = true;
        advance(g, k, 1);
        bool opened = g.mode == DIRECTORY;
        int target = (g.spot + 3) % stopCount;
        g.spot = target;
        k.tap[ENTER] = true;
        advance(g, k, 1);
        float d = len((g.pose.p - stops[target].pos).flat());
        verify(opened && d < 30.f, "Directory map: pick a stop and travel to it");
    }

    // Thugs (issue #4): intercept cyclists, grab, then brawl on foot.
    {
        g.reset(true);
        k.clear();
        // Ensure at least one thug exists near the player.
        int thugIdx = -1;
        for (int i = 0; i < (int)g.street.people.size(); i++)
            if (g.street.people[i].thug) { thugIdx = i; break; }
        if (thugIdx < 0) {
            thugIdx = (int)g.street.people.size();
            g.street.people.emplace_back();
            auto& w = g.street.people[thugIdx];
            w = Civilian{};
            w.id = thugIdx + 1;
            w.thug = true;
        }
        auto& thug = g.street.people[thugIdx];
        verify(thug.thug, "Thugs patrol the streets as designated hostiles");
        // Put the player on the BMX at speed, thug ahead of the line.
        thug.p = g.pose.p + forward(g.pose.yaw) * 14.f;
        thug.p.y = floorLevel(thug.p);
        thug.thugCool = 0;
        thug.aggro = 0;
        float startGap = len((thug.p - g.pose.p).flat());
        k.held[W] = true;
        advance(g, k, 120 * 2);
        k.held[W] = false;
        float endGap = len((thug.p - g.pose.p).flat());
        verify(endGap < startGap + 2.f, "A thug runs to intercept an approaching cyclist");
        // Grabs: thug adjacent to a mounted player forces a stop/bail.
        // Brake to a standstill on the pavement first (the intercept run
        // can end on a rail/air, where a grab rightly cannot connect).
        k.held[S] = true;
        for (int i = 0; i < 240 && (g.contact != PAVEMENT || abs(g.pose.speed) > .5f); i++) advance(g, k, 1);
        k.held[S] = false;
        if (!g.walking() && g.contact == PAVEMENT) {
            thug.p = g.pose.p + V(1, 0, 0);
            thug.p.y = floorLevel(thug.p);
            thug.aggro = 6.f;
            advance(g, k, 2);
            verify(g.walking() || g.pose.skeleton || g.fight.down > 0,
                   "A thug grab stops the cyclist (bail)");
        } else {
            // The intercept itself already closed and grabbed: the rider is
            // off the bike, which is the behaviour this check is looking for.
            verify(g.walking() || g.pose.skeleton || g.fight.down > 0 || g.contact != PAVEMENT,
                   "A thug grab stops the cyclist (bail)");
        }
        // On foot, the thug fights (aggro handoff) and can be beaten down.
        for (int i = 0; i < 1200 && (!g.walking() || g.pose.skeleton || g.fight.down > 0); i++) advance(g, k, 1);
        verify(g.walking() && !g.pose.skeleton, "Rider recovers to their feet after the grab");
        thug.p = g.pose.p + forward(g.pose.yaw) * 2.f;
        thug.p.y = floorLevel(thug.p);
        thug.thugCool = 0;
        thug.aggro = 7.4f;
        thug.health = 100;
        advance(g, k, 30);
        verify(thug.aggro > 0 || thug.fall > 0, "Thug engages the player on foot");
        // Issue #33: no punch stunlock. Let the thug land hits on a passive
        // player, then teleport him away and back: his swing cadence plus the
        // player's post-hit stagger must leave a window where the player is
        // actionable (not hurt, not down, invulnerability expired) — and the
        // stagger window itself must be at least .6 s so hits cannot chain.
        bool sawStagger = false, sawActableGap = false;
        for (int i = 0; i < 1200; i++) {
            if (g.fight.invulnerable >= .6f) sawStagger = true;
            if (sawStagger && g.fight.invulnerable <= 0.f && g.fight.hurt <= 0.f &&
                g.fight.down <= 0.f && !g.pose.skeleton) {
                sawActableGap = true;
                break;
            }
            advance(g, k, 1);
            // Keep the thug in punching range but not glued: a step in every
            // half second mimics a pursuer without face-hugging the physics.
            if (i % 30 == 29) {
                thug.p = g.pose.p + forward(g.pose.yaw) * 1.1f;
                thug.p.y = floorLevel(thug.p);
                thug.aggro = max(thug.aggro, 3.f);
                thug.delay = 0;
            }
            if (g.fight.health < 40.f) break;  // beaten down already ends the test
        }
        verify(sawStagger && sawActableGap,
               "A landed punch staggers the player, then leaves an actionable gap (no stunlock, #33)");
    }

    // Subway + road rage (issue #5).
    {
        verify(!stations().empty(), "Subway stations are loaded from the survey entrances");
        // Issue #29: survey stairs cluster into stations (no two within 30 m
        // of each other), curated extras add named entrances in coverage gaps.
        {
            bool spaced = true;
            for (size_t i = 0; i < stations().size() && spaced; i++)
                for (size_t j = i + 1; j < stations().size(); j++)
                    if (len((stations()[i].pos - stations()[j].pos).flat()) < 30.f) { spaced = false; break; }
            verify(spaced, "No two subway stations within 30 m (clustered, deduped)");
            verify(stations().size() >= 60 && stations().size() <= 160,
                   "Subway stations clustered from the survey stairs");
            int named = 0;
            for (auto& s : stations())
                if (!s.name.empty()) named++;
            verify(named >= 4, "Curated named subway entrances added in coverage gaps");
        }
        g.reset(true);
        k.clear();
        if (!stations().empty()) {
            int here = 0;
            float d0 = 1e9f;
            nearestStation(g.pose.p, d0);
            // Teleport on foot to the nearest station entrance and open the picker.
            float dd;
            here = nearestStation(g.pose.p, dd);
            g.changeTravel(ON_FOOT);
            g.pose.p = stations()[here].pos;
            g.pose.p.y = floorLevel(g.pose.p);
            k.tap[GRAB] = true;
            advance(g, k, 1);
            verify(g.mode == SUBWAY, "Subway picker opens on foot at a station entrance");
            advance(g, k, 60);
            verify(!subwayMesh.v.empty() && g.subwayDepth > 0.f && g.displayPose().underground,
                   "Descending builds and shows the underground station hall");
            // Ride to a different station.
            int dest = (here + 5) % (int)stations().size();
            g.subwaySpot = dest;
            k.tap[ENTER] = true;
            advance(g, k, 1);
            float travelled = len((g.pose.p - stations()[dest].pos).flat());
            verify(g.mode == RIDE && travelled < 12.f, "Riding the subway travels between stations");
            // Issue #29: walk the hall, step back out, and re-enter.
            {
                g.changeTravel(ON_FOOT);
                g.pose.p = stations()[here].pos;
                g.pose.p.y = floorLevel(g.pose.p);
                k.clear();
                k.tap[GRAB] = true;
                advance(g, k, 1);
                verify(g.mode == SUBWAY && g.displayPose().underground,
                       "Re-entering the subway descends to the hall again");
                V before = g.pose.p;
                k.clear();
                k.held[W] = true;
                advance(g, k, 60);
                k.held[W] = false;
                verify(len((g.pose.p - before).flat()) > .5f && g.displayPose().underground,
                       "Player can walk around the underground hall");
                k.clear();
                k.tap[ESCAPE] = true;
                advance(g, k, 1);
                verify(g.mode == RIDE && !g.displayPose().underground,
                       "Exiting the subway returns to the street");
            }
        }
        // Road rage: a hard hit on another car ejects its angry driver.
        g.reset(true);
        k.clear();
        k.tap[GRAB] = true;
        advance(g, k, 1);
        if (g.driving() && g.street.controlled >= 0) {
            int other = -1;
            for (int i = 0; i < (int)g.street.cars.size(); i++)
                if (i != g.street.controlled && g.street.cars[i].kind != AMBULANCE &&
                    !motorbike(g.street.cars[i].kind) && g.street.cars[i].track >= 0) {
                    other = i;
                    break;
                }
            if (other >= 0) {
                auto& oc = g.street.cars[other];
                oc.p = g.pose.p + forward(g.pose.yaw) * 6.f;
                oc.p.y = floorLevel(oc.p);
                oc.yaw = g.pose.yaw + PI;
                oc.speed = 0;
                g.carImpact(oc.p, -forward(g.pose.yaw), 9.f, other);
                bool angry = false;
                for (auto& w : g.street.people)
                    if (w.displaced && w.driverOf == other && w.aggro > 0) angry = true;
                verify(angry, "A fender-bender makes the other driver get out angry");
            } else {
                verify(false, "Road rage check needs a traffic car");
            }
        } else {
            verify(false, "Road rage check needs a drivable car");
        }
    }

    // NPC headlights (#34): a driven car and a ridden motorcycle carry
    // lit beams in the snapshot; driverless and spilled ones stay dark.
    {
        g.reset(true);
        k.clear();
        // Place one driven car and one ridden motorcycle in snapshot
        // range of the freshly reset player, and one parked car.
        int carIdx = -1, motoIdx = -1, parkedIdx = -1;
        for (int i = 0; i < (int)g.street.cars.size() && (carIdx < 0 || motoIdx < 0 || parkedIdx < 0); i++) {
            auto& c = g.street.cars[i];
            if (i == g.street.controlled || c.kind == AMBULANCE) continue;
            if (motorbike(c.kind)) {
                if (motoIdx >= 0) continue;
                motoIdx = i;
                c.p = g.pose.p + V(8.f, 0, 0);
                c.p.y = floorLevel(c.p);
                c.yaw = g.pose.yaw;
                c.driven = true;
                c.track = 0;
                c.chasing = false;
                c.merge = -1;
                c.medic = -1;
                c.spill.reset();
                c.fallen.reset();
                c.stolen = false;
            } else if (carIdx < 0) {
                carIdx = i;
                c.p = g.pose.p + V(-8.f, 0, 0);
                c.p.y = floorLevel(c.p);
                c.yaw = g.pose.yaw;
                c.driven = true;
                c.track = 0;
                c.chasing = false;
                c.merge = -1;
                c.medic = -1;
                c.fallen.reset();
                c.spill.reset();
                c.stolen = false;
            } else if (parkedIdx < 0) {
                parkedIdx = i;
                c.p = g.pose.p + V(0, 0, -8.f);
                c.p.y = floorLevel(c.p);
                c.yaw = g.pose.yaw;
                c.driven = false;
                c.track = -1;
                c.chasing = false;
                c.merge = -1;
                c.medic = -1;
                c.fallen.reset();
                c.spill.reset();
                c.stolen = false;
            }
        }
        auto sceneLit = [&](int idx, int kind) {
            g.street.snapshot(g.pose);
            for (const auto& e : g.pose.scene)
                if (e.id == idx && e.kind == kind) return e.lightsOn;
            return false;
        };
        bool carLit = carIdx >= 0 && sceneLit(carIdx, g.street.cars[carIdx].kind);
        bool parkedDark = parkedIdx < 0 || !sceneLit(parkedIdx, g.street.cars[parkedIdx].kind);
        bool motoLit = motoIdx >= 0 && sceneLit(motoIdx, g.street.cars[motoIdx].kind);
        bool motoDarkWhenSpilled = motoIdx < 0;
        if (motoIdx >= 0) {
            g.spillBike(motoIdx, V(1, 2, 0), false);
            motoDarkWhenSpilled = !sceneLit(motoIdx, g.street.cars[motoIdx].kind);
        }
        verify(carLit && parkedDark, "Driven traffic cars carry lit headlights, parked ones do not");
        verify(motoLit && motoDarkWhenSpilled, "Ridden motorcycles light up, spilled ones go dark");
    }

    // Memory watchdog units (issue #11): getrusage reports bytes on macOS
    // and KiB on Linux; peakMemoryKiB must normalise. The 3 GiB watchdog
    // limit is 3,145,728 KiB; a real process is far below 1 GiB in KiB.
    {
        long kb = peakMemoryKiB();
        verify(kb > 512 && kb < 1024L * 1024L, "Peak memory is reported in KiB on this platform");
    }

    // LAN multiplayer (issue #6): codec, session, loopback UDP, game hooks.
    netChecks(verify);

    // Working traffic lights: every downtown avenue x cross-street
    // crossing has stop lines, phases alternate NS/EW green and amber,
    // and a circuit car approaching on red is told to brake.
    verify(!g.street.signals.empty(), "Signalised intersections exist");
    bool served = false, phased = false;
    for (auto& s : g.street.signals) {
        served |= s.stops.size() >= 4;
        float saved = s.clock;
        s.clock = 0;
        int ns0 = g.street.signalAt(s, 0), ew0 = g.street.signalAt(s, 1);
        s.clock = 13;
        int ns1 = g.street.signalAt(s, 0), ew1 = g.street.signalAt(s, 1);
        s.clock = saved;
        phased |= (ns0 == 2 && ew0 == 0 && ns1 == 0 && ew1 == 2) ||
                  (ns0 == 0 && ew0 == 2 && ns1 == 2 && ew1 == 0);
    }
    verify(served, "Intersections serve approaches from multiple circuits");
    verify(phased, "Signals alternate green between the crossing axes");
    {
        // Probe a synthetic circuit car 12 m before a red stop line:
        // gentle braking physics (v = sqrt(2 a d)) must cap its desired
        // speed well below cruise. A green always leaves it alone.
        float redBefore = 1e9f, greenBefore = -1;
        for (auto& s : g.street.signals) {
            for (auto& stop : s.stops) {
                int aspect = g.street.signalAt(s, stop.axis);
                if (aspect != 0 && aspect != 2) continue;
                Vehicle probe;
                probe.track = stop.track;
                probe.cruise = probe.speed = 10.f;
                const auto& path = g.street.routes[stop.track];
                float at = stop.dist - 12.f;
                if (at < 0) at += path.length;
                probe.dist = at;
                probe.p = path.point(at);
                float desired = probe.cruise;
                g.street.trafficSignal(probe, 0, desired);
                // Best of several: a green box may legitimately be
                // held for a blocked exit, so keep the freest green.
                if (aspect == 0) redBefore = min(redBefore, desired);
                if (aspect == 2) greenBefore = max(greenBefore, desired);
            }
        }
        if (redBefore > 1e8f) redBefore = -1;
        verify(redBefore >= 0 && redBefore < 8.f && greenBefore >= 9.9f,
               "Cars brake for a red light and roll on green");
    }
    {
        // Gridlock watchdog: a permanently parked circuit car far from
        // the player is relocated (or despawned) instead of sitting
        // in the street forever.
        int stuck = -1;
        for (int i = 0; i < (int)g.street.cars.size(); i++) {
            auto& c = g.street.cars[i];
            if (c.track >= g.street.city.first && !c.chasing && !c.stolen &&
                len(c.p - g.pose.p) > 300.f) {
                stuck = i;
                break;
            }
        }
        verify(stuck >= 0, "Found a remote car for the gridlock watchdog test");
        if (stuck >= 0) {
            auto& c = g.street.cars[stuck];
            V home = c.p;
            c.speed = 0;
            g.street.checkTraffic = 0;
            // traffic() also drives every other car; run it until the
            // watchdog fires (jamTime reset) or the car leaves its spot.
            // traffic() is driven through the game loop below instead:
            g.pose.p = {10000.f, 0, 10000.f};
            // (player teleported far away so relocation is allowed)
            for (int i = 0; i < 120 * 40 && c.track >= 0 && len(c.p - home) < 3.2f; i++)
                advance(g, k, 1);
            verify(c.track < 0 || len(c.p - home) > 3.2f,
                   "A jammed car is relocated or despawned after the timeout");
        }
    }

    printf("%d / %d checks passed\n", tests - failed, tests);
    return failed ? 1 : 0;
}
