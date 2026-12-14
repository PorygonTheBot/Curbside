#include "world/midtown_props.h"

#include "core/math.h"
#include "render/mesh.h"
#include "render/palette.h"
#include "render/text.h"

void mtProp(int type, int variant) {
    int v = variant & 255;
    V green = color(0x145345), navy = color(0x164885), sun = color(0xffb91c), cream = color(0xffefcd);
    auto panel = [](V p, float width, float height, V tint, int mat = DECAL) {
        face(p, X * (width * .5f), Y * (height * .5f), tint, mat);
    };
    auto cover = [&](V p, float w, float h, int k) {
        V colors[] = {color(0xc7372e), color(0x1e5191), color(0x117764), color(0xd05731), color(0xa63461), ink};
        V accent = colors[k % 6];
        panel(p, w, h, cream);
        panel(p + V(0, h * .364f, .002f), w * .94f, h * .211f, accent);
        panel(p + V(-w * .165f, -h * .047f, .002f), w * .531f, h * .45f, mix(iron, accent, .62f));
        for (int j = 0; j < 5; j++)
            panel(p + V(j < 3 ? w * .281f : 0, h * (.15f - .133f * j), .003f), w * (j < 3 ? .314f : .869f),
                  h * .056f, iron);
    };
    if (type == 0) {
        // Two-tone umbrella, scalloped hem, griddle, bottle rack and axle.
        V band = v % 3 == 0 ? red : color(0x1450a5);
        blob({0, .018f, 0}, 1.38f, .88f);
        box({0, .585f, 0}, {1.944f, .705f, .812f}, steel, STEEL);
        box({0, .929f, 0}, {2.036f, .075f, .931f}, white, STEEL);
        box({0, .528f, 0}, {1.964f, .415f, .835f}, sun, ENAMEL);
        box({0, .297f, 0}, {1.983f, .088f, .84f}, band);
        for (int end : {-1, 1}) {
            Frame cartSide(at({end * .984f, .541f, 0}) * ry(end * PI * .5f));
            panel({}, .655f, .299f, red);
            label("NYC", {0, .013f, .005f}, .543f, .18f, cream, DECAL, heavy);
        }
        panel({0, .535f, .424f}, 1.025f, .295f, red);
        label("HOT DOGS", {0, .543f, .43f}, .897f, .164f, cream, DECAL, heavy);
        for (int s : {-1, 1}) {
            float z = s * .458f;
            tube({-.615f, .244f, z - s * .054f}, {-.615f, .244f, z + s * .052f}, .244f, ink, 10, RUBBER);
            tube({-.615f, .244f, z + s * .052f}, {-.615f, .244f, z + s * .06f}, .14f, steel, 8, STEEL);
            box({.795f, .114f, z * .73f}, {.077f, .243f, .077f}, iron);
        }
        box({-.55f, 1.08f, 0}, {.754f, .246f, .745f}, iron, STEEL);
        box({-.55f, 1.2f, 0}, {.78f, .051f, .773f}, steel, STEEL);
        box({-.55f, 1.246f, 0}, {.255f, .051f, .067f}, ink);
        // Tray and three grilled franks.
        box({.263f, .991f, -.205f}, {.48f, .048f, .405f}, iron, STEEL);
        for (int i = 0; i < 3; i++) {
            float z = -.338f + i * .125f;
            tube({.091f, 1.065f, z}, {.418f, 1.065f, z}, .05f, color(0xab4120), 6);
            V p(.499f + .163f * i, .96f, .245f), c = i == 0 ? red : i == 1 ? lemon : cream;
            tube(p, p + Y * .216f, .057f, c, 6);
            taper(p + Y * .216f, p + Y * .308f, .046f, .012f, c, 6);
        }
        tube({0, .936f, -.125f}, {0, 2.397f, -.125f}, .032f, steel, 6, STEEL);
        auto rim = [](int i) {
            float a = i * TAU / 12;
            return V(1.27f * cosf(a), 2.03f, .96f * sinf(a));
        };
        for (int i = 0; i < 12; i++) {
            V a = rim(i), b = rim(i + 1), c = i % 2 ? band : lemon, m = (a + b) * .5f - Y * .175f;
            tri({0, 2.414f, -.125f}, b, a, c, CLOTH);
            quad(a, b, b - Y * .108f, a - Y * .108f, c, CLOTH);
            tri(a - Y * .108f, b - Y * .108f, m, c, CLOTH);
        }
    } else if (type == 1) {
        // Stainless payphone with a blue hood and dangling armored cord.
        blob({0, .017f, 0}, .52f, .48f);
        box({0, .49f, -.126f}, {.273f, .971f, .241f}, iron, STEEL);
        box({0, .045f, -.126f}, {.401f, .083f, .371f}, steel, STEEL);
        box({0, 1.394f, -.242f}, {.657f, 1.117f, .112f}, navy);
        box({0, .87f, 0}, {.67f, .075f, .607f}, steel, STEEL);
        for (int s : {-1, 1}) {
            box({s * .309f, 1.395f, -.009f}, {.049f, 1.036f, .563f}, steel, STEEL);
            box({s * .308f, 1.47f, .279f}, {.057f, .82f, .035f}, navy);
            Frame phoneSide(at({s * .337f, 1.421f, -.042f}) * ry(s * .5f * PI));
            panel({}, .368f, .508f, navy);
            label("25C", {0, .095f, .006f}, .284f, .121f, white, DECAL, heavy);
            for (int line = 0; line < 3; line++) panel({0, -.03f - .046f * line, .005f}, .274f, .016f, milk);
        }
        box({0, 1.901f, 0}, {.675f, .221f, .617f}, navy, ENAMEL);
        label("PHONE", {0, 1.908f, .314f}, .546f, .13f, white, DECAL, heavy);
        box({.025f, 1.366f, -.089f}, {.384f, .773f, .223f}, steel, STEEL);
        panel({.041f, 1.587f, .029f}, .27f, .216f, ink);
        panel({.04f, 1.615f, .031f}, .185f, .055f, mint);
        panel({.046f, 1.295f, .034f}, .195f, .261f, black);
        for (int i = 0; i < 12; i++)
            panel({-.01f + .055f * (i % 3), 1.381f - .055f * (i / 3), .04f}, .044f, .041f, cream);
        box({.065f, 1.053f, .04f}, {.138f, .057f, .032f}, iron);
        tube({-.173f, 1.249f, .106f}, {-.173f, 1.592f, .106f}, .041f, black, 6);
        for (float y : {1.26f, 1.594f}) tube({-.171f, y, .018f}, {-.171f, y, .14f}, .072f, ink, 8);
        V a(-.174f, 1.232f, .108f);
        for (V b : {V(-.224f, 1.083f, .124f), V(-.199f, .977f, .126f), V(-.111f, .967f, .136f),
                    V(-.074f, 1.007f, .005f)}) {
            tube(a, b, .012f, iron, 5, STEEL, false);
            a = b;
        }
    } else if (type == 2) {
        blob({0, .016f, 0}, 1.073f, .491f);
        for (int i = 0; i < 3; i++) {
            V paint[] = {sun, red, navy, color(0x11876a)};
            V c = paint[(v + i) % 4];
            float x = (i - 1) * .58f, h = .735f + .044f * ((v + i) % 3);
            box({x, .074f, 0}, {.523f, .145f, .484f}, c * .77f);
            box({x, h * .33f, 0}, {.343f, h * .64f, .401f}, c);
            box({x, h, 0}, {.541f, .621f, .537f}, c, ENAMEL);
            panel({x, h - .008f, .271f}, .443f, .509f, black);
            cover({x - .026f, h - .024f, .274f}, .342f, .396f, v + i);
            box({x + .202f, h + .009f, .278f}, {.034f, .246f, .022f}, steel, STEEL);
            box({x, h + .286f, .28f}, {.371f, .033f, .022f}, ink);
            label(i == 1 ? "POST" : "NEWS", {x, .302f, .205f}, .298f, .071f, white, DECAL, heavy);
        }
    } else if (type == 3) {
        // New York sidewalk news booth with a lit fascia and stepped racks.
        V c = v % 2 ? green : color(0x1b3c4a);
        blob({0, .016f, 0}, 1.87f, 1.12f);
        box({0, 1.246f, -.169f}, {2.887f, 2.473f, 1.126f}, c);
        box({0, 1.49f, .425f}, {2.698f, 1.376f, .087f}, ink);
        box({0, .496f, .483f}, {2.881f, .976f, .48f}, c);
        box({0, .974f, .542f}, {2.958f, .067f, .428f}, steel, STEEL);
        box({0, 2.361f, -.027f}, {3.02f, .44f, 1.415f}, black);
        box({0, 2.613f, 0}, {3.044f, .105f, 1.504f}, c);
        panel({0, 2.374f, .687f}, 2.923f, .33f, v % 2 ? sun : cream, LIT);
        label("NEWS   CANDY", {0, 2.374f, .694f}, 2.487f, .211f, ink, DECAL, heavy);
        for (int s : {-1, 1}) {
            Frame end(at({s * 1.454f, 1.315f, -.149f}) * ry(PI * .5f * s));
            cover({}, .912f, 1.283f, v + s + 4);
        }
        for (int j = 0; j < 3; j++) {
            float y = .291f + .297f * j;
            box({0, y - .137f, .743f}, {2.741f, .026f, .051f}, iron);
            for (int i = 0; i < 10; i++) cover({(i - 4.5f) * .263f, y, .731f}, .238f, .256f, i + j * 4 + v);
        }
        for (int i = 0; i < 9; i++) {
            float x = .291f * (i - 4);
            panel({x, 1.957f, .474f}, .242f, .257f, i % 3 == 0 ? red : i % 3 == 1 ? sun : milk);
            panel({x, 1.999f, .479f}, .203f, .067f, ink);
            if (abs(i - 4) < 2) continue;
            panel({x, 1.424f, .477f}, .243f, .686f, i & 1 ? navy : iron);
            for (int j = 0; j < 4; j++)
                panel({x, 1.216f + j * .133f, .482f}, .202f, .092f, (j + i) % 2 ? white : sun);
        }
        // Backlit shelves behind the register.
        panel({0, 1.535f, .472f}, .733f, .449f, iron);
        for (int row = 0; row < 2; row++) {
            for (int i = 0; i < 8; i++) {
                V drink = (i + row) % 3 == 0 ? red : (i + row) % 3 == 1 ? navy : mint;
                panel({-.301f + .086f * i, 1.418f + row * .203f, .48f}, .062f, .133f, drink);
                panel({-.301f + .086f * i, 1.43f + row * .203f, .482f}, .058f, .032f, white);
            }
            panel({0, 1.349f + .204f * row, .484f}, .723f, .023f, steel);
        }
        box({0, 1.087f, .598f}, {.427f, .154f, .313f}, iron);
        box({0, 1.254f, .471f}, {.287f, .137f, .072f}, black);
        label("25C", {0, 1.25f, .52f}, .218f, .08f, mint, LIT, heavy);
    } else if (type == 4) {
        V paint = v % 3 ? green : iron;
        blob({0, .016f, 0}, .495f, .456f);
        taper({0, .04f, 0}, {0, .861f, 0}, .23f, .289f, ink, 12);
        for (int i = 0; i < 18; i++) {
            float a = i * TAU / 18;
            V r(cosf(a), 0, sinf(a)), t = rightOf(r);
            strip(r * .256f + Y * .06f, r * .318f + Y * .848f, t * .021f, paint);
            strip(r * .256f + Y * .06f, r * .318f + Y * .848f + t * .114f, t * .01f, paint);
        }
        for (float h : {.04f, .447f, .791f}) tube(Y * h, Y * (h + .042f), .258f + h * .087f, paint, 12);
        tube(Y * .839f, Y * .931f, .335f, paint, 12);
        tube(Y * .931f, Y * .934f, .284f, ink, 12);
        panel({0, .667f, .328f}, .309f, .171f, paint);
        label("NYC", {0, .679f, .333f}, .228f, .094f, cream, DECAL, heavy);
        if (v % 4 == 0) {
            Frame cup(at({-.08f, .947f, .066f}) * rz(-.465f));
            tube({}, Y * .109f, .051f, cream, 6);
            tube(Y * .058f, Y * .119f, .06f, red, 6);
        }
    } else if (type == 5) {
        V col = v % 5 ? black : color(0x962c23);
        blob({0, .015f, 0}, .326f, .294f);
        tube({}, Y * .57f, .142f, col, 12, ENAMEL);
        for (float h : {.012f, .115f, .547f}) tube(Y * h, Y * (h + .045f), .166f, col, 12);
        for (int s : {-1, 1}) {
            V u = X * s, p = Y * .387f;
            tube(p + u * .089f, p + u * .208f, .1f, col, 8, ENAMEL);
            tube(p + u * .195f, p + u * .239f, .114f, iron, 8);
            tube(p + u * .236f, p + u * .264f, .049f, steel, 6, STEEL);
        }
        taper(Y * .589f, Y * .723f, .165f, .086f, steel, 10, STEEL);
        tube(Y * .72f, Y * .786f, .052f, iron, 6, STEEL);
        for (int i = 0; i < 8; i++) {
            float a = TAU * i / 8;
            V rib(.144f * cosf(a), 0, .144f * sinf(a));
            strip(rib + Y * .151f, rib + Y * .548f, unit(rightOf(rib)) * .009f, iron);
            tube({.16f * cosf(a), .552f, .16f * sinf(a)}, {.16f * cosf(a), .603f, .16f * sinf(a)}, .016f, steel,
                 5);
        }
        V hook(.22f, .373f, .102f);
        for (V next : {V(.211f, .209f, .116f), V(.12f, .18f, .153f), V(.061f, .258f, .165f), V(.032f, .47f, .165f),
                       V(0, .56f, .158f)}) {
            tube(hook, next, .011f, steel, 5, STEEL, false);
            hook = next;
        }
    } else if (type == 6) {
        V col = v % 3 ? color(0x166445) : color(0x974b28);
        blob({0, .016f, 0}, 1.283f, .577f);
        for (int i = 0; i < 5; i++)
            box({0, .429f, -.165f + .107f * i}, {2.185f, .055f, .094f}, col * (1.f - .06f * (i % 2)), PLANK);
        for (int i = 0; i < 4; i++) {
            Frame back(at({0, .547f + i * .11f, -.227f - i * .027f}) * rx(-.23f));
            box({}, {2.188f, .092f, .051f}, col, PLANK);
            for (int s : {-1, 1}) tube({s * .89f, 0, .02f}, {s * .89f, 0, .031f}, .014f, iron, 6);
        }
        for (float x : {-.889f, .889f}) {
            for (int s : {-1, 1}) {
                box({x, .2f, s * .191f}, {.074f, .404f, .071f}, ink);
                box({x, .026f, s * .191f}, {.13f, .046f, .162f}, ink);
            }
            box({x, .357f, .01f}, {.073f, .097f, .557f}, ink);
            tube({x, .373f, -.215f}, {x, .886f, -.329f}, .037f, ink, 6);
            V p(x, .652f, -.278f);
            for (V q : {V(x, .652f, .164f), V(x, .61f, .239f), V(x, .455f, .239f)}) {
                tube(p, q, .026f, ink, 6);
                p = q;
            }
        }
    } else if (type == 7) {
        face({0, .009f, 0}, Z * .46f, X * .64f, iron, STEEL);
        face({0, .011f, 0}, Z * .39f, X * .573f, ink);
        for (int i = -12; i <= 12; i++)
            face({i * .045f, .014f, 0}, Z * .389f, X * .011f, i % 2 ? steel : iron, STEEL);
        for (int i : {-1, 0, 1}) face({0, .015f, i * .242f}, Z * .022f, X * .59f, iron, STEEL);
        for (int x : {-1, 1})
            for (int z : {-1, 1}) {
                V p(.613f * x, .012f, .423f * z);
                tube(p, p + Y * .004f, .018f, steel, 5);
            }
    } else if (type == 8) {
        // Rounded curbside collection box with pickup schedule and lift flap.
        blob({0, .018f, 0}, .49f, .438f);
        for (int s : {-1, 1})
            for (int t : {-1, 1}) box({s * .265f, .188f, .195f * t}, {.071f, .374f, .069f}, navy);
        tube({-.336f, .998f, 0}, {.336f, .998f, 0}, .277f, navy, 14, ENAMEL);
        box({0, .657f, 0}, {.671f, .708f, .543f}, navy, ENAMEL);
        panel({0, .617f, .276f}, .58f, .525f, color(0x103977));
        panel({0, .675f, .28f}, .297f, .227f, cream);
        for (int i = 0; i < 4; i++) panel({0, .701f - i * .037f, .284f}, .24f, .011f, ink);
        panel({0, .752f, .284f}, .283f, .046f, red);
        box({0, .988f, .264f}, {.524f, .103f, .034f}, ink);
        box({0, .973f, .285f}, {.466f, .034f, .023f}, steel, STEEL);
        label("MAIL", {0, .457f, .281f}, .285f, .081f, white, DECAL, heavy);
        for (int s : {-1, 1}) {
            Frame side(at({s * .342f, .744f, 0}) * ry(PI * .5f * s));
            panel({}, .354f, .229f, white);
            panel({0, -.083f, .003f}, .316f, .019f, red);
            label("USA", {0, .022f, .004f}, .285f, .107f, navy, DECAL, heavy);
        }
    }
}

