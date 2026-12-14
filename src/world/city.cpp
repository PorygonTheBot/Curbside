#include "world/city.h"

#include "render/mesh.h"
#include "render/palette.h"
#include "render/text.h"
#include "world/layout.h"
#include "world/metro.h"
#include "world/props.h"
#include "world/terrain.h"

namespace {

void hydrant(V p) {
    solid(p, .42f, .46f, .9f);
    Frame local(at(p));
    V col = color(0xcb3822);
    tube(Y * .15f, Y * .86f, .165f, col);
    for (float y : {.17f, .23f, .76f, .86f}) tube(Y * y, Y * (y + .059f), .209f, col);
    orb(Y * .89f, {.177f, .129f, .177f}, col);
    tube(Y * .982f, Y * 1.085f, .056f, iron, 6);
    tube({0, .587f, -.253f}, {0, .587f, .253f}, .109f, col, 8);
}

}  // namespace

void plaza() {
    // Raised stone fountain with a stepped lip and two bowls.
    solid(fountain, 5.3f, 5.3f, .64f);
    solid(fountain, 1.44f, 1.44f, 2.37f);
    Frame f(at(fountain));
    V sand = color(0xc3b299);
    tube(Y * .1f, Y * .41f, 2.96f, sand, 36, STONE);
    tube(Y * .41f, Y * .555f, 2.81f, iron, 36);
    for (int i = 0; i < 36; i++) {
        Frame b(ry(i * TAU / 36));
        box({0, .546f, 2.78f}, {.487f, .23f, .352f}, sand, STONE);
    }
    taper(Y * .55f, Y * 1.6f, .6f, .31f, sand, 16, STONE);
    taper(Y * 1.49f, Y * 1.77f, .39f, 1.13f, sand, 26, STONE);
    tube(Y * 1.77f, Y * 1.91f, 1.146f, sand, 26, STONE);
    taper(Y * 1.9f, Y * 2.53f, .26f, .14f, sand, 16, STONE);
    orb(Y * 2.51f, {.324f, .324f, .324f}, color(0x487f77), 10, 6, STEEL);
}

void waterFeatures() {
    out = &water;
    for (auto w : puddles) {
        // Disturbed, uneven shore with a second layer of detail in the shader.
        auto pt = [&](float a) {
            float t = 1 + .11f * sinf(a * 5 + .32f) + .078f * cosf(7 * a) + .09f * cosf(a * 3);
            return w.p + V(w.w * t * cosf(a), 0, w.d * t * sinf(a));
        };
        for (int k = 0; k < 50; k++) tri(w.p, pt((k + 1) * TAU / 50), pt(k * TAU / 50), steel, POND, Y);
    }
    for (int i = 0; i < 36; i++) {
        for (V h : {fountain + Y * .58f, fountain + Y * 1.913f}) {
            float r = h.y < 1 ? 2.66f : 1.093f;
            tri(h, h + forward((i + 1) * TAU / 36) * r, h + forward(i * TAU / 36) * r, mint, POOL, Y);
        }
    }
    out = &town;
}

namespace {

void citySlab(float x, float z, float w, float d, V c = color(0xb7ae9e)) {
    pavement.push_back({{x, 0, z}, w * .5f, d * .5f, .105f});
    box({x, .002f, z}, {w, .206f, d}, c, SLAB);
    for (int i : {-1, 1}) {
        box({x + i * (w * .5f - .09f), .022f, z}, {.176f, .174f, d}, milk * .77f, STONE);
        box({x, .022f, z + i * (d * .5f - .09f)}, {w, .174f, .175f}, milk * .77f, STONE);
    }
}

}  // namespace

void asphalt(V a, V b, bool doubleLine) {
    auto r = rightOf(unit(b - a));
    a.y = b.y = .013f;
    for (int i : {-1, 1}) {
        if (doubleLine) strip(a + r * i * .146f, b + r * i * .146f, r * .066f, color(0xf1b64d), DECAL);
        strip(a + r * i * 6.95f, b + r * i * 6.95f, r * .054f, milk, DECAL);
        if (!doubleLine) continue;
        for (float u = 0; u + 2.4f < len(b - a); u += 6.3f) {
            V v = a + unit(b - a) * u + r * 3.74f * i;
            strip(v, v + unit(b - a) * 2.4f, r * .066f, milk, DECAL);
        }
    }
}

