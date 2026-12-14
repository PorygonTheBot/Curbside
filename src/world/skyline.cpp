#include "world/skyline.h"

#include "platform/gl.h"
#include "render/palette.h"
#include "render/text.h"
#include "world/city.h"
#include "world/landmarks.h"
#include "world/midtown_props.h"
#include "world/props.h"
#include "world/terrain.h"

Skyline skyline;

void Skyline::upload() {
    for (auto& t : areas)
        if (t.shell.v.size()) {
            vertices += t.shell.v.size();
            t.shell.upload();
        }
}

void Skyline::prepare(V p) {
    if (areas.empty()) return;
    for (int i = 0; i < int(areas.size()); i++) {
        auto& t = areas[i];
        float x = 96 * (i % W) - 912 - p.x, z = -48 - 96 * (i / W) - p.z;
        float d = x * x + z * z;
        if (d < 168 * 168 && !t.loaded) {
            t.loaded = true;
            buildDetail(t);
            if (t.detail.v.size()) t.detail.upload();
        } else if (d > 259 * 259 && t.loaded) {
            t.loaded = false;
            if (t.detail.vao) {
                glDeleteVertexArrays(1, &t.detail.vao);
                glDeleteBuffers(1, &t.detail.buffer);
                t.detail = {};
            }
        }
    }
}

void Skyline::draw(V p, V eye, V f, int pass) {
    if (areas.empty()) return;
    float dist = pass == 2 ? 420 : pass ? 330 : eye.y > 65 ? 1050 : 730;
    for (int iz = row(p.z + dist); iz <= row(p.z - dist); iz++)
        for (int ix = col(p.x - dist); ix <= col(p.x + dist); ix++) {
            auto& t = areas[ix + iz * W];
            V d(96 * ix - 912 - eye.x, 0, -48 - 96 * iz - eye.z);
            float l = dot(d, d);
            if (pass != 2 && (l > dist * dist || dot(d, f) < -115.f)) continue;
            t.shell.draw();
            if (t.loaded && l < (pass == 1 ? 144 * 144 : 183 * 183)) t.detail.draw();
        }
}

