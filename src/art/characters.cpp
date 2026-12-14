#include "art/characters.h"

#include "art/bicycle.h"
#include "art/motorcycle.h"
#include "render/mesh.h"
#include "render/palette.h"
#include "render/text.h"
#include "vehicles/softbody.h"
#include "world/terrain.h"

Basis rideFrame(const Pose& p) {
    if (p.travel == MOTO) return motorFrame(p);
    float pivot = .72f, leanPivot = pivot * smooth(p.air * 2.f);
    return facing(p.p, forward(p.yaw)) * at(Y * pivot) * ry(-p.spin) * rz(p.pitch + p.flip) *
           at(Y * (leanPivot - pivot)) * rx(p.lean) * at(-Y * leanPivot);
}

Bones riderBones(const Pose& p, int id) {
    if (p.travel == MOTO) return motorBones(p);
    float t = p.tuck, a = cosf(2 * p.pedal);
    V pelvis(-.215f - .061f * t, .914f - .104f * t + .023f * a, .022f * sinf(p.pedal));
    V shoulder =
        pelvis + V(.225f + .145f * t, .456f - .135f * t + .026f * sinf(p.time * 2.2f) * .36f, -p.steer * .115f);
    bool walk = p.travel == ON_FOOT, skate = p.travel == SKATE;
    float gait = sinf(p.pedal), stride = limit(abs(p.speed) / 3.4f), run = limit((abs(p.speed) - 3) / 4);
    float push = skate && p.air < .02f && !p.grind ? stride * limit(1 - (abs(p.speed) - 6) * .38f) : 0;
    if (walk) {
        pelvis = V(0, .894f - .068f * run + .037f * abs(gait) * stride, .022f * gait * stride);
        const auto& b = p.combat;
        pelvis += V(.079f * (b.left + b.right) - .068f * b.kick, -.064f * b.stance - .028f * b.guard, 0);
        shoulder =
            pelvis + V(.062f + .126f * run + .09f * (b.left + b.right) - .22f * b.kick - .24f * b.reel,
                       .493f - .05f * run - .052f * b.stance - .022f * b.kick, -p.steer * .064f - .062f * b.kick);
    } else if (skate) {
        pelvis = V(-.044f, .907f - .19f * t - .044f * push, .019f);
        shoulder = pelvis + V(.13f + .113f * t, .469f - .084f * t, .081f);
    }
    V spine = unit(shoulder - pelvis), front = unit(cross(spine, Z)), across = unit(cross(front, spine));
    if (skate) {
        across = unit(across * .55f - front * .84f);
        front = unit(cross(spine, across));
    }
    if (walk) {
        const auto& b = p.combat;
        float twist = .277f * b.stance - .865f * b.right + .498f * b.left - .78f * b.kick;
        across = unit(across * cosf(twist) - front * sinf(twist));
        front = unit(cross(spine, across));
    }
    Bones sk;
    for (int i : {-1, 1}) {
        V hip = pelvis + across * (i * .107f), pedal = pedalPos(p.pedal, i);
        if (walk)
            pedal = {.388f * stride * gait * i,
                     .001f + max(0.f, -cosf(p.pedal) * i) * (.16f + .094f * run) * stride, i * .116f};
        if (walk) {
            const auto& b = p.combat;
            pedal = mix(pedal, V(-.178f * i, .004f, .177f * i), b.stance * (1 - .45f * stride));
            if (i == 1) pedal = mix(pedal, V(.845f, .842f, .013f), b.kick) + Y * (.284f * sinf(PI * b.kick));
        }
        if (skate) {
            float kick = abs(sinf(p.bar * .5f));
            pedal = {-.228f * i, .092f + kick * .164f, .013f * i};
            if (i == 1) pedal += V(.296f * gait, -.09f * max(0.f, cosf(p.pedal)), .195f) * push;
        }
        V ankle = pedal + V(-.047f, .093f, 0),
          knee = joint(hip, ankle, .431f, .419f, (skate ? front : X) + across * (i * .17f));
        V deltoid = shoulder + across * (.202f * i) - spine * .035f;
        float loose = powf(abs(sinf(p.bar * .5f)), .64f);
        V hand = barPoint(grip(id, i), -p.steer, id) + V(0, .018f, 0);
        hand += V(-.073f, .206f, i * .074f) * loose;
        if (walk)
            hand = deltoid + V(.093f - gait * i * stride * .371f, -.56f + run * .17f + abs(gait) * stride * .105f,
                               i * .067f);
        if (skate)
            hand = deltoid + across * (i * (.23f + .24f * t)) + front * (.22f + gait * .14f * push * i) -
                   Y * (.421f - t * .28f);
        if (walk) {
            auto& b = p.combat;
            float strike = i == 1 ? b.right : b.left;
            V raised =
                shoulder + V(.282f - .108f * b.guard, .083f + .104f * b.guard, i * (.181f - .072f * b.guard));
            raised += V(-.229f * b.kick, -.171f * b.kick, .21f * i * b.kick);
            V fist = deltoid + unit(V(.66f, .084f, -.124f * i)) * .609f;
            hand = mix(hand, mix(raised, fist, strike), b.stance);
            if (p.arcade.active && i == 1) {
                auto& a = p.arcade;
                float lift = .18f * limit(a.flash / .14f) - .56f * limit(a.refill * 3);
                V reach = (ry(-a.turn) * rz(lift)).x;
                V held = deltoid + unit(reach + V(0, -.12f, -.14f)) * (.592f - .33f * a.flash);
                hand = mix(held, hand, max(b.guard, b.kick));
            }
        }
        V elbow = joint(deltoid, hand, .315f, .302f, V(-.76f, -.53f - .71f * p.combat.stance, .71f * i));
        int k = i > 0;
        sk[HIP + k] = hip;
        sk[SHOULDER + k] = deltoid;
        sk[KNEE + k] = knee;
        sk[FOOT + k] = ankle;
        sk[ELBOW + k] = elbow;
        sk[HAND + k] = hand;
        Basis shoe = ry(skate ? -1.22f + (i == 1 ? push * .86f : 0.f) : 0) *
                     rz(walk && i == 1  ? p.combat.kick * .86f
                        : skate || walk ? 0
                                        : -.075f + i * .12f * cosf(p.pedal));
        sk[TOE + k] = ankle + shoe.x * .16f;
    }
    sk[HEAD] = shoulder + V(.065f, .177f);
    sk[BELLY] = mix(shoulder, pelvis, .55f) + front * .075f;
    return sk;
}