namespace {

void crossingPaint(V p) {
    for (int i : {-1, 1})
        for (int j = -6; j <= 6; j++) {
            V o = p + Y * .016f;
            face(o + V(i * 8.8f, 0, j), Z * .249f, X * .94f, milk, DECAL);
            face(o + V(j, 0, i * 8.8f), Z * .94f, X * .249f, milk, DECAL);
        }
}

}  // namespace

void row(V p, V f, float width, int id, int floors, bool jersey) {
    float angle = heading(-f) * -1;
    int count = max(1, int(width / 14 + .52f));
    float w = width / count;
    const float depth = 12;
    V dir = rightOf(-f);
    for (int i = 0; i < count; i++) {
        V o = p + dir * ((i + .5f) * w - width * .5f);
        int h = floors + pick(jersey ? 2 : 4);
        building(o, angle, w - .025f, h, (i + id) % 20, depth, (!jersey && i == 0 && id % 2 == 0));
        Frame local(at(o) * ry(angle));
        // Rear windows, loading doors, side parapets and wall ads.
        {
            Frame rear(at({0, 0, -depth}) * ry(PI));
            box({0, 1.98f, .03f}, {w * .56f, 3.89f, .11f}, iron, STEEL);
            for (int l = 0; l < 12; l++) face({0, .26f + l * .31f, .1f}, X * (w * .274f), Y * .016f, steel);
            for (int k = 0; k < h; k++)
                for (int j = -1; j <= 1; j++)
                    face({j * w * .28f, 6 + k * 3.11f, .056f}, X * .81f, Y * .95f, iron, GLASS);
        }
        for (int j : {-1, 1})
            if ((j < 0 ? i == 0 : i == count - 1)) {
                Frame wall(at({w * j * .5f, 0, -depth * .5f}) * ry(PI * .5f * j));
                V c = jersey ? color(0xad4c34) : color(0x1e5861);
                box({0, 5.12f, .064f}, {10.15f, 6.24f, .124f}, c, STONE);
                label(jersey ? "PORT" : "RIDE", {0, 6.55f, .14f}, 8.12f, 1.94f, lemon, DECAL, heavy);
                label(jersey ? "JERSEY" : "THE CITY", {0, 4.51f, .14f}, 8.5f, 1.17f, milk, DECAL, heavy);
                label(jersey ? "WAREHOUSE  07" : "NYC  /  1999", {0, 2.95f, .14f}, 6.62f, .48f, milk);
                for (int k = 2; k < h; k++)
                    for (int v = -1; v <= 1; v++)
                        face({v * 3.f, 6 + k * 3.11f, .041f}, X * .81f, Y * 1.03f, iron, GLASS);
            }
    }
    solid(p - f * (depth * .5f), abs(f.z) * width + abs(f.x) * depth, abs(f.x) * width + abs(f.z) * depth,
          5.15f + floors * 3.11f);
}

void tower(V p, float w, float d, float h, int id) {
    Frame b(at(p));
    V col = mix(color(0x536376), color(0xac947c), .16f * (id % 7));
    box(Y * (h * .5f), {w, h, d}, col, STONE);
    for (int i : {-1, 1}) {
        for (float y = 2.6f; y < h - 1; y += 3.22f) {
            face({0, y, d * .5f * i + .028f * i}, X * (w * .457f), Y * .94f, iron, GLASS);
            face({w * .5f * i + .028f * i, y, 0}, Z * (d * .457f), Y * .94f, iron, GLASS);
        }
        for (float x = -w * .39f; x < w * .42f; x += 2.84f) box({x, h * .5f, d * .5f * i}, {.23f, h, .29f}, col);
    }
    box({0, h + 1.28f, 0}, {w * .74f, 2.62f, d * .83f}, col * .84f);
    if (id % 3 == 0) {
        box({0, h + 4.33f, 0}, {w * .53f, 6.16f, d * .52f}, col);
        taper(Y * (h + 7), Y * (h + 12), w * .20f, .6f, steel, 8);
        tube(Y * (h + 11), Y * (h + 19), .23f, steel, 7);
    }
}

