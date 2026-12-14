#include "art/bicycle.h"

#include "render/mesh.h"
#include "render/palette.h"
#include "render/text.h"

V crank(-.136f, .317f, 0);

namespace {

void wheelModel(V o, float rotation, int id, bool front, bool close) {
    const auto& s = bikes[id];
    V chrome = color(0xc6c9cc), rubber = color(0x14151c), rim = color(s.rim), side = color(s.tire);
    int seg = close ? 72 : 36;
    float thickness = id == 1 ? .031f : .038f;
    Frame spin(at(o) * rz(-rotation));
    ring({}, tireR - thickness, thickness, rubber, RUBBER, seg, close ? 14 : 8, 1.09f);
    ring({}, .214f, .0136f, rim, STEEL, seg, 6, 1.79f);
    ring({}, .203f, .0065f, id == 2 ? color(s.trim) : black, STEEL, seg, 5, 2.51f);
    for (int i : {-1, 1}) {
        ring(Z * (i * thickness * .83f), .235f, .008f, side, RUBBER, seg, 6, 1.27f);
        ring(Z * (i * thickness * .812f), .224f, .004f, id == 1 ? side : rim, STEEL, seg, 5);
        if (close) {
            for (int k = 0; k < 2; k++) {
                Frame tag(rz(k * PI + .46f) * at({0, .237f, thickness * 1.101f * i}) * ry(i < 0 ? PI : 0));
                label("C S B", {}, .085f, .014f, milk, DECAL, heavy);
                box({.043f, 0, 0}, {.016f, .011f, .001f}, color(s.enamel));
            }
        }
    }
    if (close)
        for (int i = 0; i < 66; i++) {
            Frame tread(rz(TAU * i / 66));
            for (int j : {-1, 1}) {
                Frame rib(at({0, tireR - .0018f, thickness * .28f * j}) * rx(.29f * j) * ry(.42f * j));
                box({}, {.010f, .0036f, thickness * .48f}, color(0x20222b), RUBBER);
            }
        }
    if (id == 2) {
        for (int k = 0; k < 5; k++) {
            Frame f(rz(TAU * k / 5));
            for (int i : {-1, 1}) {
                float s = i * .015f;
                quad({-.013f, .02f, s}, {.033f, .02f, s}, {-.006f, .21f, s}, {-.036f, .21f, s}, rim, STEEL, Z * i);
            }
            tube({.008f, .027f, 0}, {-.021f, .204f, 0}, .018f, rim, 7, STEEL);
        }
        tube(-Z * .024f, Z * .024f, .066f, rim, 15, STEEL);
    } else {
        int spokes = id == 0 ? 36 : 28;
        for (int k = 0; k < spokes; k++) {
            float a = TAU * k / spokes, j = (k % 2) * 2 - 1, b = a + (k % 4 >= 2 ? .68f : -.68f);
            V u(cosf(a), sinf(a)), v(cosf(b), sinf(b));
            tube(v * .029f + Z * (.033f * j), u * .204f + Z * (.005f * j), close ? .00173f : .00216f,
                 k % 6 ? chrome : iron, 4, STEEL, false);
            if (close) tube(u * .19f + Z * (.006f * j), u * .203f + Z * (.005f * j), .0031f, iron, 5);
        }
    }
    tube(-Z * .061f, Z * .061f, .022f, chrome, 10, STEEL);
    for (int i : {-1, 1}) {
        tube(Z * (i * .027f), Z * (i * .037f), .042f, id == 1 ? red : color(s.enamel), 14, STEEL);
        tube(Z * (i * .061f), Z * (i * .083f), .017f, chrome, 6, STEEL);
        if (id != 1) {
            V peg = Z * (i * (id == 0 ? .177f : .19f));
            tube(Z * (i * .078f), peg, .022f, id == 0 ? iron : chrome, 12, STEEL);
            tube(peg - Z * (i * .013f), peg + Z * (i * .001f), .0226f, color(s.trim), 12, STEEL);
            tube(peg, peg + Z * (i * .003f), .016f, black, 12);
        }
    }
    if (!front) tube(Z * .042f, Z * .053f, .047f, iron, 12, STEEL);
}

}  // namespace

