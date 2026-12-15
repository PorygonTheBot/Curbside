#include "world/subway.h"

#include "render/palette.h"
#include "render/text.h"

Mesh subwayMesh;
bool subwayMeshDirty = false;
V subwayFloor;
float subwayYaw = 0;
float subwayTrainOff = 0;

namespace {

// Tile the hall in long bands so it reads as a tiled station rather than a
// flat box. Every surface is LIT: underground lighting is baked into colour.
void slab(V center, V size, V color) {
    box(center, size, color, LIT);
}

void platform(V center, float yaw, const string& line) {
    Frame local(facing(center, forward(yaw)));
    V tile = color(0xd7d2c4), grime = color(0x9b9a92), green = color(0x1f5d4d);
    V cream = color(0xe8dfc9), steel = color(0x8f979c), warm = color(0xfff3c4);

    // Platform deck and track trench.
    slab({0, -.11f, -.2f}, {34, .22f, 7.2f}, cream);
    slab({0, -.13f, -4.9f}, {34, .12f, 2.9f}, color(0x3b3f45));
    for (int i = 0; i < 34; i++) {
        float x = -16.5f + i;
        slab({x, -.06f, -3.42f}, {.92f, .12f, .34f}, i % 2 ? color(0xc9c1ad) : color(0xd8d0ba));
    }
    slab({0, -.16f, -3.28f}, {34, .12f, .2f}, color(0xf0c23a));  // safety line

    // Track rails and sleepers.
    for (int k = 0; k < 2; k++) {
        float z = k ? -5.55f : -4.25f;
        slab({0, -.02f, z}, {34, .07f, .09f}, steel);
    }
    for (int i = 0; i < 17; i++) slab({-16.f + i * 2.f, -.12f, -4.9f}, {.42f, .1f, 1.5f}, color(0x4b4238));

    // Walls: glazed tile below, painted band above.
    for (int side : {-1, 1}) {
        float z = side > 0 ? 3.6f : -6.35f;
        slab({0, 2.35f, z}, {34, 4.7f, .18f}, side > 0 ? tile : color(0xb9b4a6));
        for (int i = 0; i < 34; i++) {
            V c = (i / 2) % 2 ? color(0x2b6f62) : color(0xe3ded0);
            slab({-16.5f + i, 1.25f, z - side * .1f}, {.94f, 2.2f, .04f}, c);
            slab({-16.5f + i, .12f, z - side * .1f}, {.94f, .22f, .04f}, color(0x1d2a2f));
        }
        slab({0, 4.35f, z}, {34, .34f, .3f}, green);
    }
    // End walls.
    for (int side : {-1, 1}) {
        float x = side * 17.f;
        slab({x, 2.3f, -1.3f}, {.2f, 4.6f, 10.f}, color(0xb0aa9c));
        slab({x - side * .1f, 1.1f, -1.3f}, {.04f, 2.2f, 9.8f}, green);
    }

    // Ceiling with a run of strip lights.
    slab({0, 4.55f, -1.3f}, {34, .2f, 10.2f}, color(0x6b665f));
    for (int i = 0; i < 11; i++) {
        float x = -15.f + i * 3.f;
        slab({x, 4.4f, -1.3f}, {1.6f, .08f, .5f}, warm);
        slab({x, 4.38f, -1.3f}, {1.9f, .05f, .72f}, color(0xfff9e0));
    }

    // Pillars down the platform edge.
    for (int i = 0; i < 7; i++) {
        float x = -15.f + i * 5.f;
        slab({x, 2.2f, 1.9f}, {.62f, 4.4f, .62f}, color(0x2f6f60));
        slab({x, 4.38f, 1.9f}, {.8f, .12f, .8f}, color(0x1d4a40));
        for (int k = 0; k < 3; k++) slab({x, .55f + k * 1.45f, 1.9f}, {.66f, .06f, .66f}, color(0xd9d2bf));
    }

    // Benches and bins along the near wall.
    for (int i = 0; i < 3; i++) {
        float x = -6.f + i * 5.f;
        slab({x, .45f, 2.85f}, {2.4f, .1f, .62f}, color(0x8a5a34));
        slab({x, .25f, 2.88f}, {2.2f, .3f, .5f}, steel);
        for (int s : {-1, 1}) slab({x + s * 1.1f, .3f, 2.85f}, {.08f, .6f, .55f}, steel);
        slab({x, 1.35f, 3.12f}, {2.4f, 1.5f, .12f}, color(0x275a4e));
    }
    for (float x : {10.5f, -10.5f}) slab({x, .55f, 3.05f}, {.5f, 1.1f, .5f}, color(0x3b4a44));

    // Turnstiles near the stair end.
    for (int i = 0; i < 3; i++) {
        float z = .2f + i * 1.1f;
        slab({12.f, .55f, z}, {.16f, 1.1f, .16f}, steel);
        slab({12.f, .82f, z}, {.7f, .06f, .18f}, steel);
        slab({12.f, 1.02f, z}, {.12f, .3f, .12f}, color(0x2b6f62));
    }

    // Stairs up to the entrance at the +X end.
    for (int i = 0; i < 15; i++) {
        float x = 13.2f + i * .32f, y = .11f + i * .4f;
        slab({x, y, 2.2f}, {.34f, .4f, 2.2f}, i % 2 ? color(0xd0c8b3) : color(0xc2baa6));
    }
    slab({18.2f, 3.3f, 2.2f}, {1.6f, 6.6f, 2.6f}, color(0xb0aa9c));  // stairwell shell
    for (int s : {-1, 1})
        slab({16.2f, 2.1f, 2.2f + s * 1.28f}, {6.4f, 4.2f, .16f}, color(0x9e988a));

    // Signs and advertising.
    label(line, {0, 3.2f, 3.44f}, 7.2f, 1.1f, white, LIT, heavy);
    label("DOWNTOWN   /   LOCAL", {0, 2.55f, 3.44f}, 5.4f, .5f, color(0xcfe8df), LIT, signage);
    label("14 ST   STATION", {-8.f, 3.25f, 3.44f}, 5.6f, .78f, cream, LIT, heavy);
    for (int i = 0; i < 4; i++) {
        V ad = i % 2 ? color(0xe0b23a) : color(0x3b6fb0);
        slab({-12.f + i * 7.4f, 2.55f, -6.2f}, {2.6f, 1.7f, .1f}, ad);
        slab({-12.f + i * 7.4f, 2.55f, -6.15f}, {2.3f, 1.4f, .04f}, color(0xf3efe2));
    }
    label("SERVICE   CHANGES", {12.4f, 3.5f, -6.12f}, 3.4f, .42f, color(0x24302f), LIT, signage);
}

// A lit train rides the visible track on a short cycle (issue #29): it
// eases in, dwells at the platform with doors lit, then departs. The whole
// consist slides along the local X axis; the offset comes from
// subwayTrainOffset() so this builder stays a pure function of time.
void train(float off) {
    for (int car = 0; car < 3; car++) {
        float x = off - 9.f + car * 8.4f;
        V body = car == 1 ? color(0xc9c3b2) : color(0xd5cfbd);
        slab({x, 1.55f, -4.85f}, {8.f, 3.1f, 2.4f}, body);
        slab({x, 3.15f, -4.85f}, {8.05f, .16f, 2.45f}, color(0x8f968f));
        slab({x, .12f, -4.85f}, {8.f, .2f, 2.44f}, color(0x2c3034));
        for (int w = -2; w <= 2; w++)
            slab({x + w * 1.42f, 2.25f, -3.63f}, {1.06f, .78f, .06f}, color(0x2c4a57));
        // Doors: lit warm while the train dwells at the platform.
        for (int d : {-1, 1}) slab({x + d * 2.4f, 1.6f, -3.62f}, {1.f, 2.4f, .06f}, color(0xffdf9e));
        slab({x + 3.6f, .62f, -3.66f}, {.5f, .28f, .05f}, color(0xfff1c0));
        slab({x - 3.6f, .62f, -3.66f}, {.5f, .28f, .05f}, color(0xfff1c0));
        for (int s : {-1, 1}) slab({x + s * 3.4f, 1.85f, -4.85f}, {.24f, 1.2f, 2.4f}, color(0xb5ae9c));
        // Wheels on the rails.
        for (int s : {-1, 1}) for (float u : {-2.6f, 2.6f}) slab({x + u, .18f, -4.85f + s * .62f}, {.7f, .36f, .18f}, color(0x22262b));
    }
}

}  // namespace