namespace {

void warehouse(V p, float w, float d, int id) {
    solid(p, w, d, 10);
    Frame local(at(p));
    V c = id % 2 ? color(0x94513a) : color(0x577079);
    box(Y * 5, {w, 10, d}, c, BRICK);
    box(Y * 9.9f, {w + .33f, .52f, d + .33f}, iron);
    for (int side : {-1, 1}) {
        Frame wall(at(Z * (side * d * .5f)) * ry(side == 1 ? 0 : PI));
        for (int k = -1; k <= 1; k++) {
            float x = k * w * .3f;
            box({x, 2.67f, .07f}, {w * .224f, 5.18f, .14f}, iron, STEEL);
            for (int i = 0; i < 12; i++) face({x, .46f + i * .41f, .16f}, X * (w * .106f), Y * .025f, steel);
            for (int j : {-1, 1})
                tube({x + j * w * .115f, .1f, .41f}, {x + j * w * .115f, 1.25f, .41f}, .093f, lemon, 6);
        }
        label(id % 2 ? "GARDEN FREIGHT" : "HUDSON TRANSIT", {0, 7.43f, .16f}, w * .89f, 1.53f, milk, DECAL, heavy);
    }
    for (int j : {-1, 1}) {
        Frame end(at(X * (j * w * .5f)) * ry(PI * .5f * j));
        label(fmt("0%d", id % 10), {0, 5, .096f}, d * .64f, 4.42f, lemon, DECAL, heavy);
    }
}

void greens(V p, float w, float d) {
    box(p + Y * .104f, {w, .025f, d}, color(0x789454), LEAVES);
    for (int i : {-1, 1})
        for (int j : {-1, 1}) tree(p + V(i * w * .36f, 0, j * d * .34f), 1.33f);
}

void portCrane(V p) {
    Frame crane(at(p));
    V c = color(0xbd482d);
    solid(p, 7, 8, 25);
    for (float j : {-1, 1}) {
        for (float k : {-1, 1}) tube({3 * j, 0, 3 * k}, {1.5f * j, 18, 2 * k}, .52f, c, 5);
        box({6, 17, 2 * j}, {45, 1.34f, .82f}, c);
        tube({0, 17, 2 * j}, {-3, 25, 1 * j}, .52f, c, 5);
        for (float a : {-16, 16, 28}) tube({-3, 25, 1 * j}, {a, 17, 2 * j}, .095f, iron, 5);
    }
    box({4, 16, 0}, {4, 3, 4}, lemon);
    box({4.02f, 16.51f, 0}, {4.13f, 1.18f, 4.12f}, iron, GLASS);
    for (float i : {-1, 1}) tube({19, 17, i}, {19, 7, i}, .059f, iron, 6);
    box({19, 7, 0}, {2, .48f, 3}, c);
}

}  // namespace

