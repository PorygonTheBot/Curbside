#include "vehicles/softbody.h"

#include <memory>

#include "world/metro.h"
#include "world/terrain.h"

namespace {

int nodeIndex(int i, int j, int k) {
    return i + 9 * (j + 3 * k);
}

V restNode(int n) {
    return {(n % 9 - 4) * .5625f, .22f + (n / 9 % 3) * .645f, (n / 27 - 2) * .47f};
}

}  // namespace

const vector<Beam>& lattice() {
    static const auto edges = [] {
        vector<Beam> list;
        for (int a = 0; a < nodeCount; ++a)
            for (int b = a + 1; b < nodeCount; ++b) {
                int x = abs(a % 9 - b % 9), y = abs(a / 9 % 3 - b / 9 % 3), z = abs(a / 27 - b / 27);
                if (max(max(x, y), z) > 1 || x + y + z > 2) continue;
                list.push_back({a, b, len(restNode(b) - restNode(a))});
            }
        return list;
    }();
    return edges;
}

V warp(const Offsets& delta, V point) {
    V t = {limit(point.x / .5625f + 4, 0, 8), limit((point.y - .22f) / .645f, 0, 2),
           limit(point.z / .47f + 2, 0, 4)};
    int i = min(7, int(t.x)), j = min(1, int(t.y)), k = min(3, int(t.z));
    int n = nodeIndex(i, j, k);
    auto level = [&](int b) {
        V a = mix(delta[b], delta[b + 1], t.x - i), c = mix(delta[b + 9], delta[b + 10], t.x - i);
        return mix(a, c, t.y - j);
    };
    return mix(level(n), level(n + 27), t.z - k);
}

void SoftBody::impulse(V point, V inward, float closing) {
    float push = limit((closing - 2.2f) * 1.27f, 0, 35.f);
    if (push <= 0) return;
    awake = 1.32f;
    for (int n = 0; n < nodeCount; n++) {
        V a = restNode(n), d = a - point;
        float spread = 1.34f * d.x * d.x + 1.22f * d.y * d.y + (.68f + .57f * abs(inward.z)) * d.z * d.z;
        float w = expf(-spread) * push;
        if (w < .006f) continue;
        float buckle = (abs(a.x) > 1.3f && abs(a.x) < 2.1f) ? .86f : -.16f;
        float lift = abs(inward.x) * buckle * limit((a.y - .03f) * 1.44f) + .13f * sinf(13.f * a.x + 4 * a.z);
        velocity[n] += (inward + Y * lift + Z * (.079f * sinf(n * 4.37f))) * w;
    }
}

void SoftBody::integrate() {
    // Anchors model the stiffer inner frame. Beyond the yield threshold
    // both the spring lengths and local anchors acquire a permanent set.
    Offsets force;
    for (int n = 0; n < nodeCount; n++) {
        V a = restNode(n), elastic = offset[n] - plastic[n];
        bool cabin = abs(a.x) < 1.18f && abs(a.z) < .68f;
        float strain = len(elastic), yield = cabin ? .145f : .062f;
        if (strain > yield) plastic[n] += elastic * ((1 - yield / strain) * step * 31.f);
        force[n] = elastic * (cabin ? -835.f : -331.f) - velocity[n] * 10.4f;
    }
    int e = 0;
    for (auto& link : lattice()) {
        int a = link.a, b = link.b;
        V arm = restNode(b) - restNode(a) + offset[b] - offset[a];
        float length = max(.001f, len(arm));
        V dir = arm / length;
        float& natural = rest[e++];
        float stretch = length - natural;
        float yield = link.length * .106f;
        natural += step * 27 * (stretch - limit(stretch, -yield, yield));
        natural = limit(natural, .31f * link.length, 1.5f * link.length);
        V tension = dir * (stretch * 153 + dot(velocity[b] - velocity[a], dir) * 2.74f);
        force[a] += tension;
        force[b] -= tension;
    }
    for (int n = 0; n < nodeCount; n++) {
        velocity[n] += force[n] * step;
        offset[n] += velocity[n] * step;
        V& p = offset[n];
        V a = restNode(n);
        float crumple = .25f + .57f * smooth((abs(a.x) - .98f) / 1.19f);
        p.x = limit(p.x, -crumple, crumple);
        p.y = limit(p.y, -min(.36f, a.y - .096f), .397f);
        p.z = limit(p.z, -.51f, .51f);
    }
    awake = max(0.f, awake - step);
}