namespace {
int tintSlot = 0;
}

V playerColor(int slot) {
    static const uint32_t hues[] = {0x116b75, 0x2f9e6b, 0xd2493a, 0x3a6fd2, 0xe0a020,
                                    0x8e4fc4, 0xe06aa8, 0x4fc4c0, 0x9a7a4a};
    return color(hues[slot < 0 || slot > 8 ? 0 : slot]);
}

void riderTint(int slot) { tintSlot = slot; }

void rider(const Pose& p, int id) {
    V jeans = color(0x334357), denim = color(0x263246), jersey = playerColor(tintSlot), stripe = color(0xffbe32);
    V skin = color(0xb46c48), hair = color(0x2b1e22), shell = color(0x202335);

    Bones sk = p.skeleton ? *p.skeleton : riderBones(p, id);
    if (p.arcade.active && !p.skeleton && p.travel == ON_FOOT) {
        const auto& a = p.arcade;
        float pulse = limit(a.flash / .14f);
        Frame prop(at(sk[HAND + 1]) * ry(-a.turn) * rz(.34f * pulse * pulse));
        V teal = color(0x1f737d), gold = color(0xffbe32), midnight = color(0x181b2c);
        box({.008f, .013f, 0}, {.084f, .201f, .055f}, midnight, RUBBER);
        box({.011f, -.089f, 0}, {.087f, .024f, .061f}, gold, STEEL);
        box({.093f, .098f, 0}, {.305f, .075f, .069f}, midnight, STEEL);
        box({.086f, .129f, 0}, {.274f, .03f, .071f}, teal, ENAMEL);
        box({.214f, .132f, 0}, {.034f, .035f, .073f}, gold);
        for (int i : {-1, 1})
            for (int j = 0; j < 3; j++) box({-.025f + .02f * j, .097f, .035f * i}, {.008f, .029f, .004f}, teal);
        if (pulse > .61f) {
            float r = (pulse - .61f) * .32f;
            orb({.3f, .099f, 0}, {1.48f * r, r, r}, color(0xffdf72), 7, 4, SPARK);
            for (int j = 0; j < 5; j++) {
                Frame star(at({.3f, .099f, 0}) * rx(TAU * j / 5.f));
                tri({}, V(r * 1.52f, r * .38f), V(r * .75f, 2.1f * r), color(0xff8626), SPARK);
            }
        }
    }
    Basis trunk = torso(sk);
    V pelvis = trunk.o, spine = trunk.y, front = trunk.x, across = trunk.z;
    V shoulder = middle(sk, SHOULDER) + spine * .035f;

    {
        Frame hips(trunk);
        orb({}, {.131f, .116f, .184f}, denim, 12, 6, CLOTH);
    }
    for (int i : {-1, 1}) {
        int k = i > 0;
        V hip = sk[HIP + k], ankle = sk[FOOT + k], knee = sk[KNEE + k];
        taper(hip, knee, .099f, .085f, jeans, 10, CLOTH);
        taper(knee, ankle, .088f, .065f, denim, 10, CLOTH);
        orb(knee, {.088f, .094f, .089f}, jeans, 10, 6, CLOTH);
        tube(mix(knee, ankle, .79f), mix(knee, ankle, .951f), .074f, jeans, 10, CLOTH);
        tube(hip + across * i * .096f, knee + across * i * .085f, .004f, steel * .67f, 5);

        V ahead = unit(sk[TOE + k] - ankle);
        V up = unit((knee - ankle) - ahead * dot(knee - ankle, ahead));
        if (!p.skeleton) up = unit(Y - ahead * dot(Y, ahead));
        if (len(up) < .5f) up = spine;
        Frame shoe({ankle + ahead * .047f - up * .029f, ahead, up, unit(cross(ahead, up))});
        box({0, -.033f, 0}, {.242f, .043f, .118f}, milk);
        orb({.104f, -.023f, 0}, {.044f, .032f, .059f}, milk, 9, 6);
        orb({.016f, .005f, 0}, {.126f, .051f, .066f}, shell, 11, 6, RUBBER);
        box({-.071f, .012f, 0}, {.101f, .09f, .123f}, shell);
        for (int j = 0; j < 4; j++) box({j * .021f - .015f, .054f - j * .003f, 0}, {.01f, .009f, .073f}, milk);
        tube({-.082f, .024f, .063f * i}, {.04f, .005f, .063f * i}, .012f, stripe, 5);
    }
    {
        Frame body({pelvis, front, spine, across});
        // Wide vintage raglan jersey with sewn name and number on the back.
        auto section = [&](float y, float x, float z, float top, float x2, float z2, V c) {
            for (int i = 0; i < 12; i++) {
                float a = TAU * i / 12, b = TAU * (i + 1) / 12;
                auto q = [](float a, float y, float x, float z) { return V(cosf(a) * x, y, sinf(a) * z); };
                quad(q(a, y, x, z), q(a, top, x2, z2), q(b, top, x2, z2), q(b, y, x, z), c, CLOTH);
            }
        };
        section(.031f, .143f, .198f, .132f, .153f, .207f, milk);
        section(.085f, .154f, .209f, .108f, .156f, .212f, stripe);
        section(.132f, .153f, .207f, .467f, .138f, .239f, jersey);
        section(.467f, .138f, .239f, .539f, .094f, .199f, jersey);
        orb({0, .506f, 0}, {.111f, .072f, .216f}, jersey, 10, 5, CLOTH);
        orb({0, .533f, 0}, {.116f, .045f, .13f}, stripe, 11, 5, CLOTH);
        Frame back(at({-.153f, .306f, 0}) * rz(-.043f) * ry(-PI / 2));
        label("99", {0, -.017f, 0}, .238f, .185f, white, DECAL, {2.62f, 1, 0, 1.4f});
        label("NYC", {0, .119f, 0}, .177f, .053f, stripe);
    }

    tube(shoulder, sk[HEAD], .074f, skin, 10);
    for (int i : {-1, 1}) {
        int k = i > 0;
        V deltoid = sk[SHOULDER + k], hand = sk[HAND + k], elbow = sk[ELBOW + k];
        orb(deltoid, {.104f, .094f, .096f}, milk, 10, 6, CLOTH);
        taper(deltoid, mix(deltoid, elbow, .842f), .102f, .084f, milk, 10, CLOTH);
        tube(mix(deltoid, elbow, .6f), mix(deltoid, elbow, .71f), .095f, stripe, 10);
        tube(mix(deltoid, elbow, .75f), mix(deltoid, elbow, .86f), .09f, jersey, 10);
        orb(elbow, {.055f, .058f, .057f}, skin);
        taper(mix(deltoid, elbow, .82f), elbow, .063f, .055f, skin);
        taper(elbow, hand, .06f, .036f, skin);
        tube(mix(elbow, hand, .75f), mix(elbow, hand, .94f), .046f, black);
        orb(hand, {.064f, .05f, .061f}, shell, 10, 6, RUBBER);
        orb(hand + Y * .034f, {.035f, .019f, .047f}, stripe, 8, 4);
        tube(hand + X * .035f, hand + V(.035f, -.047f), .019f, black, 6);
    }

    {
        Basis skull = trunk;
        if (p.skeleton) {
            skull = axes(sk[HEAD], unit(sk[HEAD] - shoulder) + spine * .45f, across);
        } else
            skull = at(sk[HEAD]) * ry(-p.steer * .62f) * rz(-.055f - .09f * p.tuck - .19f * p.pitch);
        Frame head(skull);
        if (p.travel == MOTO || (p.skeleton && motorbike(p.vehicleType))) {
            motorArt::helmet(p.vehicleType, 2, true);
            return;
        }
        orb({0, 0, 0}, {.116f, .144f, .112f}, skin, 14, 9);
        orb({.037f, -.069f, 0}, {.084f, .083f, .086f}, skin, 12, 6);
        orb({.112f, -.021f, 0}, {.029f, .034f, .022f}, skin, 8, 5);
        orb({.117f, -.078f, 0}, {.008f, .009f, .04f}, hair, 8, 4);
        orb({-.06f, .002f, 0}, {.089f, .124f, .124f}, hair, 12, 6);
        for (int i : {-1, 1}) {
            orb({-.013f, -.014f, i * .107f}, {.028f, .046f, .019f}, skin, 8, 5);
            orb({.107f, .008f, i * .044f}, {.008f, .009f, .01f}, hair, 7, 4);
            tube({.103f, .029f, i * .029f}, {.088f, .034f, i * .067f}, .007f, hair, 6);
            tube({-.093f, .038f, i * .099f}, {.018f, -.079f, i * .092f}, .009f, black, 6);
            tube({.048f, .052f, i * .117f}, {.031f, -.12f, i * .071f}, .01f, black, 6);
            tube({.031f, -.12f, i * .071f}, {.043f, -.152f, 0}, .01f, black, 6);
        }
        Frame lid(at({-.013f, .031f, 0}) * rz(.186f));
        orb({-.008f, .059f, 0}, {.166f, .131f, .146f}, shell, 17, 9, STEEL);
        taper({0, -.003f, 0}, {0, .052f, 0}, .147f, .15f, shell, 16, STEEL);
        tube({0, .006f, 0}, {0, .023f, 0}, .151f, stripe, 18);
        orb({.117f, .031f, 0}, {.091f, .014f, .127f}, shell, 13, 5);
        for (int j : {-1, 1}) {
            orb({.006f, .177f, j * .054f}, {.052f, .01f, .015f}, black, 9, 4);
            orb({-.078f, .102f, j * .126f}, {.022f, .012f, .009f}, black, 8, 4);
            Frame emblem(at({.017f, .072f, .15f * j}) * ry(j == 1 ? 0 : PI));
            label("CS", {}, .101f, .046f, milk, DECAL, heavy);
        }
        Frame back(at({-.177f, .073f, 0}) * ry(-PI / 2));
        label("NY", {}, .089f, .045f, milk, DECAL, heavy);
    }
}