void mtSubway(string lines) {
    V rails = color(0x11513e), brass = color(0xb0a872), globe = color(0x2abe68);
    blob({0, .013f, 0}, 2.87f, 1.186f);
    box({0, .052f, 0}, {4.985f, .092f, 1.83f}, iron);
    face({0, .1f, 0}, Z * .827f, X * 2.419f, ink);
    for (int i = 0; i < 15; i++) {
        float f = (i + 1) / 15.f;
        face({-2.258f + .319f * i, .103f, 0}, Z * .8f, X * .142f, mix(ink, steel, f * f * .78f), STONE);
        face({-2.123f + .319f * i, .106f, 0}, Z * .806f, X * .016f, mix(ink, milk, f * f));
    }
    for (int s : {-1, 1}) {
        float z = .865f * s;
        box({0, .145f, z}, {4.947f, .224f, .12f}, rails);
        for (float h : {.33f, 1.025f}) box({0, h, z}, {4.936f, .057f, .077f}, rails);
        for (int i = -18; i <= 18; i++) {
            float x = .134f * i, t = (i % 9 == 0) ? .081f : .027f;
            if (i % 9 == 0)
                box({x, .64f, z}, {t, .822f, t}, rails);
            else {
                face({x, .64f, z}, X * (t * .5f), Y * .41f, rails);
                face({x, .64f, z}, Z * (t * .5f), Y * .41f, rails);
            }
        }
        tube({.658f, .164f, z * .823f}, {2.327f, .975f, z * .823f}, .037f, brass, 7, STEEL);
        V p(2.321f, 0, z * .875f);
        tube(p + Y * .064f, p + Y * 1.808f, .056f, rails, 8);
        for (float y : {.089f, .381f, 1.031f, 1.719f}) tube(p + Y * y, p + Y * (y + .101f), .089f, rails, 8);
        orb(p + Y * 1.968f, {.162f, .17f, .162f}, globe, 9, 5, LIT);
        tube(p + Y * 1.885f, p + Y * 1.946f, .158f, milk, 9, LIT, false);
        tube(p + Y * 1.806f, p + Y * 1.864f, .12f, rails, 10);
    }
    for (float h : {.33f, 1.025f}) box({-2.412f, h, 0}, {.074f, .067f, 1.733f}, rails);
    for (int j = -5; j <= 5; j++) {
        face({-2.412f, .642f, j * .142f}, Z * .015f, Y * .41f, rails);
        face({-2.412f, .642f, j * .142f}, X * .015f, Y * .41f, rails);
    }
    string routes;
    for (char c : lines)
        if (((c >= '1' && c <= '7') || (c >= 'A' && c <= 'Z')) && routes.find(c) == string::npos)
            routes.push_back(c);
    if (routes.size() > 8) routes.resize(8);
    auto routeColor = [](char c) {
        if (c == '1' || c == '2' || c == '3') return color(0xe93033);
        if (c == '4' || c == '5' || c == '6') return color(0x149654);
        if (c == '7') return color(0x9b48bb);
        if (c == 'N' || c == 'Q' || c == 'R' || c == 'W') return color(0xffce16);
        if (c == 'A' || c == 'C' || c == 'E') return color(0x1456ae);
        if (c == 'G') return color(0x73ba38);
        if (c == 'B' || c == 'D' || c == 'F' || c == 'M') return color(0xff6d24);
        if (c == 'J' || c == 'Z') return color(0xa16b32);
        return color(0x858787);
    };
    for (int side : {-1, 1}) {
        Frame faceSide(at({-.191f, .668f, side * .887f}) * ry(side < 0 ? PI : 0));
        box({}, {3.456f, .671f, .069f}, ink);
        box({0, .299f, .038f}, {3.371f, .028f, .01f}, white);
        label("SUBWAY", {-.943f, -.013f, .042f}, 1.298f, .259f, white, DECAL, heavy);
        float stepX = min(.351f, 1.864f / max(float(routes.size()), 1.f));
        for (int j = 0; j < (int)routes.size(); j++) {
            char c = routes[j];
            V center(.683f + (j - (routes.size() - 1) * .5f) * stepX, -.024f, .043f);
            auto rim = [&](int i) { return center + V(cosf(i * TAU / 12), sinf(i * TAU / 12)) * (stepX * .45f); };
            for (int i = 0; i < 12; i++) tri(center, rim(i), rim(i + 1), routeColor(c), DECAL);
            bool yellow = c == 'N' || c == 'Q' || c == 'R' || c == 'W';
            label(string(1, c), center + Z * .014f, stepX * .53f, stepX * .578f, yellow ? ink : white, DECAL,
                  heavy);
        }
    }
}