void cities() {
    // Skyline silhouettes sit beyond the playable quays.
    for (int i = 0; i < 96; i++) {
        bool nj = i >= 54;
        V p(nj ? rnd(-530, -300) : rnd(-97, 193), 0, (i % 2 ? -1 : 1) * rnd(148, 206));
        if (i % 3 == 0) p = {nj ? rnd(-566, -512) : rnd(147, 201), 0, rnd(-150, 150)};
        tower(p.z < -140 ? V(p.x, 0, -p.z + 54) : p, rnd(10, 23), rnd(10, 20), rnd(22, nj ? 52 : 89), i);
    }
    for (int city = 0; city < 2; city++) {
        bool nj = city == 1;
        float left = nj ? westEnd : eastBank, right = nj ? westBank : eastEnd;
        int first = nj ? 0 : 3, last = nj ? 2 : 6;
        face({(left + right) * .5f, 0, 0}, Z * limitZ, X * ((right - left) * .5f), color(0x595967), ROAD);
        for (float z : crossStreets) {
            float a = left;
            for (int m = first; m <= last; m++) {
                float x = avenues[m];
                asphalt({a, 0, z}, {x - 10, 0, z});
                a = x + 10;
                crossingPaint({x, 0, z});
                lamp({x + 8.48f, 0, z - 8.55f}, -X, true);
                lamp({x - 8.48f, 0, z + 8.55f}, X, true);
            }
            asphalt({a, 0, z}, {right, 0, z});
        }
        for (int m = first; m <= last; m++) {
            float x = avenues[m], a = -limitZ;
            for (float z : crossStreets) {
                asphalt({x, 0, a}, {x, 0, z - 10});
                a = z + 10;
            }
            asphalt({x, 0, a}, {x, 0, limitZ});
        }
        for (int m = first; m < last; m++)
            for (int n = 0; n < 3; n++) {
                float x = (avenues[m] + avenues[m + 1]) * .5f, z = (crossStreets[n] + crossStreets[n + 1]) * .5f;
                float w = avenues[m + 1] - avenues[m] - 15, d = crossStreets[n + 1] - crossStreets[n] - 15;
                V p(x, 0, z);
                if (m == 4 && n == 1) continue;
                citySlab(x, z, w, d, nj ? color(0xada69c) : color(0xbeb4a6));
                if (nj && m == 0) {
                    warehouse(p + Z * (d * .23f), w - 15, min(21.f, d * .36f), 3 + n);
                    if (d > 40) warehouse(p - Z * (d * .27f), w - 19, 14, 8 + n);
                } else if (nj && m == 1 && n == 1) {
                    warehouse(p + X * (-18.5f), 13, 47, 6);
                    greens(p + V(5, 0, 30), 32, 6);
                } else if (nj && m == 1 && n == 2) {
                    greens(p + V(11, 0, -14), 25, 15);
                    greens(p + V(13, 0, 15), 23, 11);
                    for (int s : {-1, 1}) bench(p + V(2, 0, s * 6.f), X);
                } else if (m == 3 && n == 1) {
                    row(p - X * (w * .5f - 16), X, d - 12, 12, 2, false);
                    for (int j : {-1, 1}) tree(p + V(14, 0, 33 * j), 1.4f);
                } else if (m == 4 && n == 2) {
                    greens(p, w - 9, d - 11);
                    for (int j : {-1, 1}) bench(p + V(j * (w * .5f - 3.49f), 0, 0), Z);
                } else if (d > 47) {
                    for (int s : {-1, 1})
                        row(p + X * (s * (w * .5f - 5)), X * s, d - 12, m * 2 + n + (s + 1) * 3, 3, nj);
                } else if (w >= 44) {
                    for (int s : {-1, 1})
                        row(p + Z * (s * (d * .5f - 4.8f)), Z * s, w - 11, 4 * m + n + s + 3, 2, nj);
                } else {
                    tower(p, w - 10, d - 11, 46, 6);
                    solid(p, w - 10, d - 11, 47);
                }
                for (int s : {-1, 1}) {
                    tree(p + V((w * .5f - 1.44f) * s, 0, -d * .23f), 1.1f);
                    if (d > 45) hydrant(p + V((w * .5f - 1.04f) * s, 0, d * .19f));
                }
            }
        // Framing the outer roads keeps the grid legible from a moving car.
        for (int s : {-1, 1}) {
            if (!nj && s < 0) continue;
            float z = s * 128.f;
            for (float x = left + 18; x < right - 9; x += 29) {
                if (nj && s > 0)
                    warehouse({x, 0, z}, 24, 10, int(x + 600));
                else {
                    float h = rnd(13, nj ? 26 : 53);
                    tower({x, 0, z}, 25, 11, h, pick(5));
                    solid({x, 0, z}, 25, 11, h);
                }
            }
        }
        float outer = nj ? -485 : 123;
        for (int i = 0; i < 8; i++) {
            V p(outer, 0, -108 + 30 * i);
            if (nj)
                warehouse(p, 11, 23, i);
            else {
                tower(p, 14, 24, 30 + pick(39), i);
                solid(p, 14, 24, 33);
            }
        }
        for (int i : {-1, 1}) {
            float x = nj ? westBank : eastBank;
            float end = i > 0 ? limitZ : -limitZ, start = crossing + i * 10.6f;
            box({x, -2, (start + end) * .5f}, {.72f, 5.4f, abs(end - start)}, iron, STONE);
            tube({x, 1.03f, start}, {x, 1.03f, end}, .065f, steel, 6, STEEL);
            for (float z = start; abs(z) < limitZ; z += 5 * i)
                tube({x, .62f, z}, {x, 1.06f, z}, .067f, steel, 6, STEEL);
            for (float z : {-106.f, -54.f, 5.f, 71.f, 104.f})
                if (i == 1) lamp({x + (nj ? -3 : 3), 0, z}, nj ? -X : X);
        }
        for (float x : {left, right}) box({x, -2.24f, 0}, {.32f, 4.45f, limitZ * 2}, iron, STONE);
        for (int s : {-1, 1})
            if (nj || s > 0) box({(left + right) * .5f, 0, limitZ * s}, {right - left, 1.48f, .31f}, iron, STONE);
        box({outer + (nj ? -6.78f : 8.77f), 0, 0}, {.43f, 2.3f, limitZ * 2}, iron, STONE);
    }
    for (float z : {-86.f, -52.f, 86.f}) portCrane({-298, 0, z});
    for (int s : {-1, 1}) {
        for (float z : {-33.f, -4.f, 21.f}) tree({14.52f * s, 0, z}, 1.26f);
        bench({14.66f * s, 0, 10}, Z);
        box({16.35f * s, .046f, -9.77f}, {.26f, .093f, 72.7f}, milk * .84f, STONE);
        for (float z : {-45.f, 24.6f}) lamp({12.6f * s, 0, z}, -X * s);
    }
    plaza();
    puddles = {{{-4.52f, .016f, 12.25f}, 1.96f, 4.65f},
               {{3.76f, .016f, 21.55f}, 1.63f, 3.2f},
               {{-4, .016f, 6.4f}, 1.01f, 1.05f},
               {{-4.5f, .016f, -8.35f}, 5.3f, 2.66f},
               {{-24.05f, .016f, 12.4f}, 1.6f, 4.87f},
               {{26.37f, .016f, 14.33f}, 2.53f, 2.46f},
               {{-311, .016f, 16}, 4, 6},
               {{-394, .016f, -45}, 3.2f, 6.1f},
               {{-81, .016f, 33}, 3.45f, 2.2f},
               {{-83, .016f, 48}, 1.74f, 4.1f},
               {{-98, .016f, 41}, 4, 4},
               {{-67, .016f, -51}, 5.8f, 2.23f}};
}