namespace {

uint32_t mixBits(uint32_t q) {
    q ^= q >> 16;
    q *= 0x7feb352du;
    q ^= q >> 15;
    q *= 0x846ca68bu;
    return q ^ (q >> 16);
}

bool theater(V p) {
    return p.z < -2370 && p.z > -2940 && abs(p.x - 850) < 130;
}

void mtCorner(V p, V f, string street) {
    Frame local(facing(p, f));
    V metal = color(0x425261);
    tube({}, Y * 5.36f, .069f, metal, 6);
    tube(Y * 5.36f, Y * 5.36f + Z * 2.57f, .051f, metal, 6);
    box({0, 4.96f, 2.37f}, {.32f, .91f, .34f}, color(0xca7717));
    for (int j = 0; j < 3; j++) {
        box({0, 5.19f - .23f * j, 2.187f}, {.24f, .214f, .038f}, ink);
        orb({0, 5.19f - .23f * j, 2.157f}, {.082f, .082f, .031f}, j == 2 ? mint : iron, 6, 3,
            j == 2 ? LIT : PAINT);
    }
    float w = limit(street.size() * .178f + .34f, 1.5f, 3.2f);
    box({0, 3.43f, 0}, {w, .386f, .11f}, color(0x116449));
    for (float s : {-1.f, 1.f}) {
        Frame reverse(ry(s * PI * .5f + PI * .5f));
        label(street, {0, 3.43f, .062f}, w - .167f, .211f, milk, DECAL, heavy);
    }
    box({0, 2.59f, 0}, {1.22f, .282f, .138f}, ink);
    label("ONE WAY", {-.09f, 2.59f, .073f}, .846f, .136f, milk);
    tri({.39f, 2.48f, .074f}, {.55f, 2.585f, .074f}, {.39f, 2.71f, .074f}, milk);
}

void mtTree(float size) {
    V trunk = color(0x56443c);
    box({0, .021f, 0}, {1.24f, .048f, 1.24f}, iron, STEEL);
    taper(Y * .04f, Y * 3.42f, .132f * size, .071f, trunk, 7, BARK);
    for (int i = 0; i < 5; ++i) {
        V d = forward(2.4f * i);
        V a = Y * (2.31f + i * .22f), b = Y * (3.13f + i * .302f) + d * size;
        tube(a, b, .065f, trunk, 5, BARK);
        orb(b + Y * .48f, V(1.41f, 1.312f, 1.56f) * size, mix(color(0x58723e), color(0xbac04f), rnd(.04f, .8f)), 6,
            4, LEAVES, false);
    }
}

// Alternate the low-rise shopfronts with brick walk-ups, office arcades,
// theater marquees and the brass revolving doors of the larger towers.
void streetFront(float w, int bin, int seed, V p, float height) {
    V brass = color(0xcdab63), stone = color(0xc1b5a4), slate = color(0x323445), glass = color(0x354658);
    int k = seed % 19;
    bool show = theater(p) && k % 4 == 0;
    bool office = height > 53 && k < 12;
    bool stoop = height < 31 && k < 8 && p.x < 729;
    if (stoop) {
        int side = seed % 2 ? 1 : -1;
        float atDoor = w * .21f * side;
        box({atDoor, 2.34f, .112f}, {2.04f, 3.31f, .35f}, stone);
        box({atDoor, 2.1f, .31f}, {1.45f, 2.93f, .092f}, color(0x583a32));
        for (float j : {-1.f, 1.f}) {
            box({atDoor + j * .322f, 2.9f, .4f}, {.414f, .58f, .1f}, glass, GLASS);
            box({atDoor + j * .14f, 1.99f, .446f}, {.064f, .19f, .079f}, brass, STEEL);
        }
        for (int i = 0; i < 5; i++)
            box({atDoor, .084f + .166f * i, .21f + (4 - i) * .26f}, {2.08f, .168f, .627f}, stone, STONE);
        for (float j : {-1.f, 1.f}) {
            for (int i = 0; i < 6; i++)
                tube({atDoor + j, .19f * i, .36f + (5 - i) * .263f},
                     {atDoor + j, .856f + .19f * i, .36f + (5 - i) * .263f}, .027f, iron, 5);
            tube({atDoor + j, .84f, 1.695f}, {atDoor + j, 1.86f, .291f}, .052f, iron, 6);
        }
        box({atDoor, 3.87f, .26f}, {2.55f, .19f, .77f}, stone, STONE);
        label(fmt("%03d", bin % 850 + 3), {atDoor, 3.807f, .654f}, .531f, .163f, ink);
        return;
    }
    if (!show && !office && k > 2) {
        storefront(w, seed % 20, seed / 19);
        return;
    }
    box({0, 2.1f, .03f}, {w, 4.2f, .13f}, slate);
    int n = max(2, int(w / 1.67f));
    for (int j = 0; j < n; j++) {
        float x = w * ((j + .5f) / n - .5f);
        box({x, 1.81f, .141f}, {w / n - .086f, 3.58f, .084f}, glass, GLASS);
        box({x, 2.78f, .221f}, {w / n, .046f, .082f}, brass, STEEL);
        if (show || k < 2) {
            box({x, .97f, .211f}, {.043f, .49f, .044f}, brass, STEEL);
            if (j == 0 || j + 1 == n) {
                box({x, 1.55f, .277f}, {w / n * .8f, 2.05f, .082f}, color(shopInk[(seed + j) % 20]));
                label("99", {x, 1.76f, .325f}, .81f, .643f, milk, LIT, heavy);
            }
        }
    }
    for (int j : {-1, 1}) box({j * w * .473f, 2.24f, .266f}, {w * .053f, 4.5f, .593f}, stone, STONE);
    if (show) {
        box({0, 3.61f, 1.06f}, {w - .36f, 1.49f, 2.47f}, color(0x942035));
        box({0, 3.61f, 2.31f}, {w - .65f, 1.04f, .079f}, milk, LIT);
        const char* names[] = {"WINTER GARDEN", "NEW AMSTERDAM", "PALACE", "BROADWAY", "THE LYRIC", "42ND STREET"};
        label(names[seed % 6], {0, 3.79f, 2.36f}, w * .71f, .371f, ink, DECAL, heavy);
        label("TONIGHT   8 PM", {0, 3.349f, 2.36f}, w * .41f, .21f, ink, DECAL, signage);
        for (float x = -w * .44f; x < w * .45f; x += .42f)
            for (int j : {-1, 1}) face({x, 3.61f + j * .613f, 2.337f}, X * .07f, Y * .072f, lemon, LIT);
    } else {
        tube({0, .119f, .761f}, {0, 2.86f, .761f}, .061f, brass, 6, STEEL);
        for (int j : {-1, 1}) {
            box({j * .51f, 1.42f, .761f}, {1, 2.71f, .07f}, glass, GLASS);
            box({j * 1.12f, 1.42f, .761f}, {.054f, 2.87f, 1.36f}, glass, GLASS);
            box({j * 1.12f, 1.42f, 1.44f}, {.074f, 2.86f, .074f}, brass, STEEL);
        }
        taper({0, 2.81f, .76f}, {0, 3.f, .76f}, 1.48f, 1.48f, brass, 14, STEEL);
        box({0, 3.926f, .54f}, {w - .28f, .862f, 1.45f}, ink);
        const char* offices[] = {"METROPOLITAN", "WALL ST TRUST", "PACIFIC HOUSE", "MANHATTAN",
                                 "THE REGENT",   "ROYAL HOTEL",   "TOWER",         "SIXTY WEST",
                                 "LINCOLN",      "OLYMPIA",       "CITY FINANCE",  "CENTRAL BANK"};
        string title = k % 3 ? offices[(seed / 3) % 12] : fmt("%03d   /   NEW YORK", 100 + bin % 800);
        label(title, {0, 3.938f, 1.275f}, w * .754f, .341f, brass, DECAL, signage);
        box({0, 3.56f, 1.266f}, {w - .28f, .036f, .056f}, lemon, LIT);
    }
}

}  // namespace

