#include "world/props.h"

#include "render/mesh.h"
#include "render/palette.h"
#include "render/text.h"
#include "world/terrain.h"

namespace {

// Streetscape. Storefronts face local +Z. All the facade detail is real geometry.
const char* const shops[] = {"RICO'S DELI",  "NEEDLE DROP",   "JOE'S PIZZA",  "ONE HOUR PHOTO", "GOLDEN WOK",
                       "ACE HARDWARE", "CITY BIKES",    "VIDEO RENTAL", "FRESH MARKET",   "CLEANERS",
                       "DISCO 99",     "NOODLES",       "UNION BANK",   "CORNER STORE",   "PARK DINER",
                       "PAWN SHOP",    "WEST END CAFE", "EASTSIDE INK", "ARCADE",         "SHOES"};

}  // namespace

const unsigned shopInk[] = {0x177766, 0x29273b, 0xb42c27, 0xf19e26, 0xcb3834, 0x225a80, 0xe44628,
                            0x4d4386, 0x397245, 0x318892, 0x352743, 0xbf4631, 0x214569, 0x307267,
                            0x952d3b, 0x412b34, 0x146670, 0x252739, 0x843e75, 0x2a343c};

void roofTank(V p, float r) {
    Frame local(at(p));
    V rust = color(0x433c40), oak = color(0x885036);
    for (int i : {-1, 1})
        for (int j : {-1, 1}) {
            V a = V(i, 0, j) * r * .64f;
            box(a + Y * 1.15f, {.17f, 2.3f, .17f}, rust);
            tube(a, V(a.x, 2.2f, -a.z), .06f, rust, 5);
            tube(a, V(-a.x, 2.2f, a.z), .06f, rust, 5);
        }
    float h = 2.2f + r * 1.8f;
    taper(Y * 2.17f, Y * h, r, r, oak, 19, PLANK, true, false);
    for (float t : {0.f, .18f, .5f, .81f, 1.f}) {
        V a = Y * mix(2.15f, h, t);
        tube(a, a + Y * .069f, r + .03f, rust, 20);
    }
    taper(Y * h, Y * (h + .77f), r + .2f, .07f, iron, 20, STEEL, true, false);
    for (int j : {-1, 1}) box({.22f * j, h * .5f, r + .14f}, {.054f, h + .4f, .054f}, rust);
    for (float y = .32f; y < h + .25f; y += .35f) box({0, y, r + .14f}, {.51f, .048f, .06f}, rust);
}

void fireEscape(float x, float bottom, int floors) {
    Frame local(at({x, bottom, 0}));
    V metal = color(0x322e34);
    for (int i = 0; i < floors; i++) {
        float y = 3.11f * i;
        box({0, y, .69f}, {3.95f, .11f, 1.38f}, metal);
        for (float h : {.18f, .91f}) {
            box({0, y + h, 1.35f}, {3.99f, .058f, .068f}, metal);
            for (int j : {-1, 1}) box({j * 1.93f, y + h, .68f}, {.066f, .05f, 1.32f}, metal);
        }
        for (int j = -9; j <= 9; j++) box({j * .212f, y + .48f, 1.34f}, {.032f, .94f, .039f}, metal);
        for (int j : {-1, 1}) {
            tube({j * 1.66f, y - .8f, 0}, {j * 1.66f, y, 1.33f}, .046f, metal, 4);
            box({j * 1.94f, y + .5f, .08f}, {.06f, .98f, .06f}, metal);
        }
        if (i + 1 < floors) {
            V a = {-1.27f, y, .77f}, b = {1.27f, y + 3.11f, .77f};
            for (float z : {-.37f, .37f}) {
                V s = Z * z;
                tube(a + s, b + s, .071f, metal, 5);
                tube(a + s + Y * .8f, b + s + Y * .8f, .034f, metal, 6);
            }
            for (int k = 1; k <= 11; k++) {
                V p = mix(a, b, k / 12.f);
                box(p, {.25f, .056f, .77f}, metal);
                tube(p + Z * .36f, p + Z * .36f + Y * .82f, .017f, metal, 4);
            }
        }
    }
    for (float a : {1.f, 1.61f}) box({a, -.88f, 1.53f}, {.056f, 3.45f, .057f}, metal);
    for (int i = 0; i < 11; i++) box({1.3f, .68f - i * .32f, 1.53f}, {.6f, .04f, .045f}, metal);
}

