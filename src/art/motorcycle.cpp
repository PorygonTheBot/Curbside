#include "art/motorcycle.h"

#include <array>
#include <initializer_list>

#include "art/bicycle.h"
#include "render/mesh.h"
#include "render/palette.h"
#include "render/text.h"
#include "vehicles/car_model.h"
#include "vehicles/softbody.h"
#include "world/metro.h"
#include "world/terrain.h"

namespace motorArt {

namespace {

V paint(int kind) {
    return kind == MOTORCOP ? white : kind == SPORTBIKE ? scarlet : violet;
}

V stripe(int kind) {
    return kind == MOTORCOP ? patrolBlue : kind == SPORTBIKE ? lemon : mint;
}

void shell(std::initializer_list<Section> slices, V pigment, int mat = ENAMEL, V trim = {}) {
    auto crossSection = [](Section s) {
        float h = s.hi - s.lo, x = s.x, z = s.w;
        return std::array<V, 8>{V(x, s.lo, -.60f * z),     V(x, s.lo, .60f * z),     V(x, s.lo + .26f * h, z),
                                V(x, s.lo + .68f * h, z),  V(x, s.hi, .62f * z),     V(x, s.hi, -.62f * z),
                                V(x, s.lo + .68f * h, -z), V(x, s.lo + .26f * h, -z)};
    };
    auto a = crossSection(*slices.begin());
    for (int i = 1; i < 7; ++i) tri(a[0], a[i], a[i + 1], pigment, mat, -X);
    for (auto it = slices.begin() + 1; it != slices.end(); ++it) {
        auto b = crossSection(*it);
        for (int i = 0; i < 8; ++i) {
            int j = (i + 1) % 8;
            V c = (i == 2 || i == 6) && dot(trim, trim) > .001f ? trim : pigment;
            quad(a[i], b[i], b[j], a[j], c, mat);
        }
        a = b;
    }
    for (int i = 1; i < 7; ++i) tri(a[0], a[i + 1], a[i], pigment, mat, X);
}

void fender(float a, float b, float w, V enamel, int segments) {
    auto point = [&](float angle, float side) {
        return V(cosf(angle), sinf(angle)) * (.36f - side * side * .039f) + Z * (w * side);
    };
    for (int j = 0; j < segments; j++) {
        float u = mix(a, b, j / float(segments)), v = mix(a, b, (j + 1) / float(segments));
        for (int i = -2; i < 2; i++) {
            float q = i * .5f, r = q + .5f;
            quad(point(u, q), point(v, q), point(v, r), point(u, r), enamel, ENAMEL);
        }
    }
}

void makeWheel(int kind, bool front, int detail) {
    bool sport = kind == SPORTBIKE, wire = kind == CRUISER, near = detail == 2;
    V rim = sport ? graphite : nickel, accent = wire ? mint : sport ? lemon : patrolBlue;
    int sides = near ? 42 : detail ? 21 : 10;
    float width = front ? .064f : .093f;
    ring({}, motoRadius - .056f, .056f, tireBlack, RUBBER, sides, near ? 10 : detail ? 7 : 5, width / .056f);
    ring({}, .211f, .017f, rim, STEEL, sides, 5, width * 2.63f / .056f);
    tube(-Z * .079f, Z * .079f, .048f, alloy, near ? 16 : 7, STEEL);
    if (near) {
        for (int j = 0; j < 31; ++j) {
            Frame arc(rz(j * (TAU / 31)));
            for (int i : {-1, 1}) {
                V a(.009f, .3184f, .071f * width * i), b(-.019f, .312f, .487f * width * i),
                    c(-.027f, .296f, .787f * width * i);
                strip(a, b, X * .004f, graphite, RUBBER);
                strip(b, c, X * .004f, graphite, RUBBER);
            }
        }
    }
    int count = wire && detail ? (near ? 34 : 18) : sport ? 3 : 5;
    for (int i = 0; i < count; ++i) {
        Frame spoke(rz(i * TAU / count));
        if (wire && detail) {
            tube({.026f, .026f, .034f * (i % 2 ? 1 : -1)}, {-.047f, .202f, 0}, .0038f, nickel, 4, STEEL, false);
        } else {
            taper({0, .023f, 0}, {-.037f, .202f, 0}, sport ? .038f : .024f, .018f, rim, 6, STEEL, false, false);
            if (sport && detail) tube({-.019f, .102f, 0}, {.049f, .206f, 0}, .013f, rim, 5, STEEL, false);
        }
    }
    if (!detail) return;
    for (int i : {-1, 1}) {
        V side = Z * i;
        ring(side * (width * .77f), .214f, .0056f, accent, PAINT, sides, 4);
        if (!front && i < 0) {
            ring(side * .102f, .093f, .014f, alloy, STEEL, sides, 5);
            for (int j = 0; j < 5; ++j) {
                Frame f(rz(TAU * j / 5));
                box({0, .058f, -.102f}, {.018f, .074f, .012f}, steel, STEEL);
            }
            continue;
        }
        if (i < 0 && !sport) continue;
        // Floating steel rotors, six mounts and a ring of drilled ports.
        float disc = front ? .141f : .106f;
        float z = i * (front ? .066f : .097f);
        V center = Z * z;
        ring(center, disc - .018f, .021f, steel, STEEL, sides, 6, .22f);
        ring(center, disc - .039f, .008f, alloy, STEEL, sides, 4, .5f);
        for (int j = 0; j < 6; ++j) {
            Frame f(rz(TAU * j / 6));
            tube({.021f, .018f, z}, {0, disc - .023f, z}, .014f, alloy, 5, STEEL, false);
            if (near) {
                tube({0, disc - .043f, z}, {0, disc - .043f, z + .01f * i}, .007f, brass, 6);
                for (int k = 0; k < 3; k++) {
                    Frame hole(rz(k * .349f));
                    face({0, disc - .016f + .005f * (k % 2), z + .005f * i}, X * .004f, Y * .004f, tireBlack);
                }
            }
        }
    }
}

void wheel(int kind, bool front, int detail, float spin) {
    static VehiclePart wheels[3][2][3];
    Frame axle(rz(-spin));
    instance(wheels[kind - SPORTBIKE][front][detail], [&] { makeWheel(kind, front, detail); });
}

void makeBody(int kind, int detail) {
    bool sport = kind == SPORTBIKE, cop = kind == MOTORCOP, custom = kind == CRUISER, near = detail == 2;
    V enamel = paint(kind), trim = stripe(kind), pipe = sport ? alloy : nickel, rubber = color(0x1b1c26);
    // Box-beam perimeter frame, plastic undertray and two-piece saddle.
    shell({{-.88f, .722f, .819f, .144f},
           {-.45f, .616f, .752f, .17f},
           {-.12f, .525f, .742f, .153f},
           {.38f, .581f, .835f, .175f}},
          graphite, STEEL);
    shell({{-.932f, .799f, .881f, .109f},
           {-.742f, .73f, .889f, .168f},
           {-.472f, .642f, .796f, .166f},
           {-.164f, .587f, .732f, .147f}},
          enamel, ENAMEL, trim);
    shell({{-.791f, .868f, .902f, .127f},
           {-.539f, .792f, .88f, .174f},
           {-.419f, .704f, .807f, .159f},
           {-.303f, .698f, custom ? .745f : .796f, .154f},
           {-.071f, .698f, custom ? .752f : .801f, .108f}},
          rubber, RUBBER);
    shell({{-.127f, .681f, .769f, .109f},
           {.046f, .686f, .919f, .18f},
           {.231f, .696f, .961f, .198f},
           {.42f, .717f, .864f, .152f}},
          enamel, ENAMEL, trim);
    box({.022f, .452f, 0}, {.404f, .427f, .348f}, iron, STEEL);
    tube({-.035f, .376f, -.194f}, {-.035f, .376f, .194f}, .142f, graphite, detail ? 13 : 7, STEEL);
    if (detail) {
        Frame cap(at({.21f, .957f, 0}) * rz(.191f));
        tube({}, Y * .013f, .056f, nickel, 13, STEEL);
        tube(Y * .013f, Y * .015f, .044f, graphite, 13, STEEL);
        box({0, .017f, 0}, {.036f, .006f, .024f}, steel, STEEL);
    }
    for (int i : {-1, 1}) {
        V side = Z * i;
        tube({-.162f, .462f, .123f * i}, {.398f, .821f, .158f * i}, .04f, pipe, detail ? 8 : 5, STEEL);
        tube({-.494f, .735f, .123f * i}, {-.117f, .384f, .123f * i}, .024f, iron, detail ? 8 : 5, STEEL);
        if (!detail) continue;
        V peg = motorPeg(kind, i);
        tube(peg - side * .097f, peg + side * .05f, .018f, nickel, 8, STEEL);
        tube(peg - side * .038f, peg + side * .056f, .022f, rubber, 8, RUBBER);
        tube({-.266f, .641f, .142f * i}, {-.474f, .453f, .191f * i}, .016f, pipe, 7, STEEL);
        tube({-.478f, .453f, .158f * i}, {-.479f, .453f, .251f * i}, .014f, alloy, 7, STEEL);
        // Exposed exhaust headers curve underneath the crankcase.
        V pipeStart(.206f, .57f, i * .135f), elbow(.299f, .418f, i * .131f), b(.20f, .188f, .143f * i);
        tube(pipeStart, elbow, .032f, pipe, 8, STEEL);
        tube(elbow, b, .032f, pipe, 8, STEEL);
        tube(b, {-.266f, .184f, .193f * i}, .032f, pipe, 8, STEEL);
        if (near) {
            V hub(-.035f, .376f, .194f * i);
            tube(hub, hub + side * .013f, .104f, sport ? brass : alloy, 14, STEEL);
            tube(hub + side * .013f, hub + side * .022f, .071f, graphite, 14, STEEL);
            for (int j = 0; j < 7; j++) {
                V lug = hub + V(cosf(j * TAU / 7), sinf(j * TAU / 7)) * .121f;
                tube(lug, lug + side * .009f, .008f, steel, 6, STEEL);
            }
        }
    }
    if (sport || cop) {
        // The nose clears the turning front tire. The lower panels split
        // around the engine, tapering to the belly pan behind the headers.
        shell({{.164f, .157f, .317f, .215f},
               {.301f, .164f, .495f, .226f},
               {.397f, .328f, .766f, .249f},
               {.473f, .656f, .873f, .246f}},
              enamel, ENAMEL, sport ? white : trim);
        shell({{-.266f, .207f, .253f, .115f},
               {-.07f, .143f, .248f, .226f},
               {.169f, .148f, .283f, .226f},
               {.32f, .164f, .345f, .207f}},
              sport ? white : patrolBlue, ENAMEL, graphite);
        shell({{.349f, .652f, .826f, .192f},
               {.482f, .687f, .995f, .241f},
               {.666f, .739f, 1.042f, .275f},
               {.888f, .793f, .959f, .213f},
               {.937f, .852f, .924f, .152f}},
              enamel, ENAMEL, sport ? white : patrolBlue);
        shell({{.506f, .985f, cop ? 1.265f : 1.137f, .162f},
               {.63f, 1.01f, cop ? 1.185f : 1.114f, .201f},
               {.867f, .949f, .982f, .17f}},
              color(0x13233d), AUTO_GLASS);
        for (int i : {-1, 1}) {
            V lamp(.881f, .895f, .117f * i);
            orb(lamp, {.066f, .057f, .104f}, ink, detail ? 10 : 6, 5);
            orb(lamp + X * .014f, {.059f, .046f, .085f}, milk, detail ? 10 : 6, 5, LIT);
            if (!detail) continue;
            V mirror(.501f, 1.097f, .42f * i), stem(.628f, .987f, .203f * i);
            tube(stem, mirror, .013f, ink, 7);
            orb(mirror, {.046f, .048f, .087f}, graphite, 9, 5, ENAMEL);
            orb(mirror - X * .02f, {.03f, .039f, .073f}, nickel, 9, 5, AUTO_GLASS);
            orb({.697f, .802f, .253f * i}, {.076f, .029f, .026f}, amber, 8, 5);
            for (int j = 0; j < 3; j++) {
                Frame louver(at({.28f + .032f * j, .349f + .048f * j, .232f * i}) * rz(.204f));
                box({}, {.093f, .024f, .019f}, ink);
            }
            {
                Frame brand(at({.643f, .879f, .28f * i}) * ry(i > 0 ? 0 : PI));
                label(cop ? "POLICE" : "FURY", {}, .214f, .054f, sport ? ink : white, DECAL, heavy);
            }
            if (sport) {
                Frame brand(at({.173f, .852f, .202f * i}) * ry(i > 0 ? 0 : PI));
                label("900 R", {}, .14f, .042f, white, DECAL, heavy);
            }
        }
        if (detail) {
            // Instrument binnacle, two chrome-rimmed clocks and a telltale.
            Frame dash(at({.531f, .989f, 0}) * rz(-.63f));
            for (int i : {-1, 1}) {
                V hub = Z * (.053f * i);
                tube(hub - X * .034f, hub + X * .015f, .051f, steel, 13, STEEL);
                tube(hub - X * .037f, hub - X * .034f, .045f, ink, 13);
                tube(hub - X * .039f, hub + V(-.039f, .026f, .021f * i), .0036f, red, 5);
            }
            box({-.041f, .049f, 0}, {.009f, .013f, .021f}, mint, LIT);
        }
    } else {
        // The Nomad has an open V-twin, polished breathing fins, a raised
        // rear fender and pillion grab bar instead of the sport fairing.
        {
            Frame rear(at({-motoAxle, motoRadius}));
            fender(.721f, 2.84f, .132f, enamel, detail ? 15 : 6);
        }
        for (int i : {-1, 1}) {
            Frame piston(at({.019f, .377f}) * rz(i * .52f));
            box({0, .162f, 0}, {.158f, .263f, .357f}, graphite, STEEL);
            box({0, .293f, 0}, {.189f, .062f, .396f}, nickel, STEEL);
            if (detail)
                for (int j = 0; j < 7; j++) box({0, .086f + j * .026f, 0}, {.171f, .009f, .381f}, steel, STEEL);
        }
        for (int i : {-1, 1}) {
            tube({-.583f, .783f, .132f * i}, {-.824f, .986f, .138f * i}, .019f, nickel, 7, STEEL);
            if (detail) {
                Frame brand(at({.184f, .804f, .201f * i}) * ry(i > 0 ? 0 : PI));
                label("NOMAD", {}, .187f, .039f, ink, DECAL, heavy);
            }
        }
        tube({-.824f, .986f, -.14f}, {-.824f, .986f, .14f}, .018f, nickel, 7, STEEL);
    }
    // Right side upswept silencer on the sport model, twin low chrome
    // pipes under the hard bags on the patrol and cruiser variants.
    for (int i : {-1, 1}) {
        if (sport && i < 0) continue;
        V end(-.971f, sport ? .588f : .361f, .24f * i), start(-.399f, .255f, .22f * i), d = unit(end - start);
        V finish = sport ? nickel : steel;
        tube({-.233f, .191f, .19f * i}, start, .039f, pipe, 8, STEEL);
        taper(start, start + d * .129f, .039f, .081f, graphite, 9, STEEL);
        tube(start + d * .109f, end, .082f, finish, detail ? 13 : 7, STEEL);
        taper(end, end + d * .047f, .082f, .054f, alloy, 10, STEEL);
        tube(end + d * .047f, end + d * .062f, .043f, ink, 9);
        if (detail) {
            for (float f : {.15f, .363f, len(end - start) - .051f})
                tube(start + d * f, start + d * (f + .021f), .087f, graphite, 11, STEEL);
            if (sport) {
                Frame tag(at(mix(start, end, .65f) + Z * .083f) * rz(-.523f));
                box({}, {.147f, .051f, .004f}, ink);
                label("HF", {0, 0, .003f}, .106f, .037f, lemon, DECAL, heavy);
            }
        }
    }
    // Tail lights, turn signals, mud flap and New York plate.
    box({-.919f, .807f, 0}, {.062f, .081f, .224f}, ink);
    if (detail) {
        tube({-.905f, .79f, 0}, {-1.022f, .656f, 0}, .028f, ink, 6);
        {
            Frame plate(at({-1.034f, .647f, 0}) * rz(.374f) * ry(-PI / 2));
            box({0, 0, -.007f}, {.219f, .131f, .016f}, ink);
            box({}, {.201f, .111f, .008f}, milk);
            box({0, .037f, .005f}, {.196f, .032f, .003f}, patrolBlue);
            label("NEW YORK", {0, .037f, .007f}, .166f, .021f, white, DECAL, micro);
            label(cop ? "H 412" : sport ? "8R 99" : "45 NV", {0, -.02f, .006f}, .175f, .05f, ink, DECAL, signage);
        }
        for (int i : {-1, 1}) {
            tube({-.89f, .784f, .095f * i}, {-.953f, .778f, .208f * i}, .013f, ink, 6);
            orb({-.957f, .778f, .21f * i}, {.043f, .027f, .048f}, amber, 8, 6);
        }
    }
    if (cop) {
        for (int i : {-1, 1}) {
            Frame saddle(at(Z * (.254f * i)));
            shell({{-.917f, .494f, .747f, .092f},
                   {-.792f, .462f, .791f, .118f},
                   {-.528f, .476f, .75f, .11f},
                   {-.46f, .592f, .723f, .092f}},
                  white, ENAMEL, patrolBlue);
            box({-.711f, .772f, 0}, {.407f, .034f, .22f}, ink);
            if (detail) {
                box({-.922f, .572f, 0}, {.022f, .031f, .146f}, red);
                Frame badge(at({-.717f, .608f, .121f * i}) * ry(i > 0 ? 0 : PI));
                label("POLICE", {}, .292f, .064f, white, DECAL, signage);
            }
        }
        box({-.754f, .948f, 0}, {.331f, .148f, .403f}, patrolBlue, ENAMEL);
        box({-.754f, 1.019f, 0}, {.35f, .043f, .409f}, white, ENAMEL);
        if (detail) {
            tube({-.88f, 1.016f, -.179f}, {-.977f, 1.606f, -.179f}, .006f, ink, 5);
            Frame patch(at({-.922f, .945f, 0}) * ry(-PI / 2));
            label("POLICE", {}, .33f, .078f, white, DECAL, signage);
        }
    }
}

void distantBody(int kind) {
    V enamel = paint(kind);
    shell({{-.93f, .724f, .871f, .151f},
           {-.464f, .606f, .788f, .165f},
           {-.281f, .284f, .767f, .164f},
           {.046f, .171f, .924f, .191f},
           {.41f, .247f, .912f, .22f}},
          enamel, ENAMEL, ink);
    if (kind != CRUISER) {
        shell({{.392f, .582f, 1.053f, .174f}, {.651f, .735f, 1.084f, .223f}, {.928f, .833f, .954f, .129f}}, enamel,
              ENAMEL, stripe(kind));
        box({.91f, .88f, 0}, {.081f, .092f, .29f}, milk, LIT);
    }
    if (kind == MOTORCOP) box({-.733f, .605f, 0}, {.446f, .315f, .737f}, white);
    tube({-.306f, .205f, .197f}, {-.926f, .46f, .211f}, .081f, steel, 6, STEEL);
}

void fork(int kind, int detail) {
    bool bare = kind == CRUISER;
    int n = detail ? 9 : 5;
    V wheel(motoAxle, motoRadius);
    {
        Frame mudguard(at(wheel));
        fender(.571f, bare ? 2.92f : 2.71f, .087f, paint(kind), detail ? 12 : 5);
    }
    if (bare) {
        tube({.434f, .906f, 0}, {.657f, .906f, 0}, .126f, nickel, detail ? 14 : 7, STEEL);
        tube({.658f, .906f, 0}, {.666f, .906f, 0}, .107f, milk, detail ? 14 : 7, LIT);
    }
    for (int i : {-1, 1}) {
        V side = Z * i;
        V bottom = wheel + side * .104f, top(bare ? .371f : .418f, .934f, i * .108f);
        tube(bottom, top, .024f, nickel, n, STEEL);
        tube(mix(bottom, top, .404f), top, .038f, bare ? nickel : brass, n, STEEL);
        tube(bottom, mix(bottom, top, .21f), .04f, graphite, n, STEEL);
        if (!detail) continue;
        V caliper = bottom + V(-.128f, .061f);
        box(caliper, {.065f, .098f, .064f}, kind == SPORTBIKE ? scarlet : brass, STEEL);
        tube(caliper, bottom, .017f, graphite, 7, STEEL);
        tube(bottom - side * .028f, bottom + side * .041f, .024f, steel, 6, STEEL);
        V hose = mix(bottom, top, .581f) + V(-.04f, .012f, .047f * i);
        tube(caliper, hose, .006f, ink, 5);
        tube(hose, top, .006f, ink, 5);
        if (bare) {
            tube(top, top + side * .137f, .012f, steel, 6, STEEL);
            orb(top + side * .124f, {.048f, .039f, .049f}, amber, 8, 5);
        }
    }
}

void bars(int kind, int detail) {
    bool bare = kind == CRUISER;
    V root(bare ? .359f : .417f, .929f, 0);
    for (int i : {-1, 1}) {
        V grip = motorGrip(kind, i);
        V side = Z * i, arm = grip + V(.028f, 0, -.124f * i);
        tube(root, arm, .021f, bare ? nickel : ink, 6, STEEL);
        tube(arm, grip + side * .089f, .017f, ink, 7, RUBBER);
        if (!detail) continue;
        tube(grip + side * .084f, grip + side * .109f, .021f, nickel, 7, STEEL);
        tube(arm, arm + side * .034f, .04f, graphite, 7);
        box(arm + V(-.018f, .033f, 0), {.032f, .014f, .028f}, i > 0 ? red : brass);
        V lever = arm + V(.04f, -.015f, 0);
        tube(arm, lever, .012f, alloy, 6, STEEL);
        tube(lever, grip + V(.074f, -.022f, .089f * i), .008f, nickel, 5, STEEL);
        if (bare) {
            V mirror = grip + V(.116f, .152f, .068f * i);
            tube(arm, mirror, .009f, nickel, 6, STEEL);
            orb(mirror, {.034f, .052f, .084f}, nickel, 9, 5, STEEL);
            orb(mirror - X * .014f, {.023f, .041f, .073f}, white, 8, 5, AUTO_GLASS);
        }
    }
}

}  // namespace

void motorcycle(const Pose& p, int detail, bool chase, bool parked) {
    static VehiclePart body[3][3], forks[3][3], controls[3][3];
    int kind = p.vehicleType, id = kind - SPORTBIKE;
    float rise = p.chassis.rise;
    V back(-motoAxle, motoRadius);
    if (parked && detail) {
        V shoe(-.351f, .058f, -.38f);
        tube({-.136f, .38f, -.17f}, shoe, .017f, iron, 7, STEEL);
        box(shoe, {.113f, .014f, .061f}, black);
    }
    {
        Frame sprung(at(Y * rise));
        instance(body[id][detail], [&] {
            if (detail)
                makeBody(kind, detail);
            else
                distantBody(kind);
        });
        V lamp = p.braking ? color(0xff1b08) : color(0x9e192c);
        box({-.952f, .817f, 0}, {.022f, .059f, .185f}, lamp, p.braking ? LIT : PAINT);
        if (kind == MOTORCOP) {
            float signal = sinf(p.time * 25);
            for (int i : {-1, 1}) {
                bool flash = chase && i * signal > 0;
                V tint = i > 0 ? color(0x206bff) : red;
                box({.865f, .987f, .218f * i}, {.092f, .071f, .1f}, flash ? tint * 1.5f : tint * .81f,
                    flash ? LIT : ENAMEL);
                box({-.757f, 1.068f, .145f * i}, {.174f, .063f, .102f}, flash ? tint * 1.5f : tint * .81f,
                    flash ? LIT : ENAMEL);
            }
        }
        Frame steering(steeringHead(kind, p.steer));
        instance(controls[id][detail], [&] { bars(kind, detail); });
    }
    // Unsprung rear arm, drive chain and front telescopic fork. Both tires
    // stay planted through the spring's compression on landing.
    for (int i : {-1, 1}) {
        V side = Z * i, hub = back + side * .129f, pivot(-.146f, .39f + rise, .124f * i);
        taper(hub, pivot, .033f, .056f, kind == CRUISER ? steel : alloy, 6, STEEL);
        if (detail) {
            tube(hub, hub + side * .037f, .023f, steel, 6, STEEL);
            V foot = hub + X * .169f, crown(-.414f, .694f + rise, .128f * i);
            tube(foot, crown, .027f, nickel, 7, STEEL);
            for (int k = 0; k < 7; ++k)
                tube(mix(foot, crown, .211f + .093f * k), mix(foot, crown, .258f + .093f * k), .038f,
                     kind == SPORTBIKE ? lemon : ink, 7, STEEL, false);
            tube(back + V(0, .096f * i, -.102f), {-.084f, .388f + rise + .052f * i, -.103f}, .009f, graphite, 5,
                 STEEL);
        }
    }
    {
        Frame hub(at(back));
        wheel(kind, false, detail, p.wheel);
    }
    {
        Frame steering(steeringHead(kind, p.steer));
        instance(forks[id][detail], [&] { fork(kind, detail); });
        Frame hub(at({motoAxle, motoRadius}));
        wheel(kind, true, detail, p.pedal);
    }
}

void helmet(int kind, int detail, bool player) {
    V c = player ? color(0x153652) : kind == MOTORCOP ? white : kind == CRUISER ? graphite : scarlet;
    V trim = player ? lemon : stripe(kind);
    int n = detail ? 15 : 7;
    orb({}, {.172f, .183f, .157f}, c, n, detail ? 10 : 5, ENAMEL);
    orb({.041f, .005f, 0}, {.151f, .091f, .164f}, ink, n, detail ? 6 : 4, AUTO_GLASS);
    orb({.052f, -.073f, 0}, {.147f, .063f, .147f}, c, n, detail ? 6 : 4, ENAMEL);
    if (!detail) return;
    tube({0, -.028f, 0}, {0, -.008f, 0}, .169f, trim, 18);
    tube({0, -.104f, 0}, {0, -.121f, 0}, .128f, ink, 15, RUBBER);
    orb({.094f, .022f, 0}, {.105f, .064f, .164f}, color(0x183759), 16, 8, AUTO_GLASS);
    box({.195f, -.067f, 0}, {.016f, .029f, .081f}, ink);
    for (int i : {-1, 1}) {
        V side = Z * i;
        tube({.012f, .004f, .147f * i}, {.012f, .004f, .17f * i}, .023f, alloy, 8, STEEL);
        V cap(-.057f, .159f, .044f * i);
        orb(cap, {.055f, .016f, .022f}, graphite, 7, 4);
        tube({.065f, -.053f, .143f * i}, {.166f, -.073f, .092f * i}, .012f, trim, 5);
        tube(side * .148f - X * .069f + Y * .014f, side * .11f - X * .104f + Y * .087f, .012f, trim, 6);
    }
    Frame mark(at({-.169f, .031f, 0}) * ry(-PI / 2));
    label(player             ? "99"
          : kind == MOTORCOP ? "NY"
                             : "CS",
          {0, .008f, 0}, .098f, .05f, player || kind != MOTORCOP ? white : ink, DECAL, heavy);
}

void npc(const Pose& p, int detail) {
    bool cop = p.vehicleType == MOTORCOP;
    V coat = cop                        ? color(0x213d72)
             : p.vehicleType == CRUISER ? color(0x43292b)
                                        : graphite,
      pants = cop ? color(0x18253c) : color(0x334868), trim = cop ? lemon : paint(p.vehicleType);
    Bones s = p.skeleton ? *p.skeleton : motorBones(p);
    Basis body = torso(s);
    int n = detail ? 8 : 5;
    for (int i : {0, 1}) {
        V ankle = s[FOOT + i], knee = s[KNEE + i], hand = s[HAND + i], elbow = s[ELBOW + i], a = s[SHOULDER + i];
        taper(s[HIP + i], knee, .106f, .091f, pants, n, CLOTH);
        taper(knee, ankle, .086f, .068f, pants, n, CLOTH);
        taper(a, elbow, .089f, .074f, coat, n, CLOTH);
        taper(elbow, hand, .074f, .044f, coat, n, CLOTH);
        if (detail) {
            orb(knee, {.092f, .092f, .092f}, pants, n, 5);
            orb(a, {.099f, .099f, .099f}, coat, n, 5);
            orb(elbow, {.074f, .074f, .074f}, coat, n, 5);
            orb(hand, {.073f, .051f, .064f}, ink, n, 5, RUBBER);
            tube(mix(a, elbow, .305f), mix(a, elbow, .43f), .089f, trim, 8, CLOTH);
            tube(mix(ankle, knee, .035f), mix(ankle, knee, .451f), .077f, ink, 8, RUBBER);
        }
        V ahead = unit(s[TOE + i] - ankle);
        V up = unit((p.skeleton ? knee - ankle : Y) - ahead * dot(p.skeleton ? knee - ankle : Y, ahead));
        Frame shoe({ankle, ahead, up, cross(ahead, up)});
        box({.043f, -.027f, 0}, {.252f, .104f, .139f}, ink);
        if (detail) box({.043f, -.076f, 0}, {.26f, .027f, .145f}, cop ? graphite : milk);
    }
    {
        Frame trunk(body);
        orb({0, -.014f, 0}, {.156f, .126f, .176f}, pants, n, 5, CLOTH);
        taper({0, -.036f}, {0, .486f}, .18f, .208f, coat, n, CLOTH);
        orb({0, .451f, 0}, {.162f, .101f, .217f}, coat, n, 5, CLOTH);
        tube(Y * .024f, Y * .08f, .194f, ink, n, RUBBER);
        if (detail) {
            Frame insignia(at({-.171f, .318f, 0}) * rz(.056f) * ry(-PI / 2));
            box({}, {.271f, .118f, .059f}, cop ? ink : trim, CLOTH);
            label(cop                        ? "POLICE"
                  : p.vehicleType == CRUISER ? "78"
                                             : "FURY",
                  {0, 0, .031f}, .234f, .068f, white, DECAL, heavy);
        }
    }
    V neck = middle(s, SHOULDER);
    tube(neck, s[HEAD], .081f, ink, 7);
    Frame head(p.skeleton ? axes(s[HEAD], unit(s[HEAD] - neck) + body.y * .314f, body.z)
                          : at(s[HEAD]) * ry(-p.steer * .47f) * rz(-.121f - .13f * p.tuck));
    helmet(p.vehicleType, detail, false);
}

void shadow(V pos, V f, float grade, float pitch, bool chase, float time) {
    Frame floor(facing(pos, f) * rz(grade));
    blob(Y * .014f, 1.29f, .496f);
    for (int i : {-1, 1})
        if (i * pitch < .06f) blob({motoAxle * i, .017f}, .293f, .186f);
    if (chase) {
        int side = sinf(time * 25) > 0 ? 1 : -1;
        blob({0, .019f, side * .58f}, 1.663f, .954f, (side > 0 ? color(0x326fff) : red) * 1.34f);
    }
}

void debris(const LoosePose& loose, V loc, int detail) {
    blob({loc.x, ground(loc) + .016f, loc.z}, 1.14f, .634f);
    Frame tumble(loose.frame);
    Pose bike;
    bike.vehicleType = loose.kind;
    bike.steer = loose.steer;
    bike.wheel = loose.wheel;
    bike.pedal = loose.pedal;
    motorcycle(bike, detail);
}

void traffic(const Extra& e, float distance, float time) {
    int detail = distance < 18 ? 2 : distance < 48 ? 1 : 0;
    if (e.wrecked) {
        debris(*e.wrecked, e.wrecked->frame.o, detail);
        return;
    }
    Pose p;
    p.p = e.p;
    p.yaw = e.yaw;
    p.vehicleType = e.kind;
    p.travel = MOTO;
    p.time = time;
    p.wheel = p.pedal = e.wheel;
    p.braking = e.action < 0;
    p.lean = e.mounted ? limit(e.chassis.roll, -.66f, .66f) : -.155f;
    p.steer = e.mounted ? e.chassis.steer : -.3f;
    p.bar = slopeAngle(e.p, forward(e.yaw));
    p.chassis.rise = e.chassis.rise;
    bool chase = e.action > 1;
    shadow(e.p, forward(e.yaw), p.bar, 0, chase, time);
    Frame riding(motorFrame(p));
    motorcycle(p, detail, chase, !e.mounted);
    if (e.mounted) npc(p, detail);
}

}  // namespace motorArt
