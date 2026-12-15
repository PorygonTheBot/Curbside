#include "vehicles/car_model.h"

#include "game/records.h"  // kSwatPaint (#31)

#include <memory>

#include "render/palette.h"
#include "render/text.h"
#include "world/metro.h"

namespace {

void makeShell(int kind, bool detail, bool brakes, bool flashing, int strobe, bool swat = false,
               int paintVariant = 0) {
    const auto& s = silhouetteOf(kind);
    bool sport = kind == COUPE || kind == CONVERTIBLE, medic = kind == AMBULANCE,
         van = kind == VAN || kind == TRUCK || medic, cop = kind == PATROL, cab = kind == TAXI,
         longroof = van || kind == WAGON;
    V ems = color(0xc8202a);
    V paint = swat ? color(0x14171c) : color(paintAt(kind, paintVariant)), chrome = color(0xc4c8c9),
      trim = kind == TOWNCAR ? chrome : ink;
    V glass = color(0x1d324c), amber = color(0xff8826), tint = color(0x8c0c1b);
    float belt = s.belt, roof = s.roof, rear = s.rearPost, front = s.frontPost;
    auto seam = [&](V a, V b, float thickness = .006f, V c = ink) {
        if (detail) tube(a, b, thickness, c, 5, STEEL, false);
    };
    auto top = [&](float x) {
        float nose = limit((x - 1.12f) / 1.1f), tail = limit((-x - 1.8f) / .42f);
        return belt - (sport ? .119f : .084f) * nose * nose - .053f * tail;
    };
    auto width = [&](float x) { return .927f - .077f * smooth((abs(x) - 1.91f) / .34f); };
    box({0, .456f, 0}, {4.344f, .488f, 1.317f}, ink);
    for (int side : {-1, 1}) {
        // Each station links a rolled arch lip, shoulder and the edge of the hood.
        V last[5];
        bool first = true;
        auto station = [&](float x, float bottom) {
            float y = top(x), w = width(x);
            float shoulder = max(y - .077f, bottom + .019f);
            V row[] = {{x, bottom, side * (w - .201f)},
                       {x, bottom, side * (w - .01f)},
                       {x, max(bottom + .01f, min(shoulder - .006f, .56f)), side * (w + .003f)},
                       {x, shoulder, side * (w - .012f)},
                       {x, y, side * (w - .091f)}};
            if (!first)
                for (int n = 0; n < 4; n++)
                    quad(last[n], last[n + 1], row[n + 1], row[n], n == 0 ? black : paint,
                         n == 0 ? RUBBER : ENAMEL);
            if (detail && !first && bottom > .294f && last[1].y > .294f)
                tube(last[1], row[1], .016f, kind == WAGON ? black : paint * .83f, 6, ENAMEL, false);
            for (int n = 0; n < 5; n++) last[n] = row[n];
            first = false;
        };
        station(-2.24f, .24f);
        station(-2.004f, .223f);
        for (int end : {-1, 1}) {
            float center = end * axle;
            station(center - .453f, .208f);
            int steps = detail ? 14 : 6;
            for (int i = 0; i <= steps; i++) {
                float t = PI * i / steps;
                station(center - .451f * cosf(t), .337f + .447f * sinf(t));
            }
            station(center + .453f, .208f);
            if (end == -1) {
                station(-.441f, .214f);
                station(.037f, .214f);
                station(.57f, .214f);
            }
        }
        station(2.004f, .224f);
        station(2.24f, .244f);
        box({0, .224f, .913f * side}, {1.938f, .094f, .092f}, sport ? paint : trim, ENAMEL);
        if (sport) box({0, .179f, .948f * side}, {1.98f, .044f, .084f}, ink);
        if (detail) {
            for (float x : {-.925f, .87f, -.15f}) {
                if (x == -.15f && sport) continue;
                seam({x, .276f, .922f * side}, {x, .55f, .937f * side});
                seam({x, .55f, .937f * side}, {x, belt - .064f, .922f * side});
                seam({x, belt - .064f, .922f * side}, {x, belt + .001f, .838f * side});
            }
            box({0, .46f, .934f * side}, {1.88f, .044f, .016f}, sport ? paint * .76f : trim, STEEL);
            for (float x : {-.73f, .046f}) {
                if (x < 0 && (sport || van)) continue;
                box({x - (sport ? .277f : 0), belt - .155f, .933f * side}, {.199f, .052f, .023f}, ink);
                box({x - (sport ? .277f : 0), belt - .149f, .951f * side}, {.144f, .026f, .024f}, chrome, STEEL);
            }
            box({1.989f, .596f, .917f * side}, {.139f, .056f, .022f}, amber, LIT);
            box({-1.998f, .588f, .912f * side}, {.153f, .058f, .032f}, tint, LIT);
            if (!van && side == 1) {
                V v(-1.76f, belt - .171f, .926f);
                tube(v, v + Z * .012f, .095f, ink, 15);
                tube(v + Z * .012f, v + Z * .019f, .084f, paint, 15, ENAMEL);
            }
        }
        // Side glass has its own rake, pillars and weather strips.
        V a(rear, belt, .835f * side), b(s.rearGlass, roof, s.crown * side), c(s.frontGlass, roof, s.crown * side),
            d(front, belt, .835f * side);
        quad(a, b, c, d, glass, AUTO_GLASS);
        tube(a, b, van ? .044f : sport ? .085f : .067f, paint, 7, ENAMEL);
        tube(c, d, .039f, paint, 7, ENAMEL);
        tube(b, c, .045f, paint, 7, ENAMEL);
        tube(a, d, .024f, trim, 6, STEEL);
        float divider = sport ? -.564f : van ? .035f : -.165f;
        V bottom(divider, belt, .838f * side), upper(divider - .067f, roof, s.crown * side);
        tube(bottom, upper, .039f, black, 6);
        if (van) {
            quad(a, b, upper, bottom, paint, ENAMEL);
            box({-1.048f, 1.453f, .864f * side}, {2.135f, 1.078f, .071f}, paint, ENAMEL);
            Frame sign(at({-1.06f, 1.456f, .906f * side}) * ry(side > 0 ? 0 : PI));
            if (medic) {
                // Box body with a red band and a cross panel, 1990s city EMS.
                box({0, -.44f, 0}, {2.09f, .16f, .019f}, ems);
                box({.62f, .09f, .006f}, {.44f, .44f, .016f}, color(0x2457a8));
                box({.62f, .09f, .017f}, {.31f, .09f, .012f}, milk);
                box({.62f, .09f, .017f}, {.09f, .31f, .012f}, milk);
                if (detail) {
                    label("AMBULANCE", {-.38f, .12f, .025f}, 1.12f, .17f, ems, DECAL, heavy);
                    label("NYC  EMS", {-.38f, -.08f, .025f}, .9f, .1f, ink, DECAL, heavy);
                    label("EMERGENCY MEDICAL SERVICE", {0, -.44f, .025f}, 1.7f, .07f, milk);
                }
            } else if (swat) {
                // Armoured van: plain black flanks with SWAT lettering, never
                // the courier livery (#31).
                box({}, {2.026f, .626f, .019f}, color(0x0c0e12));
                if (detail) label("SWAT", {0, .02f, .025f}, 1.2f, .3f, milk, DECAL, heavy);
            } else {
                box({}, {2.026f, .626f, .019f}, color(0xb33424));
                if (detail) {
                    label("EXPRESS", {0, .063f, .025f}, 1.84f, .285f, milk, DECAL, heavy);
                    label("HUDSON COURIERS", {0, -.164f, .025f}, 1.77f, .091f, milk);
                }
            }
        } else if (longroof)
            tube({-1.1f, belt, .835f * side}, {-1.135f, roof, .775f * side}, .043f, paint, 6);
        if (kind == WAGON) {
            box({-.64f, roof + .084f, .56f * side}, {2.34f, .052f, .055f}, ink);
            for (float x : {-1.6f, .38f}) box({x, roof + .046f, .56f * side}, {.089f, .086f, .061f}, ink);
        }
        if (detail) {
            seam(a + Y * .038f, d + Y * .038f, .009f, chrome);
            V m(front - .187f, belt + .092f, 1.013f * side);
            tube(m - Z * .21f * side - Y * .073f, m, .036f, ink, 6);
            orb(m, {.113f, .077f, .158f}, cop ? black : paint, 10, 6, ENAMEL);
            orb(m - X * .068f, {.036f, .057f, .127f}, steel, 10, 5, GLASS);
        }
        if (cab || cop) {
            Frame door(at({0, .612f, side * .943f}) * ry(side > 0 ? 0 : PI));
            if (cop) {
                box({0, 0, 0}, {1.894f, .541f, .016f}, white);
                box({0, -.211f, .012f}, {1.897f, .091f, .015f}, color(0x234682));
                if (detail) label("POLICE", {0, .044f, .021f}, 1.57f, .201f, ink, DECAL, heavy);
            } else if (detail) {
                for (int k = -8; k <= 8; k++)
                    box({k * .11f, -.113f + .067f * (k & 1), 0}, {.109f, .067f, .015f}, ink);
                label("NYC TAXI", {.12f, .097f, .019f}, 1.22f, .142f, black);
            }
        }
    }
    if (kind == PICKUP) {
        // Open bed behind the cabin: low walls, dark floor and a tailgate.
        for (int side : {-1, 1})
            box({-1.62f, .96f, .80f * side}, {1.24f, .56f, .1f}, paint, ENAMEL);
        box({-2.22f, .96f, 0}, {.1f, .56f, 1.7f}, paint, ENAMEL);
        box({-1.66f, 1.02f, 0}, {1.34f, .06f, 1.5f}, color(0x2b2b30), STEEL);
        for (int side : {-1, 1}) box({-1.62f, 1.20f, .79f * side}, {1.24f, .05f, .06f}, paint * .82f, STEEL);
    }
    if (kind == CONVERTIBLE) {
        // Top down: a dark tub with two seats sits above the low rear deck.
        box({-.22f, .93f, 0}, {1.16f, .09f, 1.28f}, color(0x26262c), CLOTH);
        for (int side : {-1, 1}) {
            box({.06f, 1.07f, .36f * side}, {.46f, .28f, .5f}, color(0x5a2424), CLOTH);
            box({.24f, 1.24f, .36f * side}, {.1f, .34f, .46f}, color(0x3d1a1a), CLOTH);
        }
        box({-.52f, 1.0f, 0}, {.16f, .26f, 1.08f}, color(0x222228), STEEL);
    }
    if (kind == TRUCK) {
        // Tall cargo body over the rear axle, with a livery stripe.
        box({-.48f, 1.52f, 0}, {3.2f, 1.9f, 1.86f}, paint, ENAMEL);
        box({-.48f, 1.52f, 0}, {3.24f, .18f, 1.9f}, paint * .78f, STEEL);
        for (int side : {-1, 1}) box({-.48f, 1.15f, .94f * side}, {2.9f, .3f, .03f}, white, ENAMEL);
        box({-2.06f, 1.5f, 0}, {.08f, 1.7f, 1.6f}, color(0x2b2b30), STEEL);
    }
    // Segmentation keeps stripes and pressed hood ridges on the deformed panels.
    for (int end : {-1, 1}) {
        float x0 = end < 0 ? rear : front, x1 = 2.24f * end;
        int n = detail ? 8 : 3;
        for (int i = 0; i < n; i++) {
            float a = mix(x0, x1, i / float(n)), b = mix(x0, x1, (i + 1.f) / n);
            auto edge = [&](float x, float z) { return V(x, top(x), z * (width(x) - .091f)); };
            for (int side : {-1, 1}) {
                quad(edge(a, 0), edge(b, 0), edge(b, side), edge(a, side), paint, ENAMEL);
                if (sport)
                    quad({a, top(a) + .004f, .094f * side}, {b, top(b) + .004f, .094f * side},
                         {b, top(b) + .004f, .308f * side}, {a, top(a) + .004f, .308f * side}, milk, STEEL);
                if (detail) seam(edge(a, .848f * side), edge(b, .848f * side), .006f, paint * .45f);
            }
        }
        float baseX = end < 0 ? rear : front, post = end < 0 ? s.rearGlass : s.frontGlass;
        V a(baseX, belt, -.835f), b(post, roof, -s.crown), c(post, roof, s.crown), d(baseX, belt, .835f);
        quad(a, b, c, d, glass, AUTO_GLASS);
        tube(a, d, .022f, black, 7);
        tube(b, c, .032f, paint, 7, ENAMEL);
        if (detail) {
            if (end < 0) {
                for (int j = 1; j < 9; j++) {
                    float q = j * .096f;
                    seam(mix(a, b, q) - X * .007f, mix(d, c, q) - X * .007f, .0036f, iron);
                }
                box({baseX - .003f, belt + .046f, 0}, {.05f, .047f, .411f}, brakes ? red * 1.65f : tint, LIT);
            } else {
                for (float side : {-.361f, .349f}) {
                    V center = mix(mix(a, b, .12f), mix(d, c, .12f), .5f) + Z * side + X * .011f;
                    seam(center + Z * .314f, center - Z * .298f + Y * .014f, .013f, black);
                    seam(center + Z * .115f, center - X * .083f - Y * .052f + Z * .225f, .014f, black);
                }
            }
        }
    }
    float roofWidth = s.frontGlass - s.rearGlass;
    box({(s.rearGlass + s.frontGlass) * .5f, roof, 0}, {roofWidth, .061f, 2 * s.crown}, paint, ENAMEL);
    if (sport)
        for (int i : {-1, 1}) {
            box({(s.rearGlass + s.frontGlass) * .5f, roof + .034f, .201f * i}, {roofWidth, .008f, .214f}, milk,
                STEEL);
            box({-1.957f, 1.03f, .508f * i}, {.131f, .39f, .052f}, ink);
            box({-1.94f, 1.221f, .882f * i}, {.327f, .159f, .036f}, paint, ENAMEL);
        }
    if (sport) {
        box({-1.94f, 1.222f, 0}, {.292f, .074f, 1.766f}, ink, STEEL);
        box({-1.94f, 1.263f, 0}, {.305f, .023f, 1.766f}, paint, ENAMEL);
    }
    for (int end : {-1, 1}) {
        // Local X is the width of each fascia and Z points away from the vehicle.
        Frame bumper(at({2.236f * end, 0, 0}) * ry(PI * .5f * end));
        float upper = top(2.24f * end);
        int sections = detail ? 12 : 5;
        for (int i = 0; i < sections; i++) {
            float x = -.862f + 1.724f * i / sections, z = x + 1.724f / sections;
            auto point = [&](float x, float y) { return V(x, y, .012f - .037f * powf(abs(x) / .862f, 6)); };
            quad(point(x, .189f), point(z, .189f), point(z, .465f), point(x, .465f), paint, ENAMEL);
            quad(point(x, .465f), point(x, upper), point(z, upper), point(z, .465f), paint, ENAMEL);
        }
        box({0, .289f, 0}, {1.798f, .177f, .116f}, sport ? paint : trim, ENAMEL);
        box({0, .198f, .012f}, {1.799f, .051f, .143f}, ink);
        if (detail) box({0, .372f, .058f}, {1.734f, .017f, .014f}, sport ? paint * .64f : chrome, STEEL);
        if (end < 0) {
            box({0, .616f, .023f}, {1.69f, .231f, .048f}, sport ? color(0x341b28) : paint * .73f, STEEL);
            if (cop) box({0, .719f, .042f}, {.81f, .207f, .042f}, milk);
            if (detail)
                label(cop     ? "POLICE"
                      : sport ? "R E D L I N E"
                      : medic ? "AMBULANCE"
                      : swat  ? "SWAT"
                      : van   ? "EXPRESS"
                              : models[kind],
                      {0, cop ? .728f : .657f, .068f}, .726f, cop ? .094f : .061f, cop ? ink : milk, DECAL, heavy);
            if (van) {
                seam({0, .53f, .071f}, {0, 1.9f, -.097f}, .014f);
                for (int i : {-1, 1}) box({i * .746f, .781f, .06f}, {.09f, .148f, .052f}, steel);
            }
            for (int side : {-1, 1}) {
                V glow = brakes ? V(1.72f, .19f, .122f) : color(0xaf1620);
                if (sport && detail)
                    for (int j = 0; j < 2; j++) {
                        V q((.52f + j * .205f) * side, .612f, .046f);
                        float radius = j ? .101f : .082f;
                        tube(q, q + Z * .019f, radius, ink, 18);
                        tube(q + Z * .018f, q + Z * .035f, radius * .862f, glow, 18, LIT);
                        tube(q + Z * .036f, q + Z * .039f, radius * .44f, brakes ? color(0xffbc69) : tint, 16,
                             LIT);
                    }
                else {
                    box({.636f * side, .625f, .052f}, {.438f, .183f, .039f}, tint, STEEL);
                    box({.632f * side, .665f, .075f}, {.422f, .08f, .011f}, glow, LIT);
                    box({.536f * side, .583f, .076f}, {.198f, .046f, .012f}, milk, STEEL);
                    box({.75f * side, .583f, .076f}, {.168f, .046f, .012f}, amber, LIT);
                }
                if (detail && (sport || side < 0)) {
                    V q(.649f * side, .168f, -.098f);
                    tube(q, q + Z * .206f, sport ? .072f : .049f, chrome, 14, STEEL);
                    tube(q + Z * .206f, q + Z * .209f, sport ? .058f : .037f, ink, 14);
                }
                if (sport && detail) {
                    box({.398f * side, .252f, .063f}, {.23f, .12f, .034f}, black);
                    box({.694f * side, .353f, .061f}, {.174f, .034f, .023f}, tint, LIT);
                }
            }
        } else {
            float lamp = sport ? .587f : .654f;
            box({0, lamp, .019f}, {.813f, .228f, .041f}, ink);
            box({0, .287f, .063f}, {sport ? 1.164f : .797f, .127f, .035f}, ink);
            if (detail) {
                for (int i = -3; i <= 3; ++i)
                    box({0, lamp + i * .03f, .048f}, {.8f, .012f, .014f}, sport ? iron : chrome, STEEL);
                orb({0, lamp, .062f}, {.076f, .049f, .016f}, chrome, 12, 6, STEEL);
                box({0, lamp, .081f}, {.072f, .023f, .007f}, sport ? red : ink);
            }
            if (detail && kind == TOWNCAR) {
                box({0, lamp, .042f}, {.845f, .306f, .063f}, chrome, STEEL);
                for (int i = -9; i <= 9; i++) box({i * .04f, lamp, .084f}, {.018f, .268f, .031f}, ink);
                box({0, lamp + .205f, -.054f}, {.027f, .124f, .031f}, chrome, STEEL);
            }
            if (cop)
                for (int i : {-1, 1}) {
                    box({.421f * i, .467f, .128f}, {.071f, .46f, .114f}, black, STEEL);
                    box({0, .411f, .125f}, {.844f, .063f, .038f}, iron, STEEL);
                }
            for (int i : {-1, 1}) {
                if (detail && (sport || kind == TOWNCAR)) {
                    box({.633f * i, lamp, .032f}, {.389f, .18f, .061f}, black);
                    for (int j = 0; j < 2; j++) {
                        V source((.516f + .184f * j) * i, lamp, .061f);
                        tube(source, source + Z * .006f, .083f, chrome, 14, STEEL);
                        tube(source + Z * .006f, source + Z * .02f, .065f, milk, 14, LIT);
                    }
                    box({.811f * i, lamp, .058f}, {.062f, .134f, .034f}, amber, LIT);
                    box({.692f * i, .296f, .062f}, {.134f, .065f, .021f}, lemon, LIT);
                    continue;
                }
                box({.63f * i, lamp, .033f}, {.407f, .192f, .06f}, ink);
                box({.611f * i, lamp, .066f}, {.318f, .141f, .024f}, milk, LIT);
                box({.808f * i, lamp, .063f}, {.064f, .15f, .036f}, amber, LIT);
                box({.669f * i, .302f, .066f}, {.142f, .066f, .018f}, sport ? lemon : steel, LIT);
                if (detail)
                    for (int j = -2; j <= 2; j++)
                        box({.61f * i + j * .056f, lamp, .081f}, {.006f, .12f, .007f}, steel, STEEL);
            }
        }
        if (detail || end < 0) {
            float y = end < 0 ? .488f : .419f;
            box({0, y, .064f}, {.468f, .173f, .036f}, ink);
            box({0, y, .087f}, {.434f, .143f, .013f}, color(0xffb735));
            if (detail) {
                label(fmt("CS %d", 990 + kind), {0, y - .012f, .099f}, .368f, .076f, ink);
                box({0, y + .052f, .098f}, {.418f, .019f, .011f}, iron);
            }
        }
    }
    if (van && detail && !medic)
        for (int j = -2; j <= 2; j++) {
            box({s.frontGlass - .047f, roof + .044f, j * .361f}, {.126f, .041f, .092f}, amber, LIT);
        }
    if (medic) {
        // Front light bar plus rear corner beacons. Red and white alternate.
        box({s.frontGlass - .16f, roof + .075f, 0}, {.3f, .09f, 1.5f}, ink);
        for (int i : {-1, 1}) {
            bool lit = flashing && strobe == i;
            V c = i > 0 ? white : ems;
            box({s.frontGlass - .16f, roof + .17f, i * .38f}, {.29f, .13f, .68f}, lit ? c * 1.7f : c * .62f,
                lit ? LIT : STEEL);
            if (lit)
                orb({s.frontGlass - .16f, roof + .22f, i * .6f}, {.17f, .08f, .16f}, mix(c, white, .39f), 7, 5,
                    SPARK);
            bool back = flashing && strobe == -i;
            box({-2.12f, roof - .05f, i * .78f}, {.1f, .14f, .14f}, back ? ems * 1.7f : ems * .6f,
                back ? LIT : STEEL);
        }
        if (detail) box({s.frontGlass - .16f, roof + .19f, 0}, {.3f, .1f, .07f}, milk, STEEL);
    }
    if (swat) {
        // Armoured body over the panel-van shell: taller, slab-sided and
        // black, with a red/blue bar on the roof and white door stripe.
        box({0, (roof + .04f) * .5f + .21f, 0}, {2.43f, .78f, 1.39f}, color(0x12141a), ENAMEL);
        box({0, .9f, 0}, {4.5f, .07f, 1.42f}, color(0x272b33), STEEL);
        for (int side : {-1, 1}) {
            box({0, .63f, 1.402f * side}, {3.4f, .17f, .012f}, white, ENAMEL);
            if (detail) {
                Frame tag(at({-.2f, .63f, 1.412f * side}) * ry(side > 0 ? 0 : PI));
                label("SWAT", {}, .9f, .13f, ink, DECAL, heavy);
            }
        }
        box({s.frontGlass - .1f, roof + .23f, 0}, {.38f, .11f, 1.5f}, ink);
        for (int i : {-1, 1}) {
            bool lit = flashing && strobe == i;
            V c = i > 0 ? color(0x1b70fe) : red;
            box({s.frontGlass - .1f, roof + .35f, i * .39f}, {.36f, .16f, .7f}, lit ? c * 1.7f : c * .6f,
                lit ? LIT : STEEL);
            if (lit) orb({s.frontGlass - .1f, roof + .41f, i * .61f}, {.19f, .09f, .18f}, mix(c, white, .4f),
                         7, 5, SPARK);
        }
        if (detail) box({s.frontGlass - .1f, roof + .37f, 0}, {.38f, .12f, .08f}, milk, STEEL);
    }
    if (cab) {
        box({0, roof + .065f, 0}, {.654f, .093f, .774f}, ink);
        box({0, roof + .198f, 0}, {.486f, .213f, .684f}, milk, LIT);
        if (detail)
            for (int i : {-1, 1}) {
                Frame sign(at({i * .25f, roof + .198f, 0}) * ry(i * PI * .5f));
                label("TAXI", {}, .564f, .113f, ink);
            }
    }
    if (cop) {
        box({-.071f, roof + .097f, 0}, {.341f, .092f, 1.433f}, ink);
        for (int i : {-1, 1}) {
            bool lit = flashing && strobe == i;
            V c = i > 0 ? color(0x1b70fe) : red;
            box({-.069f, roof + .193f, i * .387f}, {.331f, .138f, .684f}, lit ? c * 1.7f : c * .62f,
                lit ? LIT : STEEL);
            if (lit) orb({-.069f, roof + .24f, i * .612f}, {.178f, .081f, .17f}, mix(c, white, .39f), 7, 5, SPARK);
            if (detail) box({-.069f, roof + .207f, i * .31f}, {.343f, .119f, .077f}, milk, STEEL);
        }
        if (detail) tube({-1.74f, .91f, .743f}, {-1.891f, 2.218f, .762f}, .014f, black, 6);
    }
}

void makeTire(int kind, bool close) {
    bool sport = kind == COUPE || kind == CONVERTIBLE;
    float width = sport ? .137f : .121f, rim = sport ? .239f : .209f;
    int sides = close ? 28 : 12;
    V tread = color(0x151822), sidewall = color(0x262935), chrome = color(0xc0c9d1);
    V rimColor = kind == PATROL || kind == VAN || kind == AMBULANCE ? iron : sport ? color(0xb9b9c2) : chrome;
    tube(-Z * width, Z * width, tire - .014f, tread, sides, RUBBER);
    if (close) {
        for (int i : {-1, 1}) {
            Frame face(at(Z * (i * (width - .018f))));
            ring({}, tire - .029f, .029f, sidewall, RUBBER, 32, 7);
        }
        for (int i = -2; i <= 2; i++)
            tube(Z * (i * .042f - .017f), Z * (i * .042f + .017f), tire, tread, 26, RUBBER, false);
        ring(Z * (width + .001f), tire - .061f, .006f, iron, RUBBER, 30, 5);
        ring(Z * (width + .004f), rim, .013f, chrome, STEEL, 26, 6);
        tube(Z * width, Z * (width + .003f), rim - .012f, black, 24);
        tube(Z * (width + .004f), Z * (width + .007f), rim * .68f, iron, 20, STEEL);
        int count = sport ? 5 : kind == VAN ? 6 : 8;
        for (int i = 0; i < count; i++) {
            Frame spoke(at(Z * (width + .014f)) * rz(TAU * i / count));
            quad({.021f, -.025f, 0}, {rim, -.041f, 0}, {rim, .024f, 0}, {.022f, .018f, 0}, rimColor, STEEL, Z);
            if (sport)
                quad({.095f, .009f, 0}, {rim, .042f, 0}, {rim, .066f, 0}, {.074f, .009f, 0}, rimColor, STEEL, Z);
            if (sport) box({.068f, .183f, -.014f}, {.052f, .011f, .01f}, red);
        }
        for (int i = 0; i < 5; i++) {
            V a(cosf(i * TAU / 5) * .049f, sinf(i * TAU / 5) * .049f, width + .017f);
            tube(a, a + Z * .012f, .008f, ink, 6);
        }
        tube(Z * (width + .016f), Z * (width + .028f), .037f, steel, 10, STEEL);
        tube(Z * (width + .029f), Z * (width + .03f), .026f, sport ? red : black, 10, STEEL);
    } else
        tube(Z * width, Z * (width + .01f), rim, rimColor, 10, STEEL);
}

}  // namespace