void storefront(float w, int id, int variant) {
    static const char* more[] = {
        "SLICE CITY",    "24 HOUR GROCERY", "VILLAGE BOOKS",  "BAGELS",          "WALK IN CLINIC",
        "DOWNTOWN NEWS", "NEW YORK GIFTS",  "SILVER SCREEN",  "COFFEE SHOP",     "SHOE REPAIR",
        "SPORT CITY",    "24 HR COPY",      "POLAR ICE",      "SUSHI BAR",       "ONE STOP",
        "CHELSEA ART",   "DRUGS",           "WEST SIDE SUBS", "CITY MUSIC",      "SUNSET PHOTO",
        "PARK FLORIST",  "GRILL 24",        "TAPE DECK",      "SOUND CITY",      "CASH EXCHANGE",
        "PHOTO EXPRESS", "RUSH HOUR",       "TAX SERVICE",    "DREAM NAILS",     "TIME AFTER TIME",
        "COFFEE BREAK",  "EAST SIDE RADIO", "LUGGAGE",        "NINTH AVE DINER", "VHS RENTALS",
        "DELUXE CORNER", "NEW YORK PIZZA",  "HARDWARE",       "COPY SHOP",       "RECORD MART"};

    V tint = color(shopInk[id]), frame = color(0x373339);
    V text = (id == 1 || id == 4 || id == 7 || id == 10 || id == 15 || id == 18) ? lemon : milk;
    box({0, 1.69f, .08f}, {w - .56f, 3.38f, .25f}, frame);
    int panes = max(4, int(w / 1.8f));
    float dx = (w - .83f) / panes;
    for (int j = 0; j < panes; j++) {
        float x = dx * (j - (panes - 1) * .5f);
        bool door = (j == panes - 2);
        V glass = pick(4) == 0 ? color(0x40535b) : color(0x273746);
        box({x, 1.61f, .21f}, {dx - .1f, door ? 2.8f : 2.12f, .09f}, glass, GLASS);
        box({x, 2.49f, .28f}, {dx, .055f, .04f}, steel);
        if (door) {
            box({x, 1.43f, .29f}, {dx, .081f, .055f}, steel);
            box({x + .26f, 1.27f, .35f}, {.037f, .48f, .048f}, lemon, STEEL);
            box({x, .14f, .36f}, {dx, .12f, .64f}, steel, STONE);
        } else if (j == 0) {
            box({x, 1.93f, .28f}, {1.15f, .51f, .058f}, black);
            label("OPEN", {x, 1.94f, .316f}, .89f, .252f, color(0xff5d45), LIT, normal);
        } else if (pick(3)) {
            for (int l = 0; l < 3; l++) {
                V c = color(l == 0 ? 0xffcf53 : l == 1 ? 0xc9533d : 0xdeddb3);
                float y = .83f + rnd(0, .34f);
                box({x + (l - 1) * dx * .255f, y, .277f}, {dx * .21f, .5f, .03f}, c);
                for (int k = 0; k < 3; k++)
                    box({x + (l - 1) * dx * .255f, y + .075f * k, .3f}, {dx * .146f, .038f, .015f}, frame);
            }
        }
        if (!door) box({x, .37f, .27f}, {dx - .09f, .37f, .14f}, tint * .66f);
    }
    box({0, 3.78f, .24f}, {w - .29f, 1.18f, .44f}, tint);
    for (float y : {3.235f, 4.33f}) box({0, y, .486f}, {w - .28f, .05f, .061f}, text);
    label(!variant || variant % 3 == 0 ? shops[id] : more[variant % 40], {0, 3.81f, .488f}, w - 1.18f, .64f, text,
          DECAL, id % 2 ? heavy : signage);
    if (id % 3 != 1) {
        int n = int(w * 2.4f) | 1;
        float d = (w - .43f) / n;
        for (int j = 0; j < n; j++) {
            float x0 = (j - n * .5f) * d;
            V a(x0, 3.25f, .34f), b(x0, 2.78f, 1.28f), c = b - Y * .21f;
            V col = (j % 2 && id % 4 != 0) ? milk : tint;
            quad(a, b, b + X * d, a + X * d, col, CLOTH);
            quad(b, c, c + X * d, b + X * d, col * .9f);
        }
    } else {
        box({0, 3.13f, .57f}, {w - .45f, .16f, 1.22f}, tint * .7f);
        box({0, 3.06f, .92f}, {w - .9f, .03f, .075f}, milk, LIT);
    }
    if ((!variant || variant % 3 == 0) && (id == 1 || id == 7 || id == 18 || id == 2)) {
        Frame blade(at({-w * .42f, 5.23f, 1.21f}) * ry(PI * .5f));
        box({}, {1.05f, 4.2f, .28f}, tint);
        string s = id == 2 ? "PIZZA" : id == 7 ? "VIDEO" : id == 1 ? "VINYL" : "GAMES";
        for (int side : {0, 1}) {
            Frame flip(ry(side * PI));
            for (int j = 0; j < 5; j++)
                label(s.substr(j, 1), {0, 1.42f - .71f * j, .146f}, .68f, .52f, lemon, LIT);
        }
    }
}