void Skyline::buildDetail(Sector& t) {
    auto state = dice;
    out = &t.detail;
    for (auto& a : t.fronts) {
        dice.seed(a.seed);
        Frame local(facing(a.p, a.f));
        int count = std::max(1, int(roundf(a.w / 11.5f)));
        for (int i = 0; i < count; ++i) {
            float w = a.w / count;
            Frame spot(at(X * ((i - (count - 1) * .5f) * w) + Y * .105f));
            streetFront(w, a.id, (a.seed / 11 + 7919 * i), a.p, a.h);
        }
        if (!theater(a.p) && a.h > 15 && a.h < 48 && (a.seed % 4 == 0))
            fireEscape(0, 5.06f, min(7, int(a.h / 3.38f) - 1));
    }
    for (auto i : t.furniture) {
        auto& a = ny.props[i];
        dice.seed(a.seed);
        if (a.style == 11) {
            mtCorner(a.p, a.f, a.lines);
            continue;
        }
        Frame local(facing(a.p, a.f));
        if (a.style == 10)
            mtTree(.768f + a.seed * .021f);
        else if (a.style == 12) {
            tube(Y * .04f, Y * 7.12f, .083f, iron, 7, STEEL);
            tube(Y * 7.12f, Y * 7.75f + Z * 1.3f, .054f, iron, 6, STEEL);
            box(Y * 7.75f + Z * 1.48f, {.36f, .2f, .84f}, iron);
            box(Y * 7.643f + Z * 1.48f, {.342f, .033f, .761f}, milk, LIT);
        } else if (a.style == 9)
            mtSubway(a.lines);
        else
            mtProp(a.style, a.seed);
    }
    out = &town;
    dice = state;
}