void drawDroppedRide(const Pose& p, int id) {
    if (p.loose) {
        const auto& loose = *p.loose;
        V loc = loose.frame.o;
        if (len(loc - p.p) < 73) {
            if (loose.gear == MOTO) {
                motorArt::debris(loose, loc, len(loc - p.p) < 18 ? 2 : 1);
                return;
            }
            float h = ground(loc);
            blob({loc.x, h + .016f, loc.z}, loose.gear == BMX ? .86f : .461f, loose.gear == BMX ? .58f : .193f);
            Frame frame(loose.frame);
            Pose prop;
            prop.wheel = loose.wheel;
            prop.pedal = loose.pedal;
            prop.steer = loose.steer;
            prop.bar = loose.bar;
            if (loose.gear == BMX)
                bicycle(prop, id, false);
            else
                board(prop);
        }
    }
}

void drawImpacts(const Pose& p, bool blood) {
    if (blood && p.marks)
        for (auto& mark : *p.marks) {
            float t = p.time - mark.time;
            if (t < 0 || t > 5 || len(mark.p - p.p) > 65) continue;
            V side = rightOf(mark.dir);
            float fade = smooth((5 - t) * 1.3f);
            for (int i = 0; i < 11; i++) {
                float angle = i * 2.4f;
                V fan = mark.dir * cosf(angle) + side * sinf(angle);
                if (t < .71f) {
                    V q = mark.p + (fan * (1.31f + .29f * (i % 3)) + mark.dir * 1.3f) * t +
                          Y * t * (.65f + .74f * (i % 4) - 9.f * t);
                    float s = (.028f + (i % 3) * .007f) * smooth((.71f - t) * 5);
                    if (q.y > mark.groundPoint.y) {
                        Frame drop(at(q) * rz(angle - t * 8));
                        box({}, {s * 1.9f, s, s}, color(i % 3 ? 0xb51f35 : 0xe73341), PAINT);
                    }
                }
                if (t > .33f && i < 7) {
                    V center = mark.groundPoint + fan * (.024f * i * i * .41f);
                    float s = (.145f - .017f * i) * fade * smooth((t - .33f) * 6);
                    // A single plane keeps nearby flecks on the same surface.
                    for (int k = 0; k < 7; k++) {
                        auto edge = [&](float a) {
                            return center + mark.dir * (cosf(a) * s * 1.32f) + side * (s * sinf(a));
                        };
                        tri(center, edge((k + 1) * TAU / 7), edge(k * TAU / 7), color(0x921e32), PAINT, Y);
                    }
                }
            }
        }
    // Rear-tyre rubber, with the smoke still coming off the fresh end.
    if (p.skids)
        for (auto& mark : *p.skids) {
            float t = p.time - mark.time;
            if (t < 0 || t > 9) continue;
            V side = rightOf(mark.dir) * (mark.width * .5f);
            V nose = mark.p + mark.dir * .21f, tail = mark.p - mark.dir * .21f;
            float fade = smooth((9 - t) * .8f);
            V shade = color(0x17171d) * fade;
            tri(nose + side, tail + side, tail - side, shade, PAINT, Y);
            tri(nose + side, tail - side, nose - side, shade, PAINT, Y);
            if (t < .8f) {
                float rise = smooth(1 - t / .8f);
                for (int i = 0; i < 2; i++) {
                    V c = mark.p + mark.dir * (.26f * i) + Y * (t * (1.7f + .6f * i) + .13f);
                    float s = (.17f + t * 1.15f) * (.6f + .4f * rise);
                    orb(c, {s, s * .82f, s}, mix(color(0x878d96), color(0xc6cad0), rise), 7, 4);
                }
            }
        }
    // A sustained burnout lays down a thick cloud behind the car (#26).
    if (p.smokescreen > 0) {
        V f = forward(p.yaw), r = rightOf(f);
        float t = p.time;
        for (int i = 0; i < 14; i++) {
            float phase = fmodf(t * (.23f + .017f * i) + i * .61f, 1.f);
            V base = p.p - f * (1.6f + 4.6f * phase) +
                     r * ((i % 5 - 2) * .62f + .4f * sinf(t * 1.7f + i));
            float s = (1.15f + 1.9f * phase) * p.smokescreen;
            V c = mix(color(0x8e949c), color(0xd8dce1), .35f + .5f * phase);
            orb(base + Y * (.55f + 2.1f * phase), {s, s * .78f, s}, c, 7, 4);
            if (i % 2 == 0) orb(base + Y * (.4f + 1.2f * phase), {s * .7f, s * .6f, s * .72f},
                               color(0xaeb4bb), 6, 3);
        }
    }
    // Tracers from officers' firearms, plus the muzzle flash that made them.
    if (p.shots)
        for (auto& s : *p.shots) {
            float t = p.time - s.time;
            if (t < 0 || t > .18f) continue;
            float fade = smooth((.18f - t) * 9.f);
            tube(s.from, mix(s.from, s.to, .55f), .011f, color(0xffd780) * fade, 4, SPARK);
            tube(mix(s.from, s.to, .55f), s.to, .007f, color(0xffe8ad) * fade, 4, SPARK);
            if (t < .07f) orb(s.from, V(.13f, .13f, .13f), color(0xfff1c2), 6, 4);
        }
    auto& a = p.arcade;
    if (a.flash > 0 && a.spark && !a.hit) {
        float t = .14f - a.flash;
        for (int i = 0; i < 7; i++) {
            V d = forward(i * 2.4f) + Y * (.4f + (i % 4) * .57f);
            tube(a.contact + d * t * 1.8f, a.contact + d * (t * 2.19f + .04f), .011f, color(0xffbd52), 4, SPARK);
        }
    }
}