float Chassis::wheelAngle(int corner) const {
    if (corner < 2) return 0;
    float s = corner % 2 ? 1.f : -1.f, t = tanf(steer);
    return atanf(t / (1 - s * t * trackHalf / (2 * axle)));
}

void Rig::hit(V local, V inward, float closing) {
    if (closing < 2.65f) return;
    if (!soft) soft = std::make_shared<SoftBody>();
    soft->impulse(local, inward, closing);
    state.hit = local;
    state.flash = .47f;
    state.energy = limit(closing / 25);
    for (int j = 0; j < 4; j++) {
        float w = dot(V(j < 2 ? -axle : axle, 0, j % 2 ? trackHalf : -trackHalf), local.flat());
        sprung[j].v -= limit(.56f + w * .31f) * state.energy * 2.75f;
    }
}

void Rig::tick(V p, float yaw, float speed, int model, float rack, bool player, bool handbrake, float wheelspin) {
    V f = forward(yaw), r = rightOf(f);
    if (soft && soft->awake > 0) {
        soft->integrate();
        state.dent = std::make_shared<const Offsets>(soft->offset);
    }
    state.flash = max(0.f, state.flash - step);
    float turn = fresh ? 0 : limit(angleDiff(yaw, lastYaw) / step, -3.4f, 3.4f);
    float accel = fresh ? 0 : limit((speed - lastSpeed) / step, -25, 17);
    lastYaw = yaw;
    lastSpeed = speed;
    float target = atanf(2 * axle * turn / max(2.5f, abs(speed)));
    state.steer = player ? rack : mix(state.steer, limit(target, -.61f, .61f), follow(14, step));
    bool truck = model == VAN;
    float k = truck ? 113 : model == COUPE ? 213 : 161;
    float lateral = limit(turn * speed, -24, 24);
    for (int i = 0; i < 4; i++) {
        int end = i < 2 ? -1 : 1, side = i % 2 ? 1 : -1;
        V q = p + f * (axle * end) + r * (trackHalf * side);
        float surface = floorLevel(q);
        if (player) {
            float road = ground(q);
            if (road - surface < .39f) surface = road;
        }
        // Small expansion joints, curbs and the four independent contact
        // patches excite heave, pitch and roll. Load transfer changes preload.
        if (overWater(q)) surface += .015f * powf(abs(cosf(q.x * PI / 9)), 16.f);
        state.travel[i] = surface - p.y;
        float preload = (end * accel * .0034f + side * lateral * .00236f) * (truck ? 1.39f : 1.f);
        if (fresh) sprung[i].z = surface;
        sprung[i].advance(surface + preload, k, sqrtf(k) * 1.29f);
        sprung[i].z = limit(sprung[i].z, surface - .159f, surface + .177f);
        float run = (speed - turn * side * trackHalf) / max(.72f, cosf(state.wheelAngle(i)));
        if (i < 2 && wheelspin > 0)
            state.spin[i] = remainderf(state.spin[i] + wheelspin * step, TAU);
        else if (!(i < 2 && handbrake))
            state.spin[i] = remainderf(state.spin[i] + run * step / tire, TAU);
    }
    float a = sprung[0].z, b = sprung[1].z, c = sprung[2].z, d = sprung[3].z;
    state.rise = (a + b + c + d) * .25f - p.y;
    state.pitch = atanf((c + d - a - b) / (4 * axle));
    state.roll = atanf((a + c - b - d) / (4 * trackHalf));
    fresh = false;
}