namespace {

// The lit panel and its dark surround share edges. No hidden front wall is
// left behind the LEDs to poke through at grazing angles or down the avenue.
void mtPanel(float w, float h, float depth, float rimX, float rimY, V tint, int material) {
    V x = X * (w * .5f), y = Y * (h * .5f), z = Z * (depth * .5f);
    V a = x + X * rimX, b = y + Y * rimY;
    face(-z, b, a, black, STEEL);
    for (float side : {-1.f, 1.f}) {
        face(a * side, b * side, z, black, STEEL);
        face(b * side, z * side, a, black, STEEL);
        face(z + (a + x) * (.5f * side), X * (rimX * .5f), b, black, STEEL);
        face(z + (b + y) * (.5f * side), x, Y * (rimY * .5f), black, STEEL);
    }
    face(z, x, y, tint, material);
}

// South-facing marquee lettering is built from the same type as the HUD.
// LED signs use a dot-mask material; their strips scroll with game time.
void mtBillboards(V p, float w, float h, int bin) {
    if (w < 5.9f || h < 8 || p.x < 730 || p.x > 995) return;
    float front = w;
    int cols = std::clamp(int(w / 13.f), 1, 7);
    int seed = mixBits(bin * 3 + int(w * 7)) & 65535;
    const char* words[] = {"AEROWAVE", "TURBO",       "GROOVE",   "MIRAGE", "NEW YORK", "PULSE",
                           "DROP IN",  "METRO 99",    "BLITZ",    "VOLT",   "VIVA",     "FRESH",
                           "RADIO",    "CITY LIGHTS", "BROADWAY", "NITRO",  "B-SIDE",   "STAR"};
    const char* slug[] = {"WORLD TOUR",    "MOTOR SPORT",   "TICKETS ON SALE", "CALL NOW",    "LIVE ON STAGE",
                          "GET CONNECTED", "RIDE THE CITY", "BASS FM",         "COLA",        "DIGITAL",
                          "ON BROADWAY",   "THE ORIGINAL",  "104.3 FM",        "THE MUSICAL", "TONIGHT",
                          "FAST FORWARD",  "NEW ALBUM",     "IN CINEMAS"};
    unsigned paint[] = {0x1269bf, 0xcf1527, 0x52288e, 0x126853, 0xb5223b, 0xf5b223, 0x112442, 0x094dac, 0xed232b,
                        0x1b293e, 0xc51269, 0x028889, 0xf36622, 0x341862, 0x981737, 0x152478, 0x0080ab, 0x201e45};
    float signW = front / cols;
    float start = bin == 1022581 ? 4.63f : 6.4f;
    int tiers = bin == 1022581 ? 8 : std::clamp(int((h - start) / 7), 1, 3);
    for (int i = 0; i < cols; i++) {
        float y = start;
        for (int k = 0; k < tiers; k++) {
            int ix = (seed + 7 * i + 5 * k) % 18;
            float height = min(h - y - .15f, signW * (k == 0 ? .65f : ix % 3 == 1 ? 1.23f : .97f));
            if (height < 2.45f) break;
            float W = signW - .42f, H = height - .27f;
            Frame sign(at({signW * (i + .5f - cols * .5f), y + height * .5f, .6f}));
            V bg = color(paint[ix]), c = ix % 5 == 2 ? lemon : milk;
            if (ix == 5) c = ink;
            mtPanel(W, H, .78f, .145f, .115f, bg, 25);
            for (int j : {-1, 1}) {
                box({0, H * .486f * j, .451f}, {W, .088f, .08f}, j < 0 ? lemon : milk, LIT);
                if (k == 0)
                    for (float x = -W * .46f; x < W * .47f; x += .64f)
                        face({x, .461f * H * j, .49f}, X * .083f, Y * .082f, lemon, LIT);
            }
            float wt = min(W * .9f, H * 1.98f);
            if (ix % 3 == 0) {
                // Only the badge tilts. Keep the headline in the panel's own coordinates.
                {
                    Frame disk(at({-.26f * W, .08f * H, .454f}) * rz(.26f));
                    float rr = min(W * .18f, H * .297f);
                    tube({}, Z * .07f, rr, milk, 22, LIT);
                    tube(Z * .07f, Z * .125f, .85f * rr, bg * .74f, 22, 25);
                    label(ix == 0   ? "A"
                          : ix == 9 ? "V"
                                    : "99",
                          {0, 0, .19f}, rr * 1.29f, rr * 1.09f, c, LIT, heavy);
                }
                label(words[ix], {W * .2f, H * .075f, .516f}, W * .482f, min(.177f * H, W * .12f), c, LIT, heavy);
            } else {
                if (k > 0) {
                    float rr = min(W * .197f, H * .222f);
                    Frame logo(at({0, .209f * H, .46f}) * rz(-.23f));
                    if (ix % 2) {
                        for (int j : {-1, 0, 1})
                            box({j * rr * .68f, 0, 0}, {.35f * rr, rr * (1.4f - .4f * j), .064f}, c, LIT);
                    } else {
                        tube({}, Z * .04f, rr, lemon, 18, LIT);
                        tube(Z * .04f + X * .18f * rr, Z * .06f + X * .18f * rr, rr * .76f, bg, 19, 25);
                    }
                }
                label(words[ix], {0, (k ? -.113f : .07f) * H, .47f}, wt * .96f,
                      min(H * (k ? .178f : .279f), W * .19f), c, LIT, heavy);
            }
            label(slug[ix], {0, -.305f * H, .476f}, W * .69f, min(.092f * H, W * .072f), c, LIT, micro);
            y += height;
        }
    }
    if (bin != 1022581 && w > 9) {
        Frame ticker(at({0, 5.26f, .829f}));
        mtPanel(w * .972f, .822f, 1.22f, .014f * w, .079f, lemon, 26);
    }
}

// Broadway ground-level detail and public freestyle spots.
void mtPlazas() {
    auto run = [](V p, V f, float w, float h) {
        ramp(p, f, w, {{0, .111f}, {3.46f, h}, {4.44f, h}, {7.9f, .111f}}, 1);
        V side = rightOf(f);
        for (float j : {-1.f, 1.f}) {
            V a = p + side * (w * .5f + 1.55f) * j + f * 2.2f + Y * .81f;
            addRail(a, a + f * 8.24f);
        }
    };
    for (V p : {V(1233, 0, -2355), V(1825, 0, -478), V(1492, 0, -1025), V(1145, 0, -3814), V(-555, 0, -2035),
                V(2710, 0, -1183), V(2615, 0, -2732), V(290, 0, -1493), V(1407, 0, -2724)}) {
        skyline.atPoint(p);
        for (int j = 0; j < 36; j++) {
            V a = p + forward(j * 2.39996f) * (2.25f * sqrtf(j));
            if (!ny.edge(a, 8) || !ny.pavement(a) || ny.obstacle(a, 4.75f, 0) || ny.obstacle(a + X * 7, 4.75f, 0))
                continue;
            run(a, X, 4.2f, 1.27f);
            break;
        }
    }
    // Flagpoles, paths, lawn trees and benches stay on the park parcels.
    for (auto& s : ny.shapes)
        if (s.type == 4) {
            V mid = (s.lo + s.hi) * .5f, dim = s.hi - s.lo;
            if (min(dim.x, dim.z) < 13.f) continue;
            skyline.atPoint(mid);
            for (float x = s.lo.x + 3.1f; x < s.hi.x - 2.f; x += 12.f) {
                for (float z = s.lo.z + 3.5f; z < s.hi.z - 1.8f; z += 12.f) {
                    V v(x + rnd(-1.51f, 1.51f), .12f, z + rnd(-1.36f, 1.36f));
                    if (!s.inside(v) || ny.obstacle(v, 2, 0) || abs(v.x - mid.x) < 3.5f || abs(v.z - mid.z) < 3.5f)
                        continue;
                    if ((abs(v.z - mid.z) < dim.z * .345f && abs(v.x - mid.x) < dim.x * .361f) || pick(5) == 1)
                        continue;
                    skyline.place(v, X, 10, 14 + pick(16));
                    ny.solidAt(v, .47f, .47f, 5);
                    if (!pick(3)) skyline.place(v + X * 1.44f, X, 6, 4);
                }
            }
            for (V f : {X, Z}) {
                float n = f.x ? dim.x : dim.z;
                for (float t = -n * .5f + 2.1f; t < n * .5f; t += 3.1f) {
                    V a = mid + f * t;
                    if (s.inside(a)) face(a + Y * .133f, f * 1.56f, rightOf(f) * (-1.39f), color(0xc3b59c), SLAB);
                }
            }
        }
    for (auto& s : ny.shapes)
        if (s.type == 3 && s.bin == 1022581) {
            V mid = (s.lo + s.hi) * .5f;
            skyline.atPoint(mid);
            tube(mid + Y * s.h, mid + Y * (s.h + 24), .42f, steel, 8);
            orb(mid + Y * (s.h + 19), {2.4f, 2.4f, 2.4f}, milk, 15, 8, LIT);
            for (float j : {0.f, PI}) {
                Frame year(at(mid + Y * (s.h + 5.85f)) * ry(j));
                box({}, {20, 8.5f, 2.13f}, ink);
                label("1999", {0, 0, 1.12f}, 18, 6.71f, lemon, LIT, heavy);
            }
        }
    for (float x : {-88.f, -24.f, 24.f, 88.f}) {
        skyline.atPoint({x, 0, -160});
        for (int j : {-1, 1}) {
            tube({x + j * 7.f, 0, -152}, {x + j * 7.f, 7, -152}, .097f, iron, 6);
            Frame sign(at({x, 6.73f, -152}) * ry(j == 1 ? 0 : PI));
            box({}, {14.3f, 2.22f, .241f}, color(0x08644e));
            label(j == 1 ? "MIDTOWN   /   14 ST" : "DOWNTOWN   /   JERSEY", {0, .23f, .142f}, 12.8f, .79f, milk,
                  DECAL, heavy);
            label(j == 1 ? "UPTOWN     10 AVE" : "VIA HUDSON BRIDGE", {0, -.627f, .142f}, 8.38f, .356f, milk);
        }
    }
    out = &town;
}

// The East River and Hudson are framed by distant waterfronts. Continue
// the canopy beyond 59th so the northern edge reads as Central Park.
void beyondGrid() {
    std::mt19937 prior = dice;
    dice.seed(1964);
    skyline.atPoint({982, 0, -3950});
    face({982, -.43f, -4200}, Z * 401, X * 486, color(0x567545), LEAVES);
    for (int i = 0; i < 360; i++) {
        float x = rnd(555, 1410), z = rnd(-4290, -3900);
        skyline.atPoint({x, 0, z});
        orb({x, 3.2f, z}, {15, 8, 12}, mix(color(0x365338), color(0x819545), rnd()), 6, 4, LEAVES);
    }
    for (int j : {-1, 1})
        for (int i = 0; i < 480; i++) {
            float x = rnd(j < 0 ? -370 : 245, j < 0 ? 2790 : 3530), z = j < 0 ? rnd(-4490, -3912) : rnd(-89, 600);
            if (j < 0 && x > 515 && x < 1455) continue;
            V c(x, 0, z);
            skyline.atPoint(c);
            float h = rnd(19, 147);
            box(c + Y * (h * .5f - 1), {rnd(23, 61), h, rnd(15, 42)}, mix(steel, iron, rnd(.1f, .68f)),
                21 + pick(3));
        }
    for (int j = 0; j < 2; j++) {
        float z = j ? -3869.f : -125.f;
        for (int x = -450; x < 3520; x += 72) {
            if ((x < 240 && !j) || (x > 2775 && j)) continue;
            V p(x, 0, z);
            skyline.atPoint(p);
            if (j && x > 500 && x < 1440) {
                face(p - Y * .07f, Z * 86, X * 37, color(0x567746), LEAVES);
                for (int k = 0; k < 23; k++) {
                    V o = p + X * rnd(-34, 34) + Z * rnd(-50, 43);
                    float h = rnd(4.2f, 10.4f);
                    tube(o, o + Y * h, .24f, iron, 6, BARK);
                    orb(o + Y * h, {4.3f, h * .63f, 4.8f}, mix(color(0x355739), color(0x94aa42), rnd()), 7, 4,
                        LEAVES);
                }
                continue;
            }
            face(p - Y * .16f, Z * 45, X * 36.5f, color(0x827875), STONE);
            for (float a : {-21.f, 10.f}) {
                V c = p + X * a;
                float h = rnd(16, j ? 116 : 65), w = rnd(18, 30);
                box(c + Y * h * .5f, {w, h, 36}, mix(color(0x845743), steel, rnd()), 21 + pick(3));
                if (h > 63) box(c + Y * (h + 8), {w - 5, 16, 28}, steel, 22);
            }
        }
    }
    for (int side : {-1, 1}) {
        for (int i = 0; i < 52; i++) {
            float z = -230 - 70 * i;
            float x = side > 0 ? max(3120.f, 4150 + z * .87f) : min(-790.f, -692 + z * .277f);
            skyline.atPoint({x, 0, z});
            for (int j = 0; j < 4; j++) {
                float h = rnd(11, 89);
                V c(x + rnd(0, 97) * side, 0, z + 19 * j);
                box(c + Y * (h * .5f - 1), {rnd(14, 32), h, rnd(15, 28)}, mix(iron, steel, rnd(.24f, .82f)), 22);
            }
        }
    }
    for (int j = 0; j < 16; j++) {
        V p(j < 8 ? (-626.f - 30 * j) : (j < 11 ? 2796.f : 2902.f), -2.4f, -1208.f - (j % 8) * 324);
        if (ny.land(p)) continue;
        skyline.atPoint(p);
        Frame boat(facing(p, forward(j * .272f)));
        float length = (j % 3) ? 26 : 45;
        box(Y * .52f, {length, 2.8f, 8.6f}, iron, STEEL);
        box(Y * 1.84f, {length * .94f, .38f, 8.84f}, red);
        box(Y * 2.85f - X * 5, {11.2f, 3.4f, 7}, milk, 21);
        box(Y * 4.93f - X * 3, {6, 1.57f, 6.76f}, ink, GLASS);
        box(Y * 5.87f - X * 3, {6.42f, .35f, 7.21f}, milk);
        tube(Y * 5 - X * 3, Y * 11 - X * 3, .123f, iron, 7);
        for (int side : {-1, 1})
            for (int k = -4; k < 5; k++)
                orb({k * length * .098f, .69f, 4.36f * side}, {.54f, .54f, .32f}, black, 7, 4, RUBBER);
    }
    out = &town;
    dice = prior;
}

}  // namespace