void drawBike(const Pose& p, int id, bool showcase) {
    if (p.travel == MOTO && !p.skeleton) {
        V f = forward(p.yaw);
        motorArt::shadow(p.p.flat() + Y * ground(p.p), f, p.bar, p.pitch, false, p.time);
        Frame ride(motorFrame(p));
        motorArt::motorcycle(p, 2);
        rider(p, id);
        return;
    }
    float h = showcase ? p.p.y : ground(p.p);
    if (h > p.p.y + .28f) h = sidewalk(p.p) ? .105f : 0;
    if (p.grind < .1f) {
        Frame shade(facing(p.p.flat() + Y * (h + .017f), forward(p.yaw)));
        blob({}, p.skeleton ? .978f : p.travel == BMX ? .98f : .56f, p.skeleton ? .49f : .35f);
        if (p.travel == BMX && p.p.y - h < .12f) {
            blob({bikes[id].rear, .002f, 0}, .23f, .097f);
            blob({.528f, .002f, 0}, .23f, .097f);
        }
    }
    if (p.skeleton) {
        rider(p, id);
        return;
    }
    Frame local(rideFrame(p));
    if (p.travel == BMX) bicycle(p, id, showcase);
    if (p.travel == SKATE) board(p);
    if (!showcase) rider(p, id);
}