void VehiclePart::prepare() {
    if (!placement) {
        glGenBuffers(1, &placement);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, placement);
        static_assert(sizeof(Basis) == 4 * sizeof(V));
        for (int i = 0; i < 4; ++i) {
            glEnableVertexAttribArray(4 + i);
            glVertexAttribPointer(4 + i, 3, GL_FLOAT, GL_FALSE, sizeof(Basis),
                                  (void*)(intptr_t(i * sizeof(V))));
            glVertexAttribDivisor(4 + i, 1);
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, placement);
    glBufferData(GL_ARRAY_BUFFER, poses.size() * sizeof(Basis), poses.data(), GL_STREAM_DRAW);
}

namespace {

void skinCar(const Mesh& source, const Offsets& offsets, vector<Vertex>& dst, const Basis& transform) {
    size_t start = dst.size();
    // Subdivide long edges on a damaged shell so a bumper or grille with just
    // two original endpoints can bend in the middle. Keep metal seams aligned.
    auto mapVertex = [&](Vertex v) {
        V d = warp(offsets, v.p);
        float crush = limit((len(d) - .045f) * 2.76f);
        if (v.mat == ENAMEL || v.mat == STEEL) v.c = mix(v.c, iron, crush * .43f);
        if (v.mat == LIT && crush > .51f) {
            v.mat = STEEL;
            v.c *= .16f;
        }
        dst.push_back({transform.pos(v.p + d), transform.dir(v.n), v.c, v.mat});
    };
    auto split = [&](auto&& self, Vertex a, Vertex b, Vertex c, int budget) -> void {
        if (budget) {
            float u = dot(a.p - b.p, a.p - b.p), v = dot(c.p - b.p, c.p - b.p), w = dot(a.p - c.p, a.p - c.p);
            if (max(u, max(v, w)) > .087f) {
                if (v >= u && v >= w) {
                    std::swap(a, b);
                    std::swap(b, c);
                } else if (w > u) {
                    std::swap(a, c);
                    std::swap(b, c);
                }
                Vertex m = a;
                m.p = (a.p + b.p) * .5f;
                m.n = unit(a.n + b.n);
                self(self, a, m, c, budget - 1);
                self(self, m, b, c, budget - 1);
                return;
            }
        }
        mapVertex(a);
        mapVertex(b);
        mapVertex(c);
    };
    for (size_t i = 0; i < source.v.size(); i += 3) split(split, source.v[i], source.v[i + 1], source.v[i + 2], 6);
    for (size_t i = start; i < dst.size(); i += 3) {
        auto& a = dst[i];
        auto& b = dst[i + 1];
        auto& c = dst[i + 2];
        V n = unit(cross(b.p - a.p, c.p - a.p));
        if (dot(n, n) > .6f && a.mat != RUBBER) a.n = b.n = c.n = n * sign(dot(n, a.n));
    }
}

}  // namespace

