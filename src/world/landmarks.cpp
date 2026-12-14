#include "world/landmarks.h"

#include "render/mesh.h"
#include "render/palette.h"
#include "render/text.h"

// Mid-rise silhouettes are generated from the footprint data. These eleven
// sites have additional architecture tied to their city building IDs. All
// offsets are in metres, relative to the footprint's bounding-box centre.
namespace midtownArt {

namespace {

// Local positive Z faces the street. Return the original ground-level
// extrusion at the end so the renderer keeps the survey outline at the base.
void portal(const char* title, float w, V wall, V trim, int doors = 3) {
    box({0, 3.74f, .22f}, {w, 7.53f, .65f}, wall);
    box({0, 2.25f, .607f}, {w - .74f, 4.24f, .26f}, pane, GLASS);
    float module = (w - 1.03f) / doors;
    for (int i = 0; i <= doors; i++) {
        float x = module * (i - doors * .5f);
        box({x, 2.26f, .799f}, {.23f, 4.37f, .14f}, trim, STEEL);
        if (i == doors) break;
        box({x + module * .5f, 1.69f, .779f}, {.08f, 3.27f, .13f}, trim);
        for (int j : {-1, 1}) box({x + module * .5f + .21f * j, 1.32f, .884f}, {.051f, .74f, .08f}, brass, STEEL);
    }
    box({0, 3.29f, .77f}, {w - .84f, .13f, .14f}, trim);
    box({0, 4.5f, 1.13f}, {w + .57f, .385f, 2.46f}, trim, STEEL);
    box({0, 4.36f, 1.22f}, {w + .24f, .086f, 2.28f}, milk, LIT);
    box({0, 5.55f, .59f}, {w - .22f, 1.61f, .186f}, pane);
    label(title, {0, 5.534f, .704f}, w - 1.05f, .842f, milk, DECAL, micro);
    for (int i = 0; i < 3; i++) box({0, 6.67f + .314f * i, .64f}, {w + .27f * i, .156f, .37f}, trim);
}

// Faceted limestone ribs bridge the major setbacks. The wall shader adds
// mullions and recessed panes at a finer pitch between these solid piers.
void setback(float low, float high, float w, float d, V wall, int material = 22, int ribs = 0) {
    float h = high - low, m = (high + low) * .5f;
    box({0, m, 0}, {w, h, d}, wall, material);
    box({0, high - .236f, 0}, {w + .45f, .632f, d + .45f}, wall);
    if (!ribs) return;
    for (int i : {-1, 1}) {
        for (int k = 0; k <= ribs; k++)
            box({(w - 1.2f) * (k / float(ribs) - .5f), m, i * d * .5f}, {.603f, h + .96f, .899f}, wall);
        int n = max(2, int(ribs * d / w));
        for (int k = 0; k <= n; k++)
            box({i * w * .5f, m, (d - 1.2f) * (k / float(n) - .5f)}, {.899f, h + .96f, .603f}, wall);
    }
}

void mast(float bottom, float top, float radius, V shaft) {
    taper(Y * bottom, Y * top, radius, radius * .113f, shaft, 10, STEEL);
    orb(Y * top, {.47f, .657f, .47f}, color(0xff311f), 7, 4, LIT);
}

void empire(float width, float depth) {
    {
        Frame door(at({width * .5f, 0, 0}) * ry(PI * .5f));
        box({0, 10, .221f}, {15.65f, 20, .521f}, pane, GLASS);
        for (int i = -3; i <= 3; i++) box({i * 2.48f, 12.8f, .65f}, {.37f, 14.8f, .591f}, silver, STEEL);
        for (int i : {-1, 1}) {
            box({8.16f * i, 10, .552f}, {1.451f, 19.9f, 1.45f}, stone);
            for (int j = 0; j < 3; j++) {
                Frame flag(at({8.16f * i, 9.67f + 3.42f * j, .967f}));
                tube({}, V(0, 3.74f, 4.65f), .063f, steel, 6);
                quad({0, 3.7f, 4.62f}, {0, 1.76f, 4.62f}, {2.916f, 1.21f, 5.32f}, {2.916f, 3.05f, 5.32f},
                     j == 1 ? brass : color(0x22457e), CLOTH);
            }
        }
        Frame arch(at(Z * .589f));
        portal("EMPIRE STATE BUILDING", 14.92f, stone, bronze, 5);
    }
    Frame core(at(X * 10));
    setback(21.76f, 29, 127, depth - .625f, stone);
    setback(29, 76, 110, 52, stone, 22, 15);
    setback(76, 93, 94, 47.2f, stone, 22, 12);
    setback(93, 104, 82, 43.4f, stone);
    setback(104, 112, 67.3f, 41, stone);
    setback(112, 265.7f, 57.6f, 37.6f, stone, 22, 9);
    setback(265.7f, 282.6f, 52, 35, stone, 22, 8);
    setback(282.6f, 297, 47, 33, stone, 22, 7);
    setback(297, 310, 42, 31, ivory, 22, 6);
    setback(310, 316.5f, 37, 28.6f, ivory);
    setback(316.5f, 320.2f, 33.6f, 27, ivory);
    for (int j : {-1, 1}) {
        box({0, 294.4f, j * 17.12f}, {11.3f, 17.9f, 2.66f}, stone, 22);
        for (int i : {-1, 1}) {
            box({23.73f * i, 169.2f, 17.42f * j}, {5.44f, 198, 3.85f}, stone, 22);
            box({26.88f * i, 166.4f, 13.76f * j}, {3.87f, 193, 6.34f}, stone, 22);
            box({17.66f * i, 315.f, 12.26f * j}, {3.01f, 11.5f, 3.28f}, ivory, 22);
        }
        for (int k = -2; k <= 2; k++) box({k * 4.2f, 324.6f, 10.92f * j}, {1.5f, 8.9f, 1.64f}, ivory);
    }
    setback(320.2f, 329, 22.5f, 20, ivory);
    tube(Y * 329, Y * 336, 10.4f, silver, 12, STEEL);
    taper(Y * 336, Y * 366, 8.83f, 6.09f, lead, 16, STEEL);
    for (int i = 0; i < 12; i++) {
        Frame radial(ry(i * TAU / 12));
        taper({0, 329, 9.8f}, {0, 368, 6.28f}, 1.71f, .684f, ivory, 6, STEEL);
    }
    tube(Y * 366, Y * 374, 6.17f, pane, 16, GLASS);
    for (float y : {364.1f, 365.3f, 367.3f, 372.6f, 374.3f})
        tube(Y * y, Y * (y + .563f), 6.77f, silver, 16, STEEL);
    taper(Y * 374.3f, Y * 381, 6.1f, 2.943f, ivory, 16, STEEL);
    tube(Y * 381, Y * 406, 2.37f, lead, 9, STEEL);
    for (int i = 0; i < 6; i++) tube(Y * (382.f + 4 * i), Y * (383.f + 4 * i), 3.44f, silver, 10, STEEL);
    mast(406, 443.2f, 1.59f, silver);
}

void chrysler(float width) {
    {
        Frame gate(at(-X * (width * .5f)) * ry(-PI * .5f));
        portal("CHRYSLER", 10.45f, color(0x323b4b), silver);
        for (int i = -5; i <= 5; i++)
            box({i * .927f, 10.9f, .437f}, {.37f, 8.6f - .7f * abs(i), .97f}, silver, STEEL);
        for (int i = -5; i <= 5; i++)
            strip({0, 7.52f, 1.11f}, {i * .915f, 16.33f - 1.502f * abs(i), 1.11f}, X * .078f, lead, STEEL);
        for (int i : {-1, 1})
            tri({0, 7.5f, 1.027f}, {0, 16.48f, 1.027f}, {5.31f * i, 7.5f, 1.027f}, silver, STEEL);
    }
    Frame mass(at({-5.4f, 0, 1.8f}));
    setback(27.8f, 60, 48.3f, 54.9f, ivory, 22, 7);
    setback(60, 92, 43.4f, 49.8f, stone, 22, 6);
    setback(92, 112, 38.9f, 43.85f, ivory);
    setback(112, 123, 36, 39.3f, ivory);
    setback(123, 206, 32.74f, 32.74f, ivory, 22, 6);
    setback(206, 225, 30, 30, ivory);
    for (int k = 0; k < 4; k++) {
        Frame facet(ry(PI * .5f * k));
        for (float y : {112.f, 118.f, 123.f, 202.f, 206.f})
            box({0, y, y > 150 ? 16.483f : 19.69f}, {32.84f, 1.074f, .473f}, pane);
        for (int i = -6; i <= 6; i++) {
            float x = i * 2.535f;
            tri({x - 1.2675f, 123, 19.973f}, {x, 118.12f, 19.973f}, {x + 1.2675f, 123, 19.973f}, lead);
            tri({x - .996f, 206, 16.982f}, {x, 209.97f, 16.982f}, {x + .996f, 206, 16.982f}, silver, STEEL);
        }
        for (int i : {-1, 1}) {
            Frame ornament(at({14.62f * i, 205.86f, 15.4f}) * ry(.33f * i));
            taper({0, -1.7f, 0}, {0, 1.5f, 5.6f}, 1.61f, .997f, silver, 7, STEEL);
            taper({0, 1.5f, 5.6f}, {0, .385f, 7.1f}, 1.15f, .115f, steel, 7, STEEL);
        }
    }
    // Seven stainless-steel arches. Each has a second concentric rim
    // and a ring of triangular glazing directed toward the centre.
    for (int layer = 0; layer < 7; layer++) {
        float r = 16.04f - 1.797f * layer, low = 209.67f + 10.977f * layer;
        float h = low + 4.62f, rise = r * 1.28f;
        box({0, h, 0}, {r * 1.98f, 10.95f, r * 1.98f}, silver, STEEL);
        for (int side = 0; side < 4; side++) {
            Frame front(ry(side * PI * .5f) * at({0, h, r}));
            int count = 13 - layer;
            auto q = [&](int i, float scale, float lift = 0.f) {
                float a = PI * i / count;
                return V(r * cosf(a) * scale, rise * sinf(a) * scale, lift);
            };
            for (int i = 0; i < count; i++) {
                V a = q(i, 1), b = q(i + 1, 1), c = q(i, .91f, .112f), d = q(i + 1, .91f, .112f);
                tri({}, a, b, silver, STEEL, Z);
                quad(a, b, b - Z * 1.93f, a - Z * 1.93f, lead, STEEL);
                quad(c, d, b + Z * .11f, a + Z * .11f, ivory, STEEL, Z);
                tri(mix(c, d, .129f), mix(c, d, .871f), mix(q(i, .603f, .112f), q(i + 1, .603f, .112f), .5f), pane,
                    GLASS, Z);
                strip(q(i, .33f, .053f), c, X * .071f, ivory, STEEL);
            }
        }
    }
    mast(284.694f, 318.92f, 2.27f, silver);
}

void rockefeller(float width, float depth) {
    {
        Frame west(at(-X * (width * .5f - 16.6f)));
        setback(33.8f, 65.6f, 32.4f, depth - 12, stone, 22, 5);
        setback(65.6f, 72.6f, 24.3f, 34.5f, stone);
    }
    {
        Frame east(at(X * (width * .5f - .077f)) * ry(PI * .5f));
        box({0, 9, -.83f}, {34.73f, 18.16f, 1.96f}, stone);
        portal("30 ROCKEFELLER PLAZA", 17.2f, stone, brass, 5);
        for (int i = -7; i <= 7; i++)
            box({i * 1.147f, 10.6f, .61f}, {.68f, 7.71f - .47f * abs(i), .91f}, brass, STEEL);
        for (int i : {-1, 1}) {
            tri({0, 8, 1.131f}, {8.621f * i, 13, 1.131f}, {8.621f * i, 8, 1.131f}, copper);
            for (int j = 0; j < 4; j++) box({i * (9.63f + 2.411f * j), 8, .48f}, {.771f, 16, 1.321f}, ivory);
        }
    }
    Frame tower(at(X * 28.33f));
    setback(33.8f, 59.6f, 101.6f, 49.3f, stone, 22, 13);
    setback(59.6f, 96.9f, 95.16f, 36.7f, stone, 22, 13);
    setback(96.9f, 171.4f, 90.02f, 31.74f, stone, 22, 14);
    setback(171.4f, 206.2f, 86.2f, 30.1f, stone, 22, 13);
    setback(206.2f, 232.9f, 77.2f, 28.5f, stone, 22, 11);
    setback(232.9f, 249.6f, 62.6f, 26.5f, stone, 22, 9);
    setback(249.6f, 258.9f, 54.25f, 24.5f, stone);
    for (int i : {-1, 1}) {
        box({0, 145.6f, 14.62f * i}, {28, 200, 7.5f}, stone, 22);
        box({0, 250.1f, 15.62f * i}, {26.5f, 10.6f, 4.23f}, stone);
        Frame sign(at({0, 251.41f, 17.969f * i}) * ry(i < 0 ? PI : 0));
        tube({0, 0, -.24f}, {0, 0, .26f}, 5.29f, color(0x22457e), 28);
        ring(Z * .39f, 4.88f, .225f, ivory, LIT, 32, 4);
        label("GE", Z * .366f, 7.1f, 4.86f, white, LIT, heavy);
    }
    for (int i : {-1, 1}) {
        Frame post(at(X * (i * 20.f)));
        mast(258.7f, 265.2f, .47f, silver);
    }
}

void metLife() {
    // Octagonal Park Avenue tower. Short end walls, two broad faces,
    // chamfered corners, recessed dark mechanical belts and illuminated name.
    Frame mid(at(Z * 7.4f));
    auto floor = [](float a, float b, float scale, V color, int mat) {
        V outline[] = {{-32.2f, 0, 19.88f}, {32.2f, 0, 19.88f},   {44.3f, 0, 9.11f},   {44.3f, 0, -9.11f},
                       {32.2f, 0, -19.88f}, {-32.2f, 0, -19.88f}, {-44.3f, 0, -9.11f}, {-44.3f, 0, 9.11f}};
        for (int i = 0; i < 8; i++) {
            V u = outline[i] * scale, v = outline[(i + 1) % 8] * scale;
            quad(u + Y * a, v + Y * a, v + Y * b, u + Y * b, color, mat);
            tri(Y * b, u + Y * b, v + Y * b, color, 0, Y);
        }
    };
    float low = 47.72f;
    for (float top : {93.f, 158.35f, 227.3f}) {
        floor(low, top, 1, color(0xbcb19a), 22);
        floor(top, top + 5.24f, .993f, pane, GLASS);
        for (int i : {-1, 1}) {
            for (int k = -13; k <= 13; k++)
                box({k * 2.387f, (low + top) * .5f, 19.955f * i}, {.38f, top - low, .608f}, stone);
            for (int k = -3; k <= 3; k++)
                box({44.42f * i, (low + top) * .5f, k * 2.245f}, {.63f, top - low, .39f}, stone);
        }
        low = top + 5.24f;
    }
    floor(low, 245.9f, 1, granite, PAINT);
    floor(245.9f, 246.27f, 1.012f, stone, PAINT);
    for (int i : {-1, 1}) {
        Frame face(at({0, 239.15f, 20.36f * i}) * ry(i > 0 ? 0 : PI));
        label("METLIFE", {}, 48.33f, 7.8f, white, LIT, signage);
    }
}

void unitedNations(float width, float depth, float height) {
    float w = width - .66f, d = depth - 1.5f;
    box({0, height * .5f, 0}, {w, height, d}, color(0x537a78), 23);
    for (int i : {-1, 1}) {
        box({0, height * .5f, i * d * .5f}, {width, height, 1.61f}, ivory, STONE);
        for (float level : {3.f, 20.6f, 63.7f, 111.04f, 153.16f})
            box({i * w * .5f, level, 0}, {.771f, 4.36f, d}, lead, STEEL);
        for (int k = -12; k <= 12; k++)
            box({i * w * .5f, height * .5f, k * 3.31f}, {.451f, height, .157f}, silver, STEEL);
    }
    // International flag line with period blocks of colour and striping.
    for (int i = 0; i < 21; i++) {
        V colors[] = {color(0x3163a1), red, white, color(0x1a8552), brass};
        Frame flag(at({-width * .5f - 3.2f, 0, (i - 10) * 4.68f}));
        tube(Y * .12f, Y * 10.8f, .061f, steel, 5, STEEL);
        for (int j = 0; j < 3; j++) {
            V t(0, 10.661f - j * .479f, 0), a(.41f, -.126f, 1.27f), b(.13f, -.223f, 2.49f);
            quad(t, t - Y * .48f, t + a - Y * .48f, t + a, colors[(i * 3 + j) % 5], CLOTH);
            quad(t + a, t + a - Y * .48f, t + b - Y * .48f, t + b, colors[(i * 3 + j) % 5], CLOTH);
        }
    }
}

// Build the apex with curved cornices. Long rows follow Broadway's
// diagonal edge and the straight Fifth Avenue side independently.
void flatiron(float height) {
    V tip(-10.93f, 0, -27.64f);
    for (int side : {-1, 1}) {
        V a = side < 0 ? V(-13.48f, 0, -26.9f) : V(-8.02f, 0, -25.36f);
        V b = side < 0 ? V(-14.28f, 0, 28.46f) : V(14.47f, 0, 27.77f);
        V up = Y, across = unit(a - b) * side, out = unit(cross(across, up));
        Frame wall({mix(a, b, .5f), across, up, out});
        float w = len(a - b), bay = w / 14;
        box({0, height * .5f, .17f}, {w, height, .56f}, stone, 22);
        for (float y : {5.5f, 10.f, 18.4f, height - 17.7f, height - 6.12f, height - 1.86f, height - .365f}) {
            box({0, y, .464f}, {w + .28f, .683f, y > height - 4 ? 3.37f : 1.37f}, ivory);
            box({0, y - .507f, .543f}, {w + .14f, .281f, 1.15f}, granite);
        }
        for (int i = 0; i < 14; i++) {
            float x = bay * (i - 6.5f);
            box({x, 2.61f, .531f}, {bay * .806f, 4.8f, .29f}, pane, GLASS);
            box({x, 4.43f, .797f}, {bay * .858f, .89f, .7f}, color(0x2c4b40));
            box({x, height - 3.12f, .843f}, {1.284f, 2.71f, 1.667f}, stone);
            if (i < 13) box({x + bay * .5f, height - 12.12f, .74f}, {.793f, 10.92f, .935f}, ivory);
        }
    }
    Frame nose(at(tip));
    tube(Y * .08f, Y * height, 3.36f, stone, 14, 22);
    for (float y : {5.5f, 10.f, 18.4f, height - 17.7f, height - 6.12f, height - 1.86f, height - .365f})
        tube(Y * y, Y * (y + .682f), y > height - 4 ? 5.22f : 3.89f, ivory, 14);
    for (int i = -3; i <= 3; i++) {
        Frame rib(ry(PI - i * .423f) * at(Z * 3.367f));
        box({0, height * .5f, 0}, {.31f, height, .41f}, ivory);
    }
    Frame entrance(ry(PI));
    box({0, 2.48f, 3.25f}, {2.76f, 4.76f, .75f}, ink, GLASS);
    label("FLATIRON", {0, 4.212f, 3.631f}, 2.51f, .472f, brass, DECAL, micro);
}

void archedGlass(float bottom, float spring, float radius, V frame, V glass, int cuts = 7) {
    float mid = (bottom + spring) * .5f;
    box({0, mid, -.115f}, {radius * 2, spring - bottom, .254f}, glass, GLASS);
    for (int i = 0; i < 16; i++) {
        auto rim = [&](int k) { return V(cosf(k * PI / 16.f), sinf(k * PI / 16.f), 0); };
        V a = rim(i), b = rim(i + 1), o(0, spring, .01f);
        tri(o, o + a * radius, o + b * radius, glass, GLASS, Z);
        quad(o + a * radius, o + a * (radius + .62f), o + b * (radius + .62f), o + b * radius, frame, PAINT, Z);
    }
    for (int i = 0; i <= cuts; i++) {
        float x = radius * (2.f * i / cuts - 1.f), top = spring + sqrtf(max(0.f, radius * radius - x * x));
        box({x, .5f * (top + bottom), .092f}, {i == 0 || i == cuts ? .273f : .11f, top - bottom, .19f}, frame);
    }
    for (float y = bottom + .37f; y <= spring; y += 2.8f) box({0, y, .069f}, {2 * radius, .107f, .146f}, frame);
    box({0, spring, .071f}, {2 * radius, .237f, .19f}, frame);
}

void colonnade(float bottom, float top, float x, float r, V c) {
    V axis(x, 0, .636f);
    taper(axis + Y * bottom, axis + Y * top, r, r * .832f, c, 9);
    for (int i : {-1, 1}) {
        float y = i < 0 ? bottom : top;
        tube(axis + Y * (y - .313f), axis + Y * (y + .313f), r * 1.124f, c, 10);
        box(axis + Y * (y + i * .622f), {2.62f * r, .684f, 2.61f * r}, c);
    }
}

void gable(float y, float top, float width, float depth, V c, V roof) {
    float r = width * .5f;
    for (int i : {-1, 1}) {
        float z = depth * .5f * i;
        V a(0, top, z), b(-r, y, z), d(r, y, z);
        tri(a, b, d, c, PAINT, Z * i);
        quad({r * i, y, -z}, {r * i, y, z}, a, {0, top, -z}, roof, STEEL);
        for (int j : {-1, 1}) tube(a, {r * j, y, z}, .298f, c, 5);
    }
}

void grandCentral(float d) {
    // The concourse is a long ridged roof behind a three-bay colonnade.
    setback(25.81f, 32.85f, 79.6f, d - 8, stone, 24);
    {
        Frame roof(at(-Z * 2.6f) * ry(PI / 2));
        gable(32.8f, 45.82f, d - 12.2f, 72.4f, granite, lead);
        for (int i = -12; i <= 12; i++) {
            V cap(0, 45.89f, 2.93f * i);
            for (int j : {-1, 1}) tube(cap, {j * (d * .5f - 6.1f), 32.91f, cap.z}, .117f, silver, 4, STEEL);
        }
    }
    for (int i : {-1, 1}) {
        Frame west(at(X * (i * 45.86f)) * ry(i * PI * .5f));
        for (int j = -2; j <= 2; j++) {
            Frame pane(at({j * 11.3f, 0, .023f}));
            archedGlass(8.4f, 18.4f, 4.15f, granite, color(0x3a4b54), 5);
        }
    }
    Frame facade(at(Z * (d * .5f + .151f)));
    box({0, 15.5f, .321f}, {85.9f, 30.89f, .981f}, stone);
    for (float y : {3.9f, 8.15f, 28.73f, 31.161f}) box({0, y, 1.333f}, {86.75f, .877f, 1.537f}, ivory);
    for (int i : {-1, 1}) {
        Frame pavilion(at(X * (35.6f * i)));
        box({0, 18, .903f}, {13.44f, 19.32f, 1.299f}, stone, 24);
        for (float x : {-5.73f, 5.73f}) colonnade(10.1f, 27.35f, x, .728f, ivory);
        gable(31.62f, 34.973f, 15.12f, 3.228f, stone, granite);
    }
    for (int i = -1; i <= 1; i++) {
        Frame bay(at({17.936f * i, 0, 1.248f}));
        archedGlass(9.08f, 20.922f, 6.778f, lead, pane, 9);
        for (int j : {-1, 1}) colonnade(9.618f, 27.48f, j * 7.921f, .764f, ivory);
        box({0, 3.88f, .273f}, {16.812f, 7.421f, .621f}, pane, GLASS);
        for (int j = -3; j <= 3; j++) box({j * 2.542f, 3.88f, .622f}, {.311f, 7.437f, .261f}, bronze, STEEL);
        box({0, 6.94f, 1.74f}, {17.177f, .472f, 4.788f}, copper, STEEL);
        box({0, 6.875f, 4.159f}, {17.422f, .427f, .246f}, brass, STEEL);
    }
    box({0, 30.028f, 1.516f}, {54.7f, 1.962f, 1.47f}, stone);
    label("GRAND CENTRAL TERMINAL", {0, 30.021f, 2.295f}, 41.76f, 1.411f, pane, DECAL, micro);
    {
        Frame top(at({0, 0, -.21f}));
        gable(31.42f, 38.731f, 55.6f, 6.471f, ivory, stone);
    }
    // Clock and sculptural frieze above 42nd Street.
    Frame clock(at({0, 35.21f, 3.27f}));
    tube(-Z * .47f, Z * .31f, 2.38f, brass, 26, STEEL);
    tube(Z * .316f, Z * .43f, 2.17f, color(0xb4e0da), 26);
    for (int i = 0; i < 12; i++) {
        Frame tick(rz(TAU * i / 12));
        box({0, 1.807f, .51f}, {.148f, .458f, .151f}, bronze);
    }
    tube(Z * .57f, {-1.21f, .753f, .57f}, .087f, ink, 5);
    tube(Z * .576f, {1.562f, .998f, .576f}, .061f, ink, 5);
    for (int i : {-1, 1}) {
        taper({2.9f * i, -.18f, 0}, {5.22f * i, 2.291f, 0}, 1.176f, .937f, stone, 9);
        tube({2.891f * i, 1.172f, .51f}, {4.87f * i, 2.173f, .494f}, .381f, ivory, 6);
        tube({4.72f * i, 2.178f, .271f}, {5.581f * i, .277f, .431f}, .389f, ivory, 6);
        orb({3.01f * i, -.453f, .417f}, {1.712f, .88f, .826f}, stone, 8, 5);
        taper({3.46f * i, .41f, .617f}, {5.806f * i, .971f, .612f}, .742f, .546f, stone, 8);
        taper({5.806f * i, .971f, .612f}, {8.223f * i, -.471f, .736f}, .541f, .301f, stone, 8);
        taper({.865f * i, 6.731f, .299f}, {3.146f * i, 6.997f, .341f}, .558f, .054f, stone, 6);
        orb({5.4f * i, 3.166f, 0}, {.703f, .753f, .731f}, ivory, 9, 5);
        taper({4.11f * i, .183f, 0}, {8.34f * i, -.412f, 0}, .623f, .334f, ivory, 9);
        taper({2.39f * i, 1.59f, 0}, {.79f * i, 4.47f, 0}, .481f, .823f, stone, 7);
        tube({.86f * i, 6.1f, 0}, {3.13f * i, 5.14f, .23f}, .347f, stone, 7);
    }
    taper({0, 3.6f, 0}, {0, 6.361f, 0}, .694f, .968f, ivory, 9);
    orb({0, 7.15f, 0}, {.698f, .791f, .69f}, ivory, 9, 5);
}

void library(float width, float d) {
    setback(21.65f, 27.53f, width - 15.13f, d - 3.f, ivory, 24);
    {
        Frame roof(at(-X * 7) * ry(PI / 2));
        setback(27.51f, 33.36f, d - 21, 49.77f, stone, 24);
        Frame ridge(ry(PI * .5f));
        gable(33.35f, 38.2f, 49.93f, d - 20.97f, stone, lead);
    }
    for (int i : {-1, 1}) {
        Frame front(at({(i > 0 ? width * .5f - 6.18f : -width * .5f + 1.127f), 0, 0}) * ry(i * PI / 2));
        box({0, 11.007f, 0}, {d - 2, 21.91f, .35f}, ivory);
        for (float h : {2.12f, 7.16f, 19.35f, 21.63f}) box({0, h, .31f}, {d - .13f, .533f, 1.5f}, stone);
        for (int j = -7; j <= 7; j++) {
            if (i > 0 && abs(j) < 3) continue;
            Frame glass(at(X * (7.43f * j) + Z * .214f));
            archedGlass(8.21f, 15.45f, 2.5f, granite, pane, 3);
        }
    }
    {
        Frame front(at(X * (width * .5f + .081f)) * ry(PI * .5f));
        box({0, 11.597f, -3.04f}, {29.815f, 22.895f, 6.477f}, stone);
        for (int i = -1; i <= 1; i++) {
            Frame bay(at(X * (8.49f * i) + Z * .414f));
            archedGlass(2.7f, 12.25f, 3.261f, bronze, pane);
            box({0, 6.324f, .286f}, {6.87f, .341f, .732f}, brass, STEEL);
        }
        for (int i = -3; i <= 3; i += 2) colonnade(3.521f, 17.17f, i * 4.312f, .742f, ivory);
        for (float y : {2.571f, 18.221f, 20.364f, 22.721f}) box({0, y, .617f}, {30.72f, .584f, 2.913f}, ivory);
        label("THE NEW YORK PUBLIC LIBRARY", {0, 19.267f, .582f}, 27.49f, 1.117f, bronze, DECAL, micro);
        for (int i = 0; i < 6; i++)
            box({0, .333f + i * .381f, 2.833f - i * .437f}, {28.14f, .465f, 5.71f - .85f * i}, stone);
        for (int i : {-1, 1}) {
            Frame pedestal(at({i * 15.778f, 0, 4.387f}));
            box({0, 1.12f, 0}, {2.05f, 2.24f, 3.633f}, granite);
            box({0, 2.195f, 0}, {2.317f, .367f, 3.987f}, ivory);
            V lion = color(0xccb19a);
            orb({0, 2.958f, -.331f}, {.724f, .693f, 1.45f}, lion, 8, 5, STONE, false);
            orb({0, 3.56f, .665f}, {.816f, .886f, .623f}, granite, 10, 6, STONE, false);
            orb({0, 3.67f, 1.066f}, {.537f, .622f, .474f}, lion, 9, 6, STONE, false);
            orb({0, 3.487f, 1.506f}, {.339f, .255f, .238f}, ivory, 8, 4, STONE, false);
            for (int j : {-1, 1}) {
                orb({.463f * j, 2.59f, 1.124f}, {.214f, .275f, .822f}, lion, 7, 4, STONE, false);
                orb({.348f * j, 4.134f, .962f}, {.144f, .195f, .139f}, lion, 7, 4, STONE, false);
                orb({.236f * j, 3.816f, 1.443f}, {.065f, .048f, .053f}, pane, 5, 3);
            }
        }
    }
}

void arena(float width, float height) {
    {
        Frame stadium(at(X * (-15.85f)));
        V band = color(0xb5a18d);
        tube(Y * 9.28f, Y * (height - 1.32f), 64.66f, band, 96, PAINT, false);
        tube(Y * (height - 3.22f), Y * height, 64.99f, stone, 96, PAINT, true);
        tube(Y * 9.315f, Y * 13.666f, 65.11f, pane, 96, GLASS, false);
        tube(Y * height, Y * (height + 1.219f), 14.63f, lead, 48, STEEL);
        for (int i = 0; i < 48; i++) {
            Frame radial(ry(i * TAU / 48));
            box({0, (height + 12) * .5f, 64.6f}, {.957f, height - 12, 1.511f}, stone);
            box({0, 28, 64.891f}, {.247f, 25.62f, 1.396f}, ivory);
            box({4.22f, 16.761f, 64.4f}, {4.12f, 2.414f, .412f}, granite);
            strip({0, height + .981f, 14.24f}, {0, height + .583f, 64.6f}, X * .255f, silver, STEEL);
            if (i % 6 == 0) box({0, height + 1.143f, 47.f}, {2.174f, 2.52f, 3.414f}, lead, STEEL);
        }
        for (int i : {-1, 1}) {
            Frame marquee(ry(i < 0 ? PI : 0));
            for (int j = -3; j <= 3; j++) {
                Frame poster(ry(j * .131f));
                box({0, 26.1f, 65.431f}, {7.431f, 16.82f, .734f}, ink);
                box({0, 26.1f, 65.821f}, {6.96f, 15.998f, .152f}, j % 2 ? color(0xe84c28) : color(0x194775));
                label(j % 2 ? "99" : "NY", {0, 26.201f, 65.963f}, 6.406f, 6.429f, white, DECAL, heavy);
                label(j % 2 ? "HOOPS" : "THE GARDEN", {0, 20.521f, 65.964f}, 6.52f, .831f, milk);
            }
        }
    }
    Frame concourse(at(X * (width * .5f)) * ry(PI * .5f));
    box({0, 14.08f, -19.29f}, {47.9f, 12.3f, 39.026f}, color(0x807168), 24);
    box({0, 17.5f, .456f}, {49.502f, 6.84f, 1.106f}, pane);
    label("MADISON SQUARE GARDEN", {0, 17.49f, 1.122f}, 46.24f, 3.683f, white, LIT, heavy);
    portal("PENN STATION", 19.66f, lead, silver, 7);
    for (int i : {-1, 1}) {
        box({i * 16.53f, 6.87f, .23f}, {12.4f, 12.56f, .662f}, color(0x244c80));
        label("NY", {i * 16.53f, 7.218f, .579f}, 10.47f, 6.19f, white);
    }
}

void star(float x, float y, float z, float r, V c) {
    auto pt = [&](int j) {
        float a = j * TAU / 10;
        return V(x, y, z) + V(-sinf(a), cosf(a)) * ((j % 2 ? .441f : 1.f) * r);
    };
    for (int j = 0; j < 10; j++) tri({x, y, z}, pt(j), pt(j + 1), c, PAINT, Z);
}

void heraldSquare(float height) {
    V burgundy = color(0x9d2430);
    {
        Frame western(at({-47, 0, 2.23f}));
        setback(43.61f, 64.6f, 111.8f, 53.91f, stone, 24);
        setback(64.6f, 79.39f, 87.11f, 44.08f, stone, 24);
        setback(79.39f, height, 59.84f, 33.4f, stone);
    }
    {
        Frame east(at(X * 101.84f) * ry(.5f * PI + .369f));
        for (int i = -3; i <= 3; i++) {
            float x = i * 6.965f;
            box({x, 23.25f, .231f}, {.76f, 37.01f, 1.09f}, ivory);
            box({x, 39.943f, .552f}, {1.41f, 1.939f, 1.301f}, ivory);
        }
        for (float y : {11.f, 33.45f, 41.628f, 43.351f}) box({0, y, .469f}, {46.9f, .792f, 2.426f}, stone);
        portal("MACY'S", 17.581f, stone, brass, 5);
        box({0, 24.013f, 1.41f}, {31.584f, 19.469f, .88f}, ivory);
        box({0, 24.013f, 1.918f}, {30.403f, 18.646f, .288f}, burgundy);
        star(0, 27.691f, 2.237f, 4.519f, white);
        label("MACY'S", {0, 19.905f, 2.178f}, 26.93f, 5.327f, white, LIT, heavy);
    }
    // Broadway and 34th St vitrines share the maroon canvas awnings.
    for (int i : {-1, 1}) {
        Frame street(at({0, 0, i * 30.73f}) * ry(i < 0 ? PI : 0));
        for (int j = -10; j <= 10; j++) {
            float x = j * 8.24f;
            box({x, 2.883f, .121f}, {7.721f, 5.48f, .931f}, lead, GLASS);
            quad({x - 4.02f, 4.63f, 1.871f}, {x + 4.02f, 4.63f, 1.871f}, {x + 4.02f, 5.806f, .361f},
                 {x - 4.02f, 5.806f, .361f}, burgundy, CLOTH);
            box({x, 4.32f, 1.779f}, {8.033f, .735f, .285f}, burgundy, CLOTH);
            star(x, 4.32f, 1.932f, .335f, white);
            box({x + 4.12f, 22.14f, .134f}, {.782f, 43.01f, .978f}, ivory);
            if (j % 4 == 0) {
                box({x, 16.82f, 1.17f}, {4.989f, 13.111f, .693f}, burgundy);
                star(x, 19.374f, 1.592f, 2.087f, white);
                label("MACY'S", {x, 14.747f, 1.603f}, 4.267f, 1.603f, white);
            }
        }
        for (float y : {6.221f, 27.831f, 36.367f, 42.71f}) box({0, y, .879f}, {174.72f, .671f, 1.764f}, stone);
    }
}

void lancet(float x, float low, float h, float r, V trim, bool detailed) {
    V bottom(x, low, 0), point(x, low + h, 0);
    float spring = low + h - r * 1.416f;
    V tint = color(0x273a56);
    box({x, (low + spring) * .5f, -.063f}, {2 * r, spring - low, .159f}, tint, GLASS);
    tri({x - r, spring, 0}, {x + r, spring, 0}, point, tint, GLASS, Z);
    for (int i : {-1, 1}) {
        V edge(x + i * r, spring, .071f);
        strip({edge.x, low, .071f}, edge, X * .111f, trim);
        strip(edge, point + Z * .073f, Y * .171f, trim);
        if (detailed) box({x + i * .45f * r, (low + spring) * .5f, .127f}, {.042f, spring - low, .137f}, trim);
    }
    strip(bottom + Z * .081f, point + Z * .081f, X * .082f, trim);
}

void cathedral(float w) {
    V marble = color(0xe1ded0), pale = color(0xeeece1), slate = color(0x506265);
    // Rotate the whole nave so local +Z is the great Fifth Ave entrance.
    Frame west(ry(-PI * .5f));
    box({0, 15.812f, 7.62f}, {36.8f, 12.22f, 87.4f}, marble);
    // Limestone base and lower side chapels.
    for (int i : {-1, 1}) {
        Frame aisle(ry(i > 0 ? 0 : PI));
        for (int j : {-1, 1}) {
            float wall = j > 0 ? 32.096f : -25.432f, span = j > 0 ? 34.19f : 21.897f;
            Frame foot(at({18.55f, 0, wall * i}) * ry(PI * .5f));
            box({0, 5.62f, 0}, {span, 11.33f, 1.94f}, marble);
            for (float y : {1.483f, 9.337f}) box({0, y, .912f}, {span + .15f, .649f, .681f}, ivory);
            int count = j > 0 ? 5 : 3;
            for (int k = 0; k < count; k++) {
                Frame niche(at({(k - (count - 1) * .5f) * 6.31f, 0, 1.021f}));
                lancet(0, 2.11f, 6.597f, .898f, granite, false);
            }
        }
        Frame flank(at(X * 22.99f) * ry(PI * .5f));
        box({0, 6.62f, 0}, {31.133f, 13.541f, .991f}, marble);
        box({0, 20.31f, -.11f}, {18.88f, 17.477f, 1.336f}, ivory);
        Frame doorway(at(Z * .556f));
        for (int j = -1; j <= 1; j++) lancet(4.379f * j, 7.85f, 15.74f, 1.86f, stone, true);
        box({0, 3.86f, 0}, {8.39f, 7.717f, .78f}, bronze, STEEL);
    }
    box({0, 24.89f, 7.941f}, {15.27f, 16.213f, 90.7f}, ivory);
    {
        Frame nave(at({0, 0, 7.941f}));
        gable(32.94f, 42.32f, 15.94f, 91.203f, marble, slate);
    }
    {
        Frame transept(ry(PI / 2));
        box({0, 5.411f, 0}, {31.38f, 11.01f, 46.53f}, marble);
        box({0, 21.738f, 0}, {18.703f, 22.943f, 45.679f}, marble);
        gable(33.17f, 42.005f, 18.91f, 45.96f, marble, slate);
    }
    for (int i : {-1, 1}) {
        Frame aisle(ry(i > 0 ? 0 : PI));
        for (int j = -5; j <= 6; j++) {
            if (abs(j) < 2) continue;
            float z = j * 6.1f * i;
            box({18.388f, 16.987f, z}, {1.33f, 17.9f, 1.51f}, pale);
            taper({18.388f, 25.94f, z}, {18.388f, 31.08f, z}, .92f, .052f, ivory, 5);
            box({7.63f, 19.52f, z}, {1.425f, 26.376f, 1.576f}, marble);
            taper({7.66f, 32.7f, z}, {7.66f, 36.9f, z}, .824f, .081f, pale, 5);
            for (float y : {20.8f, 23.46f}) {
                V foot(18.389f, y, z), mid(13.114f, y + 1.789f, z), end(7.41f, y + 5.917f, z);
                tube(foot, mid, .397f, ivory, 4);
                tube(mid, end, .396f, ivory, 4);
            }
            Frame arch(at({18.46f, 0, z - (j > 0 ? 2.9f : -2.9f) * i}) * ry(PI * .5f));
            lancet(0, 10.883f, 10.21f, 1.939f, pale, true);
        }
    }
    Frame greatGate(at({0, 0, w * .5f}));
    box({0, 14.99f, -3.47f}, {18.496f, 29.929f, 7.55f}, marble);
    gable(29.4f, 42.9f, 19.14f, 3.15f, pale, slate);
    {
        Frame tympanum(at(Z * .36f));
        lancet(0, 1.91f, 15.06f, 5.19f, stone, true);
        for (int i = -3; i <= 3; i++) {
            float h = 4.963f - abs(i) * .84f;
            box({1.097f * i, 9.284f + h * .5f, .217f}, {.221f, h, .332f}, ivory);
            taper({1.097f * i, 9.284f + h, .217f}, {1.097f * i, 10.471f + h, .217f}, .305f, .022f, pale, 5);
        }
    }
    box({0, 4.55f, .397f}, {6.933f, 8.976f, .47f}, bronze, STEEL);
    for (int i = -1; i <= 1; i++) box({i * 2.146f, 4.39f, .658f}, {1.739f, 8.351f, .086f}, color(0x663e2f));
    for (int i : {-1, 1})
        for (int j = 0; j < 3; j++) {
            V a((5.26f + j * .46f) * i, 9.68f, .71f);
            tube({a.x, 0, a.z}, a, .198f, stone, 6);
            tube(a, {0, 16.938f + j * .43f, a.z}, .198f, stone, 6);
        }
    {
        Frame rose(at({0, 23.18f, .623f}));
        tube({}, Z * .16f, 5.38f, color(0x2d4165), 28, GLASS);
        for (float r : {1.3f, 4.009f, 5.241f}) ring(Z * .22f, r, .143f, pale, PAINT, 26, 4);
        for (int i = 0; i < 14; i++) {
            Frame spoke(rz(i * TAU / 14));
            strip({0, 1.29f, .239f}, {0, 5.38f, .239f}, X * .168f, pale);
            tri({.41f, 1.453f, .203f}, {.37f, 3.87f, .203f}, {1.314f, 3.655f, .203f},
                i % 2 ? copper : color(0x744c62));
        }
    }
    box({0, 43.1f, 0}, {.443f, 6.42f, .44f}, brass);
    box({0, 44.8f, 0}, {3.32f, .451f, .44f}, brass);
    for (int i : {-1, 1}) {
        Frame north(at({i * 13.971f, 0, -4.274f}));
        box({0, 32.78f, 0}, {10.78f, 45.7f, 10.91f}, marble);
        box({0, 5.8f, .473f}, {10.879f, 11.681f, 10.091f}, marble);
        {
            Frame doors(at(Z * 5.67f));
            lancet(0, .09f, 10.3f, 3.07f, stone, true);
            box({0, 2.668f, .159f}, {4.231f, 5.14f, .318f}, bronze, STEEL);
            for (int j : {-1, 1}) {
                box({j * 1.04f, 2.611f, .394f}, {1.823f, 4.847f, .22f}, color(0x764334));
                box({j * .329f, 2.611f, .557f}, {.106f, 1.121f, .137f}, bronze);
                colonnade(1.1f, 5.61f, j * 3.751f, .388f, pale);
                tube({j * 3.751f, 6.52f, .636f}, {0, 11.355f, .636f}, .383f, pale, 5);
            }
        }
        for (float y : {12.44f, 22.7f, 31.6f, 36.91f, 43.66f, 54.69f})
            box({0, y, 0}, {11.613f, .78f, 11.79f}, ivory);
        for (int k = 0; k < 4; k++) {
            Frame side(ry(k * PI * .5f) * at(Z * 5.497f));
            lancet(0, 13.4f, 8.56f, 2.521f, pale, true);
            lancet(0, 23.48f, 7.27f, 2.111f, pale, false);
            for (int j : {-1, 1}) {
                lancet(j * 1.761f, 37.68f, 14.921f, 1.501f, ivory, true);
                box({j * 4.26f, 35.511f, 0}, {1.371f, 41.9f, 1.321f}, ivory);
                taper({j * 4.261f, 56.1f, 0}, {j * 4.26f, 63.57f, 0}, .972f, .047f, stone, 6);
            }
        }
        taper(Y * 55.36f, Y * 63, 5.525f, 4.243f, ivory, 8, PAINT, true, false);
        taper(Y * 62.87f, Y * 98.476f, 4.242f, .181f, marble, 8, PAINT, true, false);
        for (int k = 0; k < 8; k++) {
            Frame side(ry(k * PI / 4));
            taper({0, 57.17f, 4.86f}, {0, 97.47f, .422f}, .268f, .077f, granite, 4);
        }
        tube(Y * 98.1f, Y * 100.74f, .159f, brass, 5);
        box({0, 99.73f, 0}, {1.74f, .248f, .241f}, brass);
    }
}

}  // namespace

}  // namespace midtownArt