Bones pedestrianBones(int id, float stride, const CombatPose& action, float run, bool patrol) {
    Bones sk;
    float gait = action.stride, duck = action.flinch;
    float h = .991f - gait * abs(sinf(stride)) * .053f + (id % 3) * .009f - .082f * run - .206f * duck;
    for (int i : {-1, 1}) {
        // During stance, the foot moves back by exactly the distance the
        // pelvis has advanced. During swing, the lifted foot passes forward.
        float contact = mix(.5f, .356f, run);
        float t = fmodf(stride / TAU + 2.75f + (i > 0 ? .5f : 0), 1.f);
        float swing = limit((t - contact) / (1 - contact));
        float s = (t < contact ? 1 - 2 * t / contact : smooth(swing) * 2 - 1) * gait;
        float lift = sinf(PI * swing) * gait;
        V hip(0, h, i * .086f);
        V foot(mix(.321f, .427f, run) * s, .093f + lift * (.142f + .18f * run), .111f * i);
        foot = mix(foot, V(-.103f * i, .095f, .19f * i), duck);
        foot = mix(foot, V(-.216f * i, .095f, .159f * i), action.stance * .82f);
        V knee = joint(hip, foot, .471f, .455f, X);
        V shoulder(0, h + .473f, i * .207f), elbow = shoulder + V(-.154f * s, -.295f, i * .018f);
        V hand = elbow + V(.069f - .152f * s, -.261f, i * .012f);
        if (action.stance > 0) {
            V guard = shoulder + V(.272f, .026f, i * .015f);
            if (i > 0) guard += V(-.422f, .107f, .138f) * action.guard;
            hand = mix(guard, shoulder + V(.61f, .049f, -.135f), i > 0 ? action.right : 0);
            elbow = joint(shoulder, hand, .329f, .311f, V(-.56f, -.98f, .47f * i));
        }

        if (run > 0) {
            shoulder.x += .154f * run;
            hand = mix(hand, shoulder + V(.204f - s * .369f, -.281f - .127f * s, .061f * i), run);
            elbow = joint(shoulder, hand, .312f, .284f, V(-1, -.97f, i * .245f));
        }
        int style = patrol ? -1 : (id * 5 + id / 7) % 8;
        if (i > 0 && (style == 1 || style == 7) && action.stance == 0) {
            V carrying = shoulder + V(.044f - s * .161f, -.57f, .104f);
            hand = mix(hand, carrying, limit(.56f + duck + run * .34f));
            elbow = joint(shoulder, hand, .32f, .29f, V(-.75f, -.083f, i * .27f));
        } else if (duck > .001f) {
            // Hands cover the head for a beat before the turn and sprint.
            shoulder.x += .094f * duck;
            hand = mix(hand, shoulder + V(.199f, .137f, -.051f * i), duck);
            elbow = joint(shoulder, hand, .314f, .296f, V(.33f, -1.f, i * .72f));
        }
        int k = i > 0;
        sk[HIP + k] = hip;
        sk[SHOULDER + k] = shoulder;
        sk[KNEE + k] = knee;
        sk[FOOT + k] = foot;
        sk[TOE + k] = foot + X * .143f;
        sk[ELBOW + k] = elbow;
        sk[HAND + k] = hand;
    }
    sk[HEAD] = middle(sk, SHOULDER) + V(.018f + .064f * duck, .207f - .045f * duck, 0);
    sk[BELLY] = V(.075f + .069f * run, h + .22f, 0);
    return sk;
}