void building(V pos, float angle, float w, int floors, int id, float depth, bool tank) {
    Frame local(at(pos) * ry(angle));
    unsigned palette[] = {0x9c5541, 0xba6644, 0x915346, 0xb48059, 0x7c4a40,
                          0xd5b393, 0x8e4936, 0xb95a42, 0xb3a593, 0x76514a};
    V brick = color(palette[pick(10)]), stone = color(0xbda78e), trim = pick(2) ? color(0x4d4141) : stone;
    float h = 5.15f + floors * 3.11f;
    box({0, h * .5f, -depth * .5f}, {w, h, depth}, brick, BRICK);
    for (float y : {4.54f, h - .46f, h - .12f}) {
        box({0, y, -depth * .5f}, {w + .19f, .18f, depth + .51f}, trim, STONE);
    }
    for (int side : {-1, 1}) box({side * (w * .5f - .21f), 2.29f, .16f}, {.45f, 4.6f, .38f}, stone, STONE);
    int nw = max(3, int(w / 2.29f));
    float dx = (w - .45f) / nw;
    V edge = color(0x483a36);
    for (int row = 0; row < floors; row++) {
        for (int i = 0; i < nw; i++) {
            float x = dx * (i - (nw - 1) * .5f), y = 6.18f + row * 3.11f;
            Frame window(at({x, y, .02f}));
            V glass = pick(9) == 0 ? color(0xd59a5b) : mix(color(0x1d2638), color(0x65778b), rnd(0, .69f));
            face({0, 0, 0}, X * .675f, Y * 1.071f, edge);
            face({0, 0, .021f}, X * .587f, Y * .967f, glass, GLASS);
            box({0, -1.064f, .08f}, {1.56f, .16f, .28f}, stone, STONE);
            box({0, 1.065f, .064f}, {1.57f, .22f, .23f}, trim, STONE);
            face({0, 0, .054f}, X * .604f, Y * .038f, edge);
            if (id % 2) face({0, 0, .048f}, X * .036f, Y * .99f, edge);
            if (!pick(5)) {
                box({0, -.75f, .24f}, {1.046f, .51f, .52f}, color(0xaeafa0), STEEL);
                for (int k = 0; k < 4; k++) face({-.08f, -.87f + k * .08f, .51f}, X * .365f, Y * .021f, iron);
            } else if (!pick(3)) {
                float l = rnd(.12f, .63f);
                face({0, .97f - l, .03f}, X * .58f, Y * l, stone * .8f);
            }
        }
    }
    storefront(w, id);
    if (id % 4 != 0) fireEscape(dx * (nw % 2 == 1 ? .5f : 0), 5.06f, floors);
    if (tank) roofTank({w * .095f, h, -depth * .42f}, 1.64f);
    box({w * .31f, h + .61f, -depth * .69f}, {1.53f, 1.22f, 1.23f}, brick, BRICK);
    if (id % 2) {
        tube({-2, h, -2}, {-2, h + 4, -2}, .037f, iron, 5);
        for (float y : {h + 3, h + 3.53f, h + 3.9f}) tube({-3.2f, y, -2}, {-.8f, y, -2}, .034f, iron, 5);
    }
}