void buildSubwayStation(V entrance, float yaw, const string& line) {
    subwayFloor = {entrance.x, -6.15f, entrance.z};
    subwayYaw = yaw;
    subwayMesh.v.clear();
    Mesh* previous = out;
    Basis saved = base;
    out = &subwayMesh;
    base = {};
    platform(subwayFloor, yaw, line);
    train(subwayTrainOff);
    base = saved;
    out = previous;
    subwayMeshDirty = true;  // uploaded on the next drawn frame (needs GL)
}

V subwayEye() {
    return subwayFloor + forward(subwayYaw) * 10.4f + rightOf(forward(subwayYaw)) * 2.1f + Y * 3.1f;
}

V subwayAim() {
    return subwayFloor + forward(subwayYaw) * -1.5f - rightOf(forward(subwayYaw)) * 2.2f + Y * 1.1f;
}

V subwayStand(float& yaw) {
    yaw = subwayYaw;
    return subwayFloor + forward(subwayYaw) * 9.2f + rightOf(forward(subwayYaw)) * 1.35f;
}

V subwayBoard(float& yaw) {
    // Stand by the yellow line facing the train (toward -rightOf(f)).
    yaw = subwayYaw - PI * .5f;
    return subwayFloor + forward(subwayYaw) * 2.2f + rightOf(forward(subwayYaw)) * -1.1f;
}

float subwayTrainOffset(float time) {
    // 3.2 s cycle: arrive 2.2 s, dwell 0.7 s, depart 0.3 s (hidden beyond).
    float c = fmodf(time, 3.2f);
    if (c < 2.2f) {
        float t = smooth(c / 2.2f);
        return mix(-26.f, 0.f, t);
    }
    if (c < 2.9f) return 0.f;
    float t = smooth((c - 2.9f) / .3f);
    return mix(0.f, 26.f, t);
}