void queueBent(const VehiclePart& source, const std::shared_ptr<const Offsets>& dent) {
    static BentPanel cache[24];
    static uint64_t tick = 0;
    BentPanel* slot = nullptr;
    for (auto& b : cache) {
        if (b.shell == &source && b.dent == dent) {
            b.age = ++tick;
            b.panel.queue();
            return;
        }
        if (b.panel.poses.empty() && (!slot || b.age < slot->age)) slot = &b;
    }
    if (!slot) {
        // More distinct wrecks visible at once than fit in the pool.
        skinCar(source, *dent, out->v, base);
        return;
    }
    slot->shell = &source;
    slot->dent = dent;
    slot->age = ++tick;
    skinCar(source, *dent, slot->panel.v, {});
    slot->panel.upload(true);
    slot->panel.queue();
}

void car(V p, V dir, int kind, const Chassis& rig, float time, bool chase, bool braking,
         float distance, float door, bool swat, int paint) {
    static VehiclePart shells[shellKinds][4][2][2][3], wheels[shellKinds][2], swatShells[2][2][3];
    Frame local(facing(p, dir));
    int lamp = chase ? (sinf(time * 23) > 0 ? 1 : -1) : 0;
    bool close = distance < 27, detail = distance < 43;
    {
        Frame floor(rz(slopeAngle(p, dir)));
        blob({0, .016f, 0}, 2.91f, 1.35f);
        if (chase)
            blob({.21f, .026f, 1.33f * lamp}, 3.46f, 1.54f,
                 (lamp > 0 ? (kind == AMBULANCE ? white : color(0x287dff)) : red) * 1.35f);
    }
    {
        Frame suspension(at(Y * rig.rise) * rz(rig.pitch) * rx(rig.roll));
        // The armoured SWAT van is the same van shell, stretched a little and
        // painted black with a light bar (#16). The reserved paint index
        // (#31, see kSwatPaint) selects it too, so a stolen SWAT van driven
        // by the player — whose draw path passes swat=false — stays black,
        // armoured and bulked instead of reverting to a panel van.
        bool armoured = swat || (kind == VAN && paint == kSwatPaint);
        int variants = paintChoices(kind);
        int variant = paint < 0 ? 0 : paint >= variants ? variants - 1 : paint;
        auto& shell = armoured ? swatShells[detail][braking][lamp + 1]
                               : shells[shellIndex(kind)][variant][detail][braking][lamp + 1];
        float bulkScale = armoured ? 1.1f : kind == TRUCK ? 1.18f : 1.f;
        Frame bulk(bulkScale != 1.f ? Basis{{}, X * bulkScale, Y * bulkScale, Z * bulkScale} : Basis{});
        instance(
            shell, [&] { makeShell(kind, detail, braking, chase || armoured, lamp, armoured, variant); }, &rig);
        if (kind == PATROL && abs(door) > .001f) {
            float side = sign(door);
            // Cover the fixed panel with the shadow of the cabin and swing a
            // separate door about the A-pillar, under the car's suspension.
            box({.355f, .609f, .982f * side}, {1.072f, .701f, .023f}, ink);
            quad({-.18f, .94f, .976f * side}, {.89f, .94f, .976f * side}, {.61f, 1.426f, .777f * side},
                 {-.18f, 1.426f, .777f * side}, ink);
            Frame swing(at({.893f, 0, .996f * side}) * ry(door * 1.29f));
            box({-.54f, .609f, 0}, {1.08f, .679f, .065f}, white, ENAMEL);
            box({-.54f, .4f, .039f * side}, {1.08f, .092f, .018f}, color(0x234682));
            box({-.54f, .635f, -.059f * side}, {1.05f, .595f, .069f}, color(0x344153));
            box({-.613f, .67f, -.12f * side}, {.495f, .052f, .121f}, ink);
            box({-.928f, .854f, .051f * side}, {.187f, .043f, .038f}, ink);
            V a(-1.056f, .949f, 0), b(-.02f, .949f, 0), d(-1.056f, 1.427f, -.112f * side),
                c(-.293f, 1.427f, -.112f * side);
            quad(a, b, c, d, color(0x486a83), GLASS);
            for (auto edge : {std::pair<V, V>{a, d}, {d, c}, {c, b}, {b, a}})
                tube(edge.first, edge.second, .025f, ink, 6);
            Frame decal(at({-.535f, .672f, .04f * side}) * ry(side > 0 ? 0 : PI));
            label("POLICE", {}, .845f, .154f, ink, DECAL, heavy);
        }
        if (kind == AMBULANCE && door > .001f) {
            // Rear doors swing out about the body corners; a lit cabin behind.
            box({-2.2f, 1.13f, 0}, {.05f, 1.5f, 1.6f}, color(0xd9e2e6) * 1.4f, LIT);
            for (int side : {-1, 1}) {
                Frame swing(at({-2.27f, 0, .9f * side}) * ry(-side * door * 1.9f));
                box({0, 1.13f, -.42f * side}, {.06f, 1.5f, .84f}, color(0xf3f1ea), ENAMEL);
                box({-.035f, .62f, -.42f * side}, {.02f, .16f, .84f}, color(0xc8202a));
                box({-.035f, 1.42f, -.42f * side}, {.02f, .5f, .62f}, color(0x1d324c), AUTO_GLASS);
            }
        }
        if (rig.dent && close) {
            const auto& s = silhouetteOf(kind);
            // Fractures are attached to the glass and follow cage deformation.
            for (int side : {-1, 1}) {
                float strength = 0, hitZ = 0;
                for (int i = -2; i <= 2; i++) {
                    float compression = -side * rig.deformation({2.25f * side, .59f, .47f * i}).x;
                    if (compression > strength) {
                        strength = compression;
                        hitZ = .47f * i;
                    }
                }
                if (strength < .251f) continue;
                float x = side > 0 ? s.frontPost : s.rearPost, roofX = side > 0 ? s.frontGlass : s.rearGlass;
                V glassBase(x, s.belt, 0), along = unit(V(roofX - x, s.roof - s.belt, 0));
                V normal = unit(cross(along, Z)) * side;
                auto onGlass = [&](float a, float b) {
                    V point = glassBase + along * a + Z * b;
                    return point + rig.deformation(point) + normal * .023f;
                };
                float reach = min(.293f, strength * .52f);
                float h = .253f, z = limit(hitZ * .64f - .148f, -.414f, .414f);
                for (int i = 0; i < 9; i++) {
                    float a = i * 2.39996f;
                    V prev = onGlass(h, z);
                    for (int j = 1; j <= 4; j++) {
                        float r = reach * j * .24f * (.75f + .24f * cosf(i * 4.13f));
                        float t = a + .11f * sinf(i * 4.7f + j * 9.34f);
                        V next = onGlass(h + cosf(t) * r, z + sinf(t) * r);
                        tube(prev, next, .0039f, steel, 4, STEEL, false);
                        if (j == 2 && i % 2 == 0)
                            tube(next, onGlass(h + cosf(a + .45f) * r * 1.62f, z + sinf(a + .45f) * r * 1.62f),
                                 .0029f, milk, 4, STEEL, false);
                        prev = next;
                    }
                }
            }
        }
        if (rig.flash > 0) {
            float t = 1 - rig.flash / .47f;
            for (int i = 0; i < 32 * rig.energy; i++) {
                V scatter(sinf(i * 11.56f), abs(cosf(i * 7.18f)) * .98f, sinf(i * 3.72f));
                V q = rig.hit + scatter * (t * 2.6f) - Y * (1.77f * t * t);
                q.y = max(.048f, q.y);
                if (i % 3)
                    tube(q, q + scatter * (.20f * (1 - t)), .013f * (1 - t), mix(lemon, red, t), 4, SPARK);
                else {
                    Frame flake(at(q) * ry(t * 13 + i) * rz(i + 11 * t));
                    box({}, {.076f, .029f, .058f}, i % 2 ? iron : steel, STEEL);
                }
            }
        }
    }
    for (int j = 0; j < 4; j++) {
        int end = j < 2 ? -1 : 1, side = j % 2 ? 1 : -1;
        V w(end * axle, tire + rig.travel[j], side * trackHalf);
        V deformation = rig.deformation({w.x, .42f, w.z});
        w += deformation.flat() * .36f;
        if (close) {
            blob({w.x, w.y - tire + .013f, w.z}, .49f, .285f);
            V hub = w - Z * (side * .145f);
            tube(hub, hub - Z * (side * .381f) + Y * (rig.rise - rig.travel[j]), .055f, iron, 6, STEEL);
        }
        Basis wheel = at(w) * ry(-rig.wheelAngle(j) - deformation.z * .21f) * rx(deformation.x * .13f * side) *
                      rz(-rig.spin[j]);
        wheel.z *= side;
        Frame tireFrame(wheel);
        instance(wheels[shellIndex(kind)][close], [&] { makeTire(kind, close); });
    }
}
