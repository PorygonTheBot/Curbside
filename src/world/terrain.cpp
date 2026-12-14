#include "world/terrain.h"

#include "render/mesh.h"
#include "render/palette.h"
#include "render/text.h"

vector<Block> pavement;

void solid(V p, float w, float d, float h) {
    if (midtown(p)) {
        ny.solidAt(p, w, d, h);
        return;
    }
    blocks.push_back({p.flat(), w * .5f, d * .5f, h});
}

bool sidewalk(V p) {
    if (midtown(p)) return ny.pavement(p);
    if (overWater(p)) return abs(p.z - crossing) > 7.55f;
    for (auto& b : pavement)
        if (abs(p.x - b.p.x) < b.w && abs(p.z - b.p.z) < b.d) return true;
    return false;
}

float ground(V p) {
    float h = floorLevel(p);
    if (overWater(p)) return h;
    if (!midtown(p))
        for (auto& b : blocks)
            if (b.top < 4 && abs(p.x - b.p.x) <= b.w && abs(p.z - b.p.z) <= b.d) h = max(h, b.top);
    for (auto& r : ramps) {
        V q = p - r.o;
        if (abs(dot(q, r.r)) <= r.width * .5f) h = max(h, r.height(dot(q, r.f)));
    }
    return h;
}

bool hardObstacle(V p, float radius, float minHeight) {
    if (midtown(p)) return !ny.edge(p, radius) || ny.obstacle(p, radius, minHeight);
    if (!withinWorld(p, radius)) return true;
    for (auto& b : blocks) {
        if (b.top > minHeight && abs(p.x - b.p.x) < b.w + radius && abs(p.z - b.p.z) < b.d + radius) return true;
    }
    return false;
}

bool wet(V p) {
    for (auto& w : puddles) {
        V v = p - w.p;
        if (v.x * v.x / (w.w * w.w) + v.z * v.z / (w.d * w.d) < .93f) return true;
    }
    return false;
}

void addRail(V a, V b, bool chunky) {
    V f = unit((b - a).flat());
    float l = len((b - a).flat());
    rails.push_back({a, b, f, l});
    V paint = chunky ? color(0x29bcbb) : color(0xffa51c);
    Frame local(facing(a, f));
    V e(l, b.y - a.y, 0);
    int poles = max(2, int(l / 2.5f) + 1);
    for (int i = 0; i < poles; i++) {
        V top = e * (mix(.16f / l, 1 - .16f / l, i / (poles - 1.f)));
        float foot = ground(base.pos(top)) - a.y;
        V bottom(top.x, min(top.y - .08f, foot), 0);
        box(bottom + Y * .02f, {.23f, .07f, .22f}, iron, STEEL);
        tube(bottom, top, .047f, paint, 8);
        tube(bottom, bottom + Y * .14f, .056f, black, 8);
    }
    if (chunky) {
        strip(-Y * .04f, e - Y * .04f, Z * .089f, steel, STEEL);
        tube({0, -.094f}, e - Y * .094f, .075f, paint, 8);
    }
    tube({}, e, .061f, paint, 12);
    tube(Y * .033f, e + Y * .033f, .039f, steel, 10, STEEL);
    for (int i : {0, 1, 2, 3})
        for (int j : {-1, 1}) {
            V u = e * (j > 0 ? 1 : 0), k = unit(e) * (.09f * j);
            tube(u - k * i, u - k * (i + .52f), .065f, black, 10);
        }
}

void ramp(V o, V f, float w, vector<V> profile, int style) {
    V side = rightOf(f);
    ramps.push_back({o, f, side, w, profile});
    Frame local(facing(o, f));
    V half = Z * (w * .5f), edge = Z * (w * .5f + .012f);
    V top = style == 1 ? color(0xbb8157) : style == 2 ? color(0xb2a197) : color(0x969295);
    V paint = style == 1 ? color(0x314257) : style == 2 ? color(0x276e77) : color(0xb64231);
    V accent = style == 2 ? mint : lemon;
    if (profile.front().y > .12f)
        quad(-half, half, half + profile.front(), profile.front() - half, paint, STONE, -X);
    for (size_t i = 1; i < profile.size(); i++) {
        V a = profile[i - 1], b = profile[i], n = unit(cross(Z, b - a));
        bool riser = b.x - a.x < .09f;
        quad(a + half, b + half, b - half, a - half, riser ? iron : top, style == 1 ? PLANK : STONE, n);
        for (int j : {-1, 1}) {
            V z = half * j;
            quad(a.flat() + z, b.flat() + z, b + z, a + z, paint, STONE, Z * j);
            if (!riser) {
                strip(a + z * .95f + n * .005f, b + z * .95f + n * .005f, Z * .037f, accent, DECAL);
                tube(a + z, b + z, .027f, steel, 6, STEEL, false);
                strip(a + edge * j - Y * .16f, b + edge * j - Y * .16f, Y * .03f, accent, DECAL);
            }
        }
        if (b.x - a.x > .6f && b.y > a.y + .2f && style != 2) {
            for (float t : {.48f, .64f})
                for (int j : {-1, 1}) {
                    V p = mix(a, b, t) + n * .009f;
                    strip(p, p - unit(b - a) * .25f + Z * j * min(.63f, w * .24f), unit(b - a) * .064f, milk,
                          DECAL);
                }
        }
        if (riser || i + 1 == profile.size() || profile[i + 1].y <= b.y) {
            tube(b - half, b + half, .035f, steel, 7, STEEL);
            if (b.y > .2f && !riser) {
                V dir = unit(a - b);
                strip(b + n * .005f + dir * .1f - half, b + n * .005f + dir * .1f + half, dir * .068f, accent,
                      DECAL);
            }
        }
    }
    V end = profile.back();
    if (end.y > .12f) {
        quad(end - half, end.flat() - half, end.flat() + half, end + half, paint, STONE, X);
        Frame stamp(at(end + X * .012f - Y * (end.y * .47f)) * ry(PI / 2));
        label("CURBSIDE", {}, w * .78f, min(.48f, end.y * .36f), milk, DECAL, heavy);
    }
}