float landmark(int bin, V center, float width, float depth, float height) {
    using namespace midtownArt;
    Frame site(at(center));
    switch (bin) {
    case 1015862:
        empire(width, depth);
        return 21.89f;
    case 1036156:
        chrysler(width);
        return 27.94f;
    case 1076262:
        rockefeller(width, depth);
        return 33.92f;
    case 1083875:
        unitedNations(width, depth, height);
        return 3.2f;
    case 1016278:
        flatiron(height);
        return height;
    case 1085630:
        metLife();
        return 47.85f;
    case 1035381:
        grandCentral(depth);
        return 25.94f;
    case 1034194:
        library(width, depth);
        return 21.72f;
    case 1015219:
        heraldSquare(height);
        return 43.65f;
    case 1082908:
        arena(width, height);
        return 9.5f;
    case 1081150:
        cathedral(width);
        return 10.62f;
    default:
        return height;
    }
}

bool signatureBuilding(int bin) {
    for (int id :
         {1015862, 1036156, 1035381, 1085630, 1076262, 1016278, 1081150, 1083875, 1034194, 1015219, 1082908})
        if (id == bin) return true;
    return false;
}

string neighborhood(V p) {
    if (p.x < -481) return "HUDSON PIERS";
    if (p.z < -1600 && p.z > -1796 && p.x > 534 && p.x < 850) return "PENN STATION";
    if (abs(p.x - 1122) < 76 && abs(p.z + 1808) < 93) return "HERALD SQUARE";
    if (abs(p.x - 1902) < 65 && abs(p.z + 2451) < 95) return "CHRYSLER BUILDING";
    if (abs(p.x - 1450) < 54 && abs(p.z + 3114) < 69) return "ST PATRICK'S";
    if (p.x > 1970 && p.z < -2720 && p.z > -3240) return "TURTLE BAY";
    if (p.z > -195) return "14 ST  /  DOWNTOWN";
    if (p.x < 0 && p.z > -2150 && p.z < -1340) return "WEST SIDE YARDS";
    if (p.x < 755) return p.z < -2180 ? "HELL'S KITCHEN" : "CHELSEA";
    if (p.x > 2380 && p.z < -2220 && p.z > -2790) return "UNITED NATIONS";
    if (p.x > 2210 && p.z > -1760) return p.z > -974 ? "STUYVESANT TOWN" : "KIPS BAY";
    if (p.z > -838 && p.x > 1550 && p.x < 2120) return "UNION SQUARE";
    if (p.z > -1290) return p.x < 1745 ? "FLATIRON" : "GRAMERCY";
    if (p.z > -2120 && p.x > 1720) return "MURRAY HILL";
    if (p.z > -1910) return p.x < 1100 ? "PENN STATION" : "EMPIRE STATE";
    if (p.z > -2428 && p.x < 1120) return "GARMENT DISTRICT";
    if (p.z > -2428 && p.x < 1435) return "BRYANT PARK";
    if (p.x < 1100 && p.z > -3120) return "TIMES SQUARE";
    if (p.x > 1580 && p.x < 2000 && p.z > -2690) return "GRAND CENTRAL";
    if (p.x < 1470 && p.z < -2840 && p.z > -3160) return "ROCKEFELLER CENTER";
    if (p.z < -3650) return "CENTRAL PARK SOUTH";
    if (p.x > 1850) return p.x > 2220 ? "TURTLE BAY" : "MIDTOWN EAST";
    return p.x < 1100 ? "THEATER DISTRICT" : "FIFTH AVENUE";
}