namespace {

void gantry(float x, bool west) {
    V gray = color(0x607683), green = color(0x087964);
    for (int s : {-1, 1}) {
        tube({x, .1f, crossing + s * 9.9f}, {x, 7.72f, crossing + s * 9.9f}, .138f, gray, 9, STEEL);
        tube({x, .1f, crossing + s * 9.9f}, {x, .83f, crossing + s * 9.9f}, .26f, steel);
    }
    for (float y : {6.54f, 7.61f}) tube({x, y, crossing - 10}, {x, y, crossing + 10}, .098f, gray, 7);
    for (int i = 0; i < 20; i++) tube({x, 6.54f, crossing - 10 + i}, {x, 7.61f, crossing - 9 + i}, .064f, gray, 5);
    Frame signboard(at({x, 6.77f, crossing + (west ? -3.69f : 3.69f)}) * ry(west ? PI * .5f : -PI * .5f));
    box({0, 0, .21f}, {8.72f, 2.42f, .23f}, white);
    box({0, 0, .34f}, {8.56f, 2.24f, .063f}, green);
    label(west ? "JERSEY CITY" : "MANHATTAN", {0, .36f, .4f}, 7.4f, .87f, white);
    label("HUDSON BRIDGE", {0, -.61f, .4f}, 5.21f, .36f, milk);
    for (int i : {-1, 1}) {
        box({i * 3.32f, -.53f, .42f}, {.11f, .57f, .026f}, milk);
        tri({i * 3.32f, -.968f, .45f}, {i * 3.32f - .32f, -.59f, .45f}, {i * 3.32f + .32f, -.59f, .45f}, milk);
    }
}

}  // namespace