namespace {

void quarter(V o, V f, float w, float h) {
    vector<V> p;
    for (int i = 0; i <= 12; i++) {
        float t = i / 12.f;
        p.emplace_back(4.3f * t, .1f + h * (.16f * t + .84f * t * t * t));
    }
    p.emplace_back(5.7f, h + .1f);
    ramp(o, f, w, p, 1);
    ramps.back().curved = true;
    V a = o + f * 4.33f + Y * (h + .12f);
    tube(a - rightOf(f) * (w * .5f), a + rightOf(f) * (w * .5f), .058f, steel, 10, STEEL);
}

}  // namespace

void lines() {
    // The original first line stays in the square. Through streets are clear.
    ramp({0, 0, 18}, -Z, 3.65f, {{0, 0}, {2, .31f}, {3.9f, 1.06f}}, 1);
    addRail({0, .71f, 5.8f}, {0, .71f, -10.9f});
    ramp({0, 0, -16}, -Z, 6.4f, {{0, 0}, {3.8f, 1.12f}, {6.8f, 1.12f}, {10.8f, 0}}, 2);
    quarter({0, 0, -38.4f}, -Z, 11, 2.75f);
    addRail({-9, .74f, 21}, {-9, .74f, 7});
    ramp({-10, 0, -33}, Z, 3, {{0, 0}, {3.3f, .87f}, {7, .87f}, {10, 0}}, 2);
    // Chelsea terraces west of the square.
    vector<V> stairs = {{0, .105f}, {3.4f, 1.33f}, {6.5f, 1.33f}};
    for (int i = 0; i < 7; i++) {
        stairs.emplace_back(6.52f + i * .48f, 1.33f - (i + 1) * .175f);
        stairs.emplace_back(6.98f + i * .48f, 1.33f - (i + 1) * .175f);
    }
    ramp({-54, 0, 16}, -Z, 12, stairs, 2);
    addRail({-54, 2.02f, 12.45f}, {-54, 2.02f, 9.63f});
    addRail({-54, 2.02f, 9.6f}, {-54, .72f, 5.85f});
    for (int j : {-1, 1})
        ramp({-54 + 5.63f * j, 0, 16}, -Z, .73f, {{0, .2f}, {3.4f, 1.59f}, {6.5f, 1.59f}, {10, .33f}});
    quarter({-55, 0, -29}, -Z, 12, 2.6f);
    ramp({-43, 0, -22}, Z, 4.3f, {{0, .105f}, {3, 1.2f}}, 1);
    addRail({-43, .82f, -11}, {-43, .82f, 9});
    addRail({-103, .73f, 13}, {-103, .73f, -17}, true);
    ramp({-103, 0, 25}, -Z, 3.6f, {{0, 0}, {3.4f, 1.1f}}, 1);
    // Jersey dock park. Two long, uninterrupted approaches.
    quarter({-342, 0, -35}, -Z, 12, 2.25f);
    quarter({-342, 0, 15}, Z, 12, 2.5f);
    ramp({-342, 0, 1}, -Z, 6, {{0, .105f}, {4, 1.48f}, {11, 1.48f}, {15, .105f}}, 1);
    addRail({-355, .84f, 17}, {-355, .84f, -22});
    ramp({-367, 0, 8}, -Z, 5.8f, {{0, .105f}, {3.6f, 1.65f}}, 1);
    ramp({-367, 0, -25}, Z, 5.8f, {{0, .105f}, {3.6f, 1.65f}}, 1);
    addRail({-304, .69f, -28}, {-304, .69f, 9});
    ramp({-379, 0, 72}, X, 6, {{0, .105f}, {5, 1.9f}, {12, 1.9f}, {17, .105f}}, 2);
}