void Skyline::make() {
    ny.load();
    auto old = dice;
    dice.seed(1999);
    areas.resize(W * H);
    for (auto& s : ny.shapes) {
        V mid = (s.lo + s.hi) * .5f, d = s.hi - s.lo;
        atPoint(mid);
        int bin = s.bin, seed = mixBits(bin) % 2147483647;
        bool lot = s.type == 3, park = s.type == 4;
        float h = lot ? s.h : s.type == 1 ? 0.f : park ? .124f : .105f;
        int mat = s.type == 1 ? ROAD : park ? LEAVES : SLAB;
        V col = s.type == 1 ? color(0x545562) : park ? color(0x789050) : color(0xafa8a2);
        if (s.type == 5) {
            if (!overheadStructure(s)) continue;
            float bottom = s.baseY;
            if (s.bin == 1035381) s.h = 25.94f;
            s.edges([&](V a, V b) {
                quad(a + Y * bottom, b + Y * bottom, b + Y * s.h, a + Y * s.h, steel, 23, unit(rightOf(b - a)));
            });
            for (size_t i = 0; i < s.tris.size(); i += 3) {
                V a = s.pt[s.tris[i]], b = s.pt[s.tris[i + 1]], c = s.pt[s.tris[i + 2]];
                tri(a + Y * bottom, b + Y * bottom, c + Y * bottom, iron, STEEL, -Y);
                tri(a + Y * s.h, b + Y * s.h, c + Y * s.h, steel, STONE, Y);
            }
            continue;
        }
        if (lot) {
            count++;
            bool special = false;
            float orig = h;
            h = landmark(bin, mid, d.x, d.z, h);
            special = orig != h || signatureBuilding(bin);
            unsigned colors[] = {0xb9816a, 0x995d4b, 0x936954, 0xcba789, 0xab6755, 0x865a4c, 0xa6725a,
                                 0xcea783, 0xceb89d, 0x9b7562, 0xb9b19e, 0xc3bfae, 0x9b9289, 0x9e9ba1,
                                 0x8b918e, 0xb6aca4, 0x82848b, 0x748aa1, 0x969495, 0x626674};
            int facade = special                      ? 22
                         : orig < 36 && s.year < 1960 ? 21
                         : s.year > 1955 && orig > 43 ? 23
                         : orig > 60                  ? 22
                                                      : 24;
            int index = facade == 21 ? seed % 10 : facade == 23 ? 15 + seed % 5 : 8 + seed % 8;
            V wall = color(colors[index]);
            if (bin == 1081150) {
                facade = STONE;
                wall = color(0xbab3a7);
            }
            if (bin == 1083875 || bin == 1085630) facade = 23;
            if (bin == 1022581) wall = color(0x373845);
            s.edges([&](V a, V b) {
                V edge = b - a;
                float w = len(edge);
                if (w < .001f) return;
                V f = edge / w, n = rightOf(f), c = (a + b) * .5f;
                quad(a, b, b + Y * h, a + Y * h, wall, facade, n);
                if (w < 4.5f || h < 4.85f) return;
                V check = c + n * 1.46f;
                if (ny.obstacle(check, .24f, 1) || !ny.land(check)) return;
                int id = ny.nearRoad(check, 25);
                if (id < 0) return;
                auto& lane = ny.lanes[id];
                if (dot(n, lane.a - c) < -.1f) return;
                Frame wallFrame(facing(c, f));
                if (!special && w > 4.82f && w < 182) {
                    tile(c).fronts.push_back({c, f, w, h, bin, int(mixBits(seed + int(w * 94)) % 2000000000)});
                    box({0, 4.49f, 0}, {w, .17f, .53f}, wall * .81f);
                }
                if (w > 7.5f && h > 8 && h < 88) {
                    box({0, h - .48f, 0}, {w, .34f, .63f}, wall * .82f);
                    box({0, h, 0}, {w, .29f, .79f}, wall * 1.14f);
                }
                if (theater(c) && w > 6.1f && h > 8) mtBillboards(c, w, h, bin);
            });
            mat = STONE;
            col = iron;
            if (!special && d.x > 11 && d.z > 10 && h > 15 && s.inside(mid)) {
                V roof = mid + Y * h;
                if (h > 42 || seed % 4 == 1) {
                    V sz(min(17.f, d.x * .42f), h > 90 ? 4.62f : 2.43f, min(13.f, d.z * .39f));
                    box(roof + Y * (sz.y * .5f), sz, mix(iron, steel, .54f), STEEL);
                    for (int i : {-1, 1}) {
                        V q = roof + Y * sz.y + X * (sz.x * .232f * i);
                        float r = min(1.52f, sz.x * .177f);
                        tube(q, q + Y * .48f, r, iron, 8, STEEL);
                        tube(q + Y * .48f, q + Y * .56f, r * .757f, ink, 8);
                    }
                    if (h > 91 && seed % 3 == 0) {
                        tube(roof + Y * sz.y, roof + Y * (sz.y + 9.3f), .18f, steel, 6);
                        orb(roof + Y * (sz.y + 9.3f), {.37f, .41f, .37f}, red, 5, 3, LIT);
                    }
                } else if (seed % 3 == 1) {
                    for (float x : {-3.f, 0.f, 3.f})
                        box(roof + V(x, .78f, -.9f), {1.12f, 1.56f, 1.37f}, color(0x6b473e), BRICK);
                }
            }
            if (!special && d.x > 9 && d.z > 9 && h > 8 && h < 53 && (seed % 3 == 0) && s.inside(mid)) {
                box(mid + Y * (h + .67f), {3.72f, 1.34f, 2.76f}, steel, STEEL);
                if (seed % 9 == 0) roofTank(mid + Y * (h + 1.3f), 1.51f);
            }
        } else if (s.type == 2) {
            s.edges([&](V a, V b) {
                quad(a, b, b + Y * .105f, a + Y * .105f, steel, STONE);
                if (len(b - a) > .39f)
                    strip(a + Y * .107f, b + Y * .107f, unit(rightOf(b - a)) * .088f, color(0xbcb4ac), STONE);
            });
        }
        for (size_t j = 0; j + 2 < s.tris.size(); j += 3) {
            V a = s.pt[s.tris[j]] + Y * h, b = s.pt[s.tris[j + 1]] + Y * h, c = s.pt[s.tris[j + 2]] + Y * h;
            tri(a, b, c, col, mat, Y);
        }
    }
    for (auto& seg : ny.shore) {
        V a = seg.first, b = seg.second;
        if (a.z >= -179.15f && b.z >= -179.15f && min(a.x, b.x) < 132 && max(a.x, b.x) > -112) continue;
        atPoint((a + b) * .5f);
        quad(a - Y * 3, b - Y * 3, b + Y * .34f, a + Y * .34f, iron, STONE);
        tube(a + Y * .37f, b + Y * .37f, .105f, steel, 5);
        bool bank = a.z < -179.1f && a.z > -3831.9f;
        float l = len(b - a);
        if (bank && l > 1.02f) {
            tube(a + Y * 1.08f, b + Y * 1.08f, .054f, iron, 5);
            int n = 1 + int(l / 4.32f);
            for (int j = 0; j < n; j++) {
                V v = mix(a, b, float(j) / n);
                tube(v, v + Y * 1.1f, .062f, iron, 5);
            }
        }
    }
    for (auto& e : ny.stairs) {
        int id = ny.nearRoad(e.first);
        if (id < 0) continue;
        V f = ny.lanes[id].f;
        int swap = dot(rightOf(f), ny.lanes[id].a - e.first) > 0 ? 1 : -1;
        f *= swap;
        V spot = e.first;
        for (float t : {0.f, 1.6f, -1.6f, 3.1f, -3.1f}) {
            V p = spot + f * t;
            if (!ny.pavement(p) || ny.obstacle(p, 1.04f, 0) || ny.obstacle(p - f * 2, .73f, 0) ||
                ny.obstacle(p + f * 2, .73f, 0))
                continue;
            place(p + Y * .105f, f, 9, id, e.second);
            ny.solidAt(p, 4.86f * abs(f.x) + 1.6f * abs(f.z), 4.86f * abs(f.z) + 1.6f * abs(f.x), 1.21f);
            break;
        }
    }
    for (auto& tree : ny.trees) {
        V p = tree.first;
        if (ny.obstacle(p, .45f, .3f)) continue;
        place(p + Y * .105f, X, 10, tree.second);
        ny.solidAt(p, .42f, .42f, 5.f);
    }
    int stepId = 0;
    for (auto& l : ny.lanes) {
        ++stepId;
        V r = rightOf(l.f);
        float length = len(l.a - l.b), half = l.width * .5f;
        if (length < 8 || half < 2.35f) continue;
        atPoint((l.a + l.b) * .5f);
        for (float d = 13.8f; d < length - 13.f; d += 7.4f) {
            V center = l.a + l.f * d + Y * .018f;
            if (ny.pavement(center)) continue;
            if (l.two)
                for (float side : {-.129f, .129f})
                    strip(center + r * side, center + r * side + l.f * min(7.51f, length - d - 9.1f), r * .069f,
                          lemon, DECAL);
            int lanes = std::clamp(int(roundf(l.width / 3.79f)), 2, 6);
            if (l.two && lanes % 2) lanes--;
            for (int i = 1; i < lanes; i++) {
                if (l.two && 2 * i == lanes) continue;
                V a = center + r * (l.width * i / lanes - half);
                strip(a, a + l.f * 3.18f, r * .077f, milk, DECAL);
            }
        }
        if (length < 31) continue;
        for (int side : {-1, 1}) {
            V f = l.f * side, a = side < 0 ? l.b : l.a;
            int ix = ny.nearRoad(a + rightOf(l.f) * 14, 10);
            float start = ix < 0 ? 8.91f : ny.lanes[ix].width * .5f + 1.1f;
            if (start > length * .36f) continue;
            V p = a + f * (start + 1.4f);
            if (!ny.pavement(p)) {
                for (float q = -half + .72f; q <= half - .61f; q += .89f) {
                    V point = p + r * q + Y * .021f;
                    strip(point - f * 1.48f, point + f * 1.48f, r * .235f, milk * .92f, DECAL);
                }
                if (side < 0 || l.two)
                    strip(p + Y * .017f + f * 2.59f - r * (half - .5f),
                          p + Y * .017f + f * 2.59f + r * (half - .5f), f * .165f, milk, DECAL);
            }
            V corner = p + r * (side * (half + 1.06f));
            if (ny.pavement(corner) && ny.land(corner) && !ny.obstacle(corner, .78f, 0)) {
                place(corner + Y * .105f, l.f * float(-side), 11, stepId, l.name);
                ny.solidAt(corner, .16f, .16f, 5.52f);
            }
            for (float t = 19 + pick(9); t < length - 16; t += rnd(14, 22)) {
                V p = a + f * t + r * (side * (half + 1.26f));
                if (!ny.pavement(p) || !ny.land(p) || ny.obstacle(p, 1.f, 0)) continue;
                int type = pick(3) == 0 ? 12 : pick(9);
                float widths[] = {2, .68f, 1.71f, 3.05f, .67f, .53f, 2.2f, 0, .69f};
                float w = type == 12 ? .18f : widths[type], d = type == 12  ? .18f
                                                                : type == 3 ? 1.52f
                                                                : type == 0 ? 1.04f
                                                                            : .59f;
                if (w > 1 && ny.obstacle(p, w * .59f, 0)) continue;
                place(p + Y * .105f, -f, type, stepId + int(t * 47));
                if (w > 0)
                    ny.solidAt(p, w * abs(f.x) + d * abs(f.z), w * abs(f.z) + d * abs(f.x),
                               type == 12  ? 6.f
                               : type == 3 ? 2.7f
                               : type == 6 ? .61f
                                           : 1.24f);
            }
        }
    }
    out = &water;
    face({1270, -2.56f, -2390}, Z * 2260, X * 3500, color(0x347380), RIVER);
    out = &town;
    face({10, 0, -156.5f}, Z * 22.6f, X * 122, color(0x535662), ROAD);
    for (float x : {-88.f, -24.f, 24.f, 88.f}) asphalt({x, 0, -179}, {x, 0, -134});
    for (auto pair : {std::pair<float, float>{-112, -96}, {-80, -32}, {-16, 14}, {34, 80}, {96, 132}})
        box({(pair.first + pair.second) * .5f, .046f, -156.5f}, {pair.second - pair.first, .117f, 45}, steel,
            SLAB);
    mtPlazas();
    beyondGrid();
    fprintf(stderr, "Midtown: %d footprint parts, %d road segments, %d detail props\n", count,
            int(ny.lanes.size()), int(ny.props.size()));
    dice = old;
}