void hudson() {
    V beam = color(0x397482), highlight = color(0x80aeb7), asphaltColor = color(0x535867);
    float za = crossing;
    for (int i = 0; i < 90; i++) {
        float x = westBank + 2 * i;
        V a(x, deck(x), za), b(x + 2, deck(x + 2), za);
        Frame local(at(a) * rz(atan2f(b.y - a.y, 2)));
        float l = len(b - a);
        box({l * .5f, -.32f, 0}, {l + .035f, .64f, 21.6f}, asphaltColor, ROAD);
        for (int j : {-1, 1}) {
            box({l * .5f, .039f, 9.09f * j}, {l + .014f, .132f, 3.08f}, steel, SLAB);
            box({l * .5f, .24f, 10.64f * j}, {l + .024f, 1.27f, .26f}, beam);
            box({l * .5f, -.99f, 10.62f * j}, {l + .025f, .76f, .49f}, beam);
            for (float y : {.81f, 1.21f})
                box({l * .5f, y, 10.64f * j}, {l + .02f, .083f, .101f}, highlight, STEEL);
            box({0, .93f, 10.64f * j}, {.105f, .62f, .105f}, beam);
            for (float z : {.15f, 3.69f, 7.05f})
                if (z != 3.69f || i % 3 == 1)
                    face({l * .5f, .012f, z * j}, Z * .061f, X * (l * .501f), z > .2f ? milk : lemon, DECAL);
            if (i % 12 == 5) {
                V foot(0, .12f, j * 9.79f);
                tube(foot, foot + Y * 5.34f, .078f, iron, 7);
                tube(foot + Y * 5.33f, foot + Y * 5.95f - Z * 2.88f * j, .052f, iron, 7);
                orb(foot + Y * 5.9f - Z * 2.88f * j, {.25f, .116f, .52f}, milk, 7, 4, LIT);
            }
        }
        if (i % 9 == 0) face({.03f, .01f, 0}, Z * 7.5f, X * .029f, black);
    }
    for (float x : {-252.f, -152.f}) {
        float y = deck(x);
        for (int j : {-1, 1}) {
            V foot(x, -5, za + j * 11.87f);
            box(foot + Y * 2.5f, {8, 5, 4.8f}, iron, STONE);
            box({x, 18, foot.z}, {4.79f, 38, 2.27f}, beam, STEEL);
            for (int s : {-1, 1}) {
                box({x + s * 2.15f, 18, foot.z}, {.42f, 38, 2.75f}, highlight, STEEL);
                for (int i = 0; i < 6; i++)
                    tube({x - s * 2.23f, y + i * 5.1f, foot.z + 1.19f * j},
                         {x + s * 2.23f, y + (i + 1) * 5.1f, foot.z + 1.19f * j}, .17f, highlight, 5);
            }
            box({x, 36.87f, foot.z}, {5.34f, .91f, 3.55f}, highlight);
            orb({x, 37.65f, foot.z}, {.3f, .38f, .3f}, red, 7, 4, LIT);
        }
        for (float z : {14.5f, 22.6f, 31.f, 35.7f}) box({x, z, za}, {4.5f, 1.12f, 23.3f}, beam, STEEL);
        for (float h : {15.f, 23.f, 32.f})
            for (int j : {-1, 1})
                for (int i = 0; i < 4; i++) {
                    float l = za - 11 + 5.5f * i;
                    V a(x + 2.18f * j, h, l), v(0, h > 31 ? 3.1f : 7.55f, 5.5f);
                    tube(a, a + v, .177f, highlight, 5);
                    tube(a + Z * v.z, a + Y * v.y, .177f, highlight, 5);
                }
        for (int s : {-1, 1}) {
            Frame side(at({x + 2.4f * s, 14.4f, za}) * ry(PI * .5f * s));
            box({}, {12, 1.64f, .17f}, beam);
            label("HUDSON   /   1931", {0, 0, .096f}, 10.4f, .78f, milk);
        }
    }
    for (int j : {-1, 1}) {
        auto atCable = [&](float x) {
            float d = abs(x + 202);
            float y = d < 50 ? 12.f + 24 * (d / 50) * (d / 50) : 36 - 32 * (d - 50) / 40;
            return V(x, y, za + 10.72f * j);
        };
        for (int i = 0; i < 90; i++) {
            float x = westBank + i * 2;
            V a = atCable(x);
            tube(a, atCable(x + 2), .215f, highlight, 8, STEEL, false);
            if (i % 2 == 0) tube(a, {x, deck(x) + .42f, a.z}, .052f, iron, 5);
        }
    }
    gantry(-55, true);
    gantry(-105, true);
    gantry(-303, false);
    gantry(-360, false);
    // A single continuous river below the bridge.
    out = &water;
    face({-202, -2.65f, 0}, Z * 320, X * 90, color(0x317379), RIVER);
    out = &town;
    for (int j : {-1, 1}) {
        Frame barge(at({-200.f + j * 25, -2.66f, j > 0 ? 110.f : -47.f}) * ry(j * .34f));
        box(Y * .66f, {12, 2.6f, 41}, color(0x5d3538), STEEL);
        box(Y * 1.95f, {12.2f, .36f, 41.2f}, iron);
        for (int i = 0; i < 3; i++)
            for (int k = -1; k <= 1; k++) {
                V col = color((i + k) % 2 ? 0x286577 : 0xb24828);
                box({k * 3.7f, 3.69f, i * 9.f - 14}, {3.47f, 3.08f, 8.83f}, col, STEEL);
            }
        box({0, 4, 15}, {10, 4, 6}, milk);
        box({0, 5.4f, 15}, {10.28f, 1.01f, 6.3f}, iron, GLASS);
        box({0, 6.32f, 15}, {11, .37f, 7}, steel);
        tube({0, 6, 15}, {0, 10, 15}, .091f, iron);
    }
}