vector<std::pair<V, float>> treeCrowns;

void tree(V p, float scale) {
    treeCrowns.push_back({p, scale});
    solid(p, .62f, .62f, 5);
    Frame local(at(p));
    box({0, .128f, 0}, {1.52f, .09f, 1.52f}, iron, STEEL);
    taper(Y * .14f, Y * 3.52f, .186f, .102f, color(0x574236), 8, BARK, true, false);
    for (int j = 0; j < 7; j++) {
        V f = forward(j * 2.4f);
        V a = Y * (2.28f + j * .175f), b = Y * (3.2f + j * .285f) + f * rnd(.82f, 1.61f) * scale;
        taper(a, b, .096f, .047f, color(0x544339), 6, BARK);
        V leaf = mix(color(0x56713d), color(0xb2b342), rnd(.05f, .74f));
        orb(b + Y * .51f, V(1.55f, 1.38f, 1.49f) * scale, leaf, 7, 5, LEAVES, false);
        orb(b + f * .96f, V(.94f, .83f, .88f) * scale, leaf * 1.06f, 6, 4, LEAVES, false);
    }
    blob(Y * .114f, 1.9f, 1.5f);
}

void bench(V p, V f) {
    solid(p, 2.6f * abs(f.x) + .59f * abs(f.z), .59f * abs(f.x) + 2.6f * abs(f.z), .62f);
    Frame local(facing(p, f));
    for (int i : {-1, 1}) box({i * 1.f, .3f, 0}, {.22f, .58f, .55f}, iron);
    for (int i = -2; i <= 2; i++) box({0, .565f, i * .132f}, {2.67f, .096f, .119f}, color(0xac6842), PLANK);
    blob(Y * .114f, 2, .7f);
}

vector<PointLight> streetLights;

void lamp(V p, V dir, bool light) {
    solid(p, .31f, .31f, 9);
    Frame local(facing(p, dir));
    V c = color(0x36424a);
    taper(Y * .1f, Y * .63f, .19f, .13f, c, 10, STEEL);
    taper(Y * .6f, Y * 6.86f, .104f, .061f, c, 9, STEEL);
    float w = light ? 4.21f : 2.25f;
    if (light) streetLights.push_back({p + unit(dir) * w + Y * 6.95f, 13.5f});
    tube(Y * 6.7f, {w, 7.11f, 0}, .066f, c, 8);
    tube(Y * 5.9f, {1.26f, 6.88f, 0}, .046f, c, 6);
    orb({w, 7.06f, 0}, {.59f, .156f, .26f}, c);
    orb({w, 6.953f, 0}, {.47f, .12f, .18f}, milk, 9, 4, LIT);
    if (!light) return;
    for (int i : {-1, 1}) {
        Frame reverse(ry(i == 1 ? 0 : PI));
        box({.59f * i, 4.65f, 0}, {1.5f, .43f, .083f}, color(0x197254));
        label(abs(p.z) < 20 ? "E  9 ST" : "2 AVE", {.59f * i, 4.652f, .05f}, 1.28f, .227f, white);
        V yellow = color(0xe8971d);
        box({w * i, 6.13f, .21f}, {.54f, 1.49f, .38f}, yellow);
        tube({w * i, 6.86f, 0}, {w * i, 7.13f, 0}, .063f, iron, 6);
        for (int k = -1; k <= 1; k++) {
            V a(w * i, 6.13f + .435f * k, .42f);
            tube(a, a + Z * .09f, .204f, black, 10);
            tube(a + Z * .091f, a + Z * .103f, .143f,
                 k == 1   ? red
                 : k == 0 ? color(0x7b5836)
                          : color(0x1f4b46),
                 12, k == 1 ? LIT : PAINT);
        }
    }
}