void bicycle(const Pose& p, int id, bool close) {
    const auto& s = bikes[id];
    V enamel = color(s.enamel), accent = color(s.trim), chrome = color(0xc9cdd1), rubber = color(0x151522);
    V back(s.rear, tireR), front(.528f, tireR), top = headTube(id), bottom = top + V(.043f, -.137f);
    V seat(-.267f, id == 1 ? .652f : .601f), post = seat + V(-.055f, id == 1 ? .147f : .107f);
    wheelModel(back, p.wheel, id, false, close);
    for (int i : {-1, 1}) {
        V off = Z * i;
        tube(back + off * .058f, crank + off * .038f, .0135f, enamel, 9, STEEL);
        tube(back + off * .058f, seat + off * .015f, .012f, enamel, 9, STEEL);
        tube(back + off * .054f, back + off * .066f, .028f, enamel, 10, STEEL);
        tube(back + off * .059f, (back + off * .059f) * .77f + crank * .23f + off * .009f, .0142f, accent, 8);
        V pedal = pedalPos(p.pedal, i);
        V arm = crank + off * .09f, end = pedal - off * .071f;
        tube(arm, end, .018f, iron, 8, STEEL);
        tube(end, pedal, .012f, steel, 8, STEEL);
        box(pedal, {.098f, .025f, .103f}, rubber);
        box(pedal + off * .052f, {.074f, .017f, .006f}, accent);
        for (int k = -1; k <= 1; k++) box(pedal + X * (.033f * k), {.008f, .032f, .102f}, iron);
    }
    tube(crank - Z * .086f, crank + Z * .088f, .033f, chrome, 13, STEEL);
    {
        float g = id == 1 ? .108f : .085f;
        Frame chain(at(crank + Z * .069f) * rz(p.pedal));
        ring({}, g, .008f, iron, STEEL, 30, 5);
        ring({}, g * .78f, .007f, accent, STEEL, 28, 5);
        for (int i = 0; i < 6; i++) {
            Frame cog(rz(TAU * i / 6));
            box(Y * g * .46f, {.019f, g, .012f}, steel, STEEL);
        }
    }
    for (int i : {-1, 1})
        tube(back + V(0, i * .044f, .055f), crank + V(0, i * (id == 1 ? .111f : .086f), .069f), .0065f, iron, 6,
             STEEL);
    tube(crank, seat, .021f, enamel, 11, STEEL);
    tube(seat, post, .014f, chrome, 10, STEEL);
    tube(seat - Y * .014f, seat + Y * .011f, .025f, iron, 10, STEEL);
    tube(crank, bottom, .026f, enamel, 12, STEEL);
    tube(seat, top - Y * .043f, .021f, enamel, 12, STEEL);
    if (id == 2) tube(seat - Y * .068f, top - Y * .099f, .014f, enamel, 10, STEEL);
    tube(top, bottom, .034f, enamel, 12, STEEL);
    tube(top - Y * .043f, bottom + Y * .035f, .035f, accent, 11, STEEL);
    for (float a : {.12f, .19f, .78f, .835f, .88f})
        tube(mix(crank, bottom, a), mix(crank, bottom, a + .032f), .0267f, a > .8f ? accent : black, 10);
    for (int i : {-1, 1}) {
        Frame decal(at(mix(crank, bottom, .49f) + Z * i * .0268f) *
                    rz(heading({(bottom - crank).y, 0, -(bottom - crank).x})) * ry(i > 0 ? 0 : PI));
        label("CURBSIDE", {}, .26f, .031f, id == 1 ? black : milk, DECAL, heavy);
    }
    // Padded saddle, welded stays, stem and swept two-piece handlebars.
    tube(post + V(-.073f, .009f), post + V(.084f, .009f), .013f, steel, 8, STEEL);
    orb(post + V(-.047f, .039f), {.099f, .037f, .078f}, rubber, 13, 6, RUBBER);
    orb(post + V(.053f, .035f), {.093f, .026f, .04f}, rubber, 11, 5, RUBBER);
    orb(post + V(-.069f, .019f), {.081f, .017f, .067f}, accent, 11, 5);
    float turn = p.bar - p.steer;
    Frame steering(at(top) * rz(.22f) * ry(turn) * rz(-.22f) * at(-top));
    wheelModel(front, p.wheel, id, true, close);
    V stem = top + V(-.014f, .059f), clamp = stem + V(.067f, .014f);
    tube(bottom, stem, .023f, chrome, 10, STEEL);
    box(mix(stem, clamp, .5f), {.107f, .046f, .055f}, iron, STEEL);
    tube(clamp - Z * .089f, clamp + Z * .089f, .016f, chrome, 9, STEEL);
    V barCol = id == 1 ? iron : chrome;
    for (int i : {-1, 1}) {
        V off = Z * i, a = bottom + off * .053f - Y * .035f, b = front + off * .052f;
        V fork = id == 0 ? iron : enamel;
        taper(b, a, .012f, .02f, fork, 10, STEEL);
        tube(a, bottom, .02f, fork, 10, STEEL);
        tube(mix(a, b, .26f), mix(a, b, .41f), .019f, accent, 10);
        tube(clamp + off * .083f, top + V(.045f, .231f, .192f * i), .015f, barCol, 9, STEEL);
        tube(top + V(.045f, .231f, .192f * i), grip(id, i) - off * .084f, .015f, barCol, 9, STEEL);
        V g = grip(id, i);
        tube(g - off * .084f, g + off * .067f, .014f, barCol, 10, STEEL);
        tube(g - off * .063f, g + off * .065f, .0202f, rubber, 12, RUBBER);
        for (float u : {-.062f, .064f}) tube(g + off * u, g + off * (u + .007f), .023f, accent, 11);
        tube(g - off * .085f, g - off * .046f + X * .041f, .008f, chrome, 8, STEEL);
    }
    tube(top + V(.046f, .192f, -.168f), top + V(.046f, .192f, .168f), .01f, barCol, 9, STEEL);
    if (id == 1) tube(top + V(.046f, .192f, -.115f), top + V(.046f, .192f, .115f), .03f, enamel, 10);
    V start = grip(id, 1) - Z * .086f, prev = start;
    for (int i = 1; i <= 13; i++) {
        float t = i / 13.f;
        V q = mix(mix(start, top + V(.28f, -.147f, .133f), t),
                  mix(top + V(.28f, -.147f, .133f), bottom + Z * .035f, t), t);
        tube(prev, q, .004f, black, 5, PAINT, false);
        prev = q;
    }
}