void pedestrian(const Extra& e, bool close) {
    if (e.helmet >= 0 && e.skeleton) {
        Pose rider;
        rider.vehicleType = e.helmet;
        rider.skeleton = e.skeleton;
        blob(e.p + Y * .016f, .952f, .43f);
        motorArt::npc(rider, close ? 1 : 0);
        return;
    }
    int id = e.id;
    bool police = e.kind == -2, medic = e.kind == -3, uniform = police || medic;
    int style = uniform ? -1 : (id * 5 + id / 7) % 8;
    V cream = color(0xffefd0), sun = color(0xffac24), accent = id % 2 ? sun : color(0xd33732);
    const auto& action = e.combat;
    unsigned coats[] = {0xc54133, 0xedb934, 0x334275, 0x99bad1, 0x334442, 0xc53e32, 0x71324e};
    unsigned skinTones[] = {0x955333, 0xe7aa77, 0xc37b4f, 0x7a4637};
    V c = color(coats[id % 7]), skin = color(skinTones[id % 4]), pants = id % 3 ? iron : color(0x5b6685);

    if (style == 1) c = id & 1 ? color(0x3b4751) : color(0x25314a);
    if (style == 4) c = color(0xe66919);
    if (police) {
        c = color(0x23417a);
        pants = color(0x18253c);
    }
    if (medic) {
        c = color(0xe8ebee);
        pants = color(0x1d2a44);
    }
    if (e.thug) {
        // Street thugs read at a glance: dark jacket, red bandana.
        c = color(0x23262e);
        pants = color(0x17181d);
    }
    {
        Frame shade(facing(e.p, forward(e.yaw)));
        blob(Y * .016f, e.skeleton ? .952f : .52f, .43f);
    }
    Bones sk = e.skeleton
                   ? *e.skeleton
                   : placed(pedestrianBones(id, e.wheel, action, e.run, police), humanFrame(e.p, e.yaw, action));
    Basis chest = torso(sk);
    for (int i : {-1, 1}) {
        int k = i > 0;
        V hip = sk[HIP + k], knee = sk[KNEE + k], foot = sk[FOOT + k];
        V shoulder = sk[SHOULDER + k], elbow = sk[ELBOW + k], hand = sk[HAND + k];
        taper(hip, knee, .095f, .078f, pants, 6, CLOTH);
        taper(knee, foot, .079f, .055f, pants, 6, CLOTH);

        {
            V shoes = uniform ? black : id % 2 ? milk : ink;
            V tip = unit(sk[TOE + k] - foot);
            V side = e.skeleton ? unit(cross(tip, knee - foot)) : rightOf(tip);
            Frame shoe({foot, tip, unit(cross(side, tip)), side});
            if (close) {
                orb(V(.046f, -.013f, 0), {.142f, .073f, .079f}, shoes, 10, 6);
                box(V(.044f, -.061f, 0), {.246f, .034f, .143f}, id % 2 ? black : steel);
                for (int j = 0; j < 3; j++)
                    box(V(.05f + .02f * j, .054f - .003f * j, 0), {.012f, .009f, .084f}, iron);

            } else
                box(V(.047f, -.019f, 0), {.268f, .116f, .139f}, shoes);
        }
        if (close) tube(mix(knee, foot, .843f), mix(knee, foot, .968f), .07f, pants * .81f, 7);
        if (close) orb(knee, {.086f, .089f, .086f}, pants, 8, 5);
        taper(shoulder, elbow, .082f, .064f, style == 0 ? cream : c, 6, CLOTH);
        taper(elbow, hand, .063f, .047f, style == 0 ? cream : (police || style == 1 || id % 2) ? c : skin, 6);
        if (close) {
            orb(shoulder, {.085f, .083f, .088f}, style == 0 ? cream : c, 9, 5, CLOTH);
            orb(elbow, {.067f, .064f, .065f}, style == 0 ? cream : c, 8, 5);
            tube(mix(shoulder, elbow, .346f), mix(shoulder, elbow, .473f), .081f, milk, 8);
            tube(mix(elbow, hand, .725f), mix(elbow, hand, .862f), .058f, id % 2 ? ink : milk, 8);
        }
        orb(hand, {.062f, .073f, .064f}, skin, 8, 5);
        if (!uniform && !e.skeleton && (style == 1 || style == 7) && i > 0 && action.stance == 0) {
            Frame bag(facing(hand, forward(e.yaw)));
            V leather = style == 1 ? color(0x633f2e) : lemon;
            box({0, -.236f, 0}, {.397f, .292f, .114f}, leather, CLOTH);
            for (float x : {-.069f, .069f}) tube({x, -.121f, 0}, {x, 0, 0}, .012f, ink, 5);
            box({0, 0, 0}, {.146f, .024f, .025f}, ink);
            box({0, -.151f, .056f}, {.391f, .017f, .023f}, leather * .8f);
        }
    }

    Frame trunk(chest);
    float h = 0;
    taper(Y * (h - .052f), Y * (h + .51f), .182f, .215f, c, 8, CLOTH);

    V head = sk[HEAD] - chest.o;
    V localHead(dot(head, chest.x), dot(head, chest.y), dot(head, chest.z));
    tube(Y * .47f, localHead, .086f, skin, 6);
    if (close) {
        tube(Y * .018f, Y * .063f, .19f, c * .58f, 10);
        tube(Y * .477f, Y * .516f, .22f, police ? ink : milk, 8);
        tube(Y * .507f, Y * .547f, .137f, c * .8f, 9);
        if (style != 0 && style != 1) tube({.192f, .071f, 0}, {.219f, .482f, 0}, .009f, steel, 5);
        if (police || style == 4) box({.179f, .363f, -.094f}, {.028f, .056f, .076f}, police ? lemon : milk);
    }
    if (medic) {
        // Navy duty belt, red shoulder flash and an EMS back panel.
        tube(Y * .006f, Y * .085f, .20f, color(0x1d2a44), 10);
        for (int side : {-1, 1}) box({0, .47f, .2f * side}, {.16f, .05f, .03f}, color(0xc8202a));
        Frame patch(at({-.228f, .346f, 0}) * ry(-PI / 2));
        label("EMS", {}, .2f, .09f, color(0xc8202a), DECAL, heavy);
    }
    if (police) {
        tube(Y * .006f, Y * .085f, .20f, ink, 10);
        box({.202f, .056f, 0}, {.034f, .06f, .09f}, steel);
        box({-.196f, .345f, 0}, {.053f, .135f, .325f}, ink);
        Frame patch(at({-.228f, .346f, 0}) * ry(-PI / 2));
        label("POLICE", {}, .291f, .066f, milk, DECAL, heavy);
    }
    if (!uniform && close) {
        // Accessories live in the same chest frame as the jacket, including
        // during a knockdown. Give each block a mix of local commuters.
        if (style == 0) {
            // Two-tone varsity jacket.
            tube(Y * .043f, Y * .058f, .193f, cream, 9);
            tube(Y * .074f, Y * .088f, .193f, cream, 9);
            for (int side : {-1, 1}) {
                Frame patch(at({.218f * side, .345f, 0}) * ry(PI * .5f * side));
                label(side > 0 ? "NY" : fmt("%02d", id % 99), {}, .177f, .098f, cream, DECAL, heavy);
            }
        } else if (style == 1) {
            // White shirt, lapels and a swinging tie.
            tri({.171f, .495f, -.126f}, {.171f, .495f, .126f}, {.208f, .199f, 0}, cream, CLOTH);
            V tie = id & 1 ? color(0xaf3131) : color(0x173363);
            box({.219f, .452f, 0}, {.029f, .034f, .047f}, tie, CLOTH);
            quad({.229f, .433f, .012f}, {.214f, .174f, .042f}, {.214f, .174f, -.042f}, {.229f, .433f, -.012f}, tie,
                 CLOTH);
            tri({.214f, .174f, .042f}, {.208f, .133f, .003f}, {.214f, .174f, -.042f}, tie, CLOTH);
        } else if (style == 2 || style == 5) {
            // School pack with canvas straps and a separate flap.
            V bag = style == 2 ? color(0x2e3843) : color(0x9d633a);
            box({-.243f, .289f, 0}, {.174f, .392f, .303f}, bag, CLOTH);
            box({-.34f, .187f, 0}, {.054f, .159f, .239f}, bag * .74f, CLOTH);
            box({-.339f, .383f, 0}, {.033f, .128f, .287f}, bag * .81f, CLOTH);
            box({-.358f, .377f, 0}, {.015f, .043f, .097f}, sun);
            for (int side : {-1, 1}) {
                V a(-.244f, .426f, .104f * side), b(.002f, .525f, .128f * side), d(.171f, .327f, .111f * side),
                    f(.121f, .134f, .122f * side);
                for (auto edge : {std::pair<V, V>{a, b}, {b, d}, {d, f}})
                    tube(edge.first, edge.second, .026f, bag, 5, CLOTH, false);
                box(d, {.046f, .061f, .048f}, iron, STEEL);
            }
        } else if (style == 3) {
            // Ribbed collar and a knit scarf.
            V scarf = accent;
            tube(Y * .482f, Y * .573f, .174f, scarf, 9, CLOTH);
            box({.177f, .351f, .078f}, {.063f, .322f, .088f}, scarf, CLOTH);
            for (float y : {.205f, .239f}) box({.209f, y, .078f}, {.009f, .018f, .089f}, cream);
        } else if (style == 4) {
            // Reflective bands over a work vest.
            for (float y : {.213f, .372f}) tube(Y * y, Y * (y + .041f), .193f + .064f * y, lemon, 10);
        } else if (style == 6) {
            // Crossbody courier satchel.
            V bag = color(0x453935);
            box({-.193f, .128f, -.126f}, {.144f, .265f, .326f}, bag, CLOTH);
            box({-.269f, .184f, -.126f}, {.024f, .134f, .341f}, bag * 1.25f, CLOTH);
            box({-.291f, .128f, -.126f}, {.034f, .04f, .069f}, steel);
            V q(.122f, .473f, .15f);
            for (V r :
                 {V(.214f, .323f, 0), V(.152f, .229f, -.129f), V(.042f, .119f, -.23f), V(-.142f, .123f, -.22f)}) {
                tube(q, r, .021f, bag, 5);
                q = r;
            }
        }
    }
    Frame headFrame(at(localHead) * ry(action.glance) * rz(-action.flinch * .31f) * at(-Y * .68f));
    orb({.018f, h + .68f, 0}, {.122f, .151f, .119f}, skin, 8, 5);
    orb({-.008f, h + .758f, 0}, {.137f, .108f, .128f}, id % 3 ? black : c, 8, 5);
    if (close) {
        V hair = color(0x251d24);
        for (int side : {-1, 1}) {
            orb({.122f, h + .691f, .046f * side}, {.016f, .013f, .011f}, ink, 7, 4);
            tube({.126f, h + .71f, .024f * side}, {.12f, h + .716f, .073f * side}, .008f, hair, 6);
            orb({-.006f, h + .667f, .109f * side}, {.029f, .043f, .024f}, skin, 8, 5);
        }
        orb({.136f, h + .656f, 0}, {.025f, .028f, .019f}, skin * .95f, 8, 4);
        tube({.125f, h + .622f, -.025f}, {.125f, h + .622f, .025f}, .005f, hair, 5);
        if (!uniform && style == 2) {
            // Portable cassette headphones.
            for (int i : {-1, 1}) {
                tube({0, .686f, .111f * i}, {0, .686f, .153f * i}, .062f, black, 7);
                tube({0, .686f, .149f * i}, {0, .686f, .167f * i}, .044f, sun, 7);
                tube({0, .702f, .152f * i}, {0, .846f, .096f * i}, .013f, ink, 5);
            }
            tube({0, .846f, -.096f}, {0, .846f, .096f}, .013f, ink, 5);
        }
        if (!uniform && (style == 1 || style == 6)) {
            for (int i : {-1, 1}) box({.122f, .689f, .057f * i}, {.021f, .055f, .093f}, ink, GLASS);
            box({.128f, .699f, 0}, {.02f, .016f, .058f}, ink);
        }
        if (police || (!medic && id % 3 == 1)) {
            tube({0, h + .739f, 0}, {0, h + .799f, 0}, .138f, color(0x283650), 12, CLOTH);
            box({.124f, h + .744f, 0}, {.172f, .019f, .21f}, color(0x263348));
            box({.139f, h + .771f, 0}, {.008f, .036f, .036f}, police ? lemon : milk);
        }
    }

    if (!uniform && id % 3 == 0) box({.117f, h + .745f, 0}, {.19f, .023f, .222f}, c);
    if (!uniform && id % 3 == 1) orb({-.074f, h + .659f, 0}, {.099f, .174f, .119f}, black, 8, 5);
}