V joint(V a, V b, float lenA, float lenB, V bend) {
    V d = unit(b - a), t = unit(bend - d * dot(bend, d));
    float l = max(.001f, len(b - a)), x = (lenA * lenA - lenB * lenB + l * l) / (2 * l);
    return a + d * x + t * sqrtf(max(.001f, lenA * lenA - x * x));
}

void board(const Pose& p) {
    Frame turn(at(Y * .085f) * rx(p.bar) * at(-Y * .085f));
    V grape = color(0x8743cc), wood = color(0xcf874f);
    for (int j = -12; j < 12; j++) {
        auto edge = [](int k, float side) {
            float u = k / 12.f, t = limit((abs(u) - .68f) / .32f);
            return V(.444f * u, .092f + .073f * t * t, side * .118f * sqrtf(1 - .885f * t * t));
        };
        V a = edge(j, -1), b = edge(j, 1), c = edge(j + 1, 1), d = edge(j + 1, -1), y = Y * .021f;
        quad(a, b, c, d, abs(j) == 6 ? mint : color(0x252435), RUBBER);
        quad(a - y, d - y, c - y, b - y, j % 4 ? grape : lemon);
        quad(a, d, d - y, a - y, wood);
        quad(b, c, c - y, b - y, wood);
        if (j == -12) quad(a, b, b - y, a - y, wood);
        if (j == 11) quad(c, d, d - y, c - y, wood);
    }
    for (int j : {-1, 1}) {
        V axle(.253f * j, .031f);
        box(axle + Y * .035f, {.079f, .024f, .087f}, iron);
        tube(axle - Z * .119f, axle + Z * .119f, .014f, steel, 8, STEEL);
        tube(axle, axle + Y * .044f, .019f, iron, 8);
        for (int k : {-1, 1}) {
            Frame spin(at(axle + Z * (k * .098f)) * rz(-p.wheel));
            tube(-Z * .022f, Z * .022f, .031f, milk, 13, RUBBER);
            tube(Z * (.021f * k), Z * (.027f * k), .016f, lemon, 9);
            for (int n : {-1, 1}) box({n * .027f, .063f, -.068f * k}, {.01f, .008f, .01f}, steel);
        }
    }
}

Basis steeringHead(int kind, float steer) {
    V crown(kind == CRUISER ? .365f : .425f, .91f);
    float rake = kind == CRUISER ? .536f : .45f;
    return at(crown) * rz(rake) * ry(-steer) * rz(-rake) * at(-crown);
}

Bones motorBones(const Pose& p) {
    int kind = p.vehicleType;
    bool sport = kind == SPORTBIKE;
    float tuck = limit(p.tuck), forwardWeight = limit(-p.pitch);
    V hip(-.214f - .043f * forwardWeight - .022f * tuck,
          (kind == CRUISER ? .837f : .907f) + .061f * forwardWeight);
    float angle = (sport ? .646f : .309f) + tuck * (sport ? .211f : .16f) + .052f * limit(p.pitch);
    V neck = hip + V(sinf(angle) * .497f, cosf(angle) * .497f, .031f * p.lean);
    Basis frame = axes(hip, neck - hip, Z);
    Bones s;
    for (int i : {-1, 1}) {
        int k = i > 0;
        V peg = motorPeg(kind, i);
        V hand = steeringHead(kind, p.steer).pos(motorGrip(kind, i)) + Y * .011f;
        V pelvis = hip + Z * (.109f * i), ankle = peg + V(-.026f, .088f, .011f * i);
        V shoulder = neck + frame.z * (i * .205f) - frame.y * .026f;
        s[HIP + k] = pelvis;
        s[SHOULDER + k] = shoulder;
        s[HAND + k] = hand;
        s[ELBOW + k] = joint(shoulder, hand, .317f, .299f, {-1, -.69f, .846f * i});
        s[FOOT + k] = ankle;
        s[TOE + k] = ankle + V(.155f, -.025f, .016f * i);
        s[KNEE + k] = joint(pelvis, ankle, .435f, .422f, {1, .08f, (sport ? .418f : .335f) * i});
    }
    s[BELLY] = mix(hip, neck, .45f) + frame.x * .074f;
    s[HEAD] = neck + V(.055f + sinf(angle) * .126f, .177f - .055f * tuck);
    for (auto& joint : s) joint.y += p.chassis.rise;
    return s;
}
