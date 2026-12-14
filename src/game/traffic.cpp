#include "game/traffic.h"

#include <queue>

#include "world/layout.h"
#include "world/metro.h"
#include "world/terrain.h"

bool solidCar(V p, float yaw, const Chassis* shape) {
    V f = forward(yaw);
    float nose = 1.37f, tail = 1.37f;
    if (shape && shape->dent) {
        nose += limit(shape->deformation({2.25f, .6f, 0}).x * .73f, -.43f, 0);
        tail -= limit(shape->deformation({-2.25f, .6f, 0}).x * .73f, 0, .43f);
    }
    for (V point : {p, p + f * nose, p - f * tail})
        if (hardObstacle(point, 1.02f, 2.1f)) return true;
    return false;
}

Roads roads;

bool Roads::open(V p, float r) const {
    if (hardObstacle(p, r, 1.32f)) return false;
    for (auto& b : ramps)
        if (abs(dot(p - b.o, b.r)) < b.width * .5f + r && dot(p - b.o, b.f) > -r &&
            dot(p - b.o, b.f) < b.profile.back().x + r)
            return false;
    return true;
}

bool Roads::clear(V a, V b) const {
    V v = (b - a).flat();
    int count = 1 + int(len(v) / 1.32f);
    for (int i = 1; i < count; i++)
        if (!open(a + v * (float(i) / count), 1.34f)) return false;
    return true;
}

V Roads::direction(V from, V goal) {
    anchor = (midtown(from) || midtown(goal))
                 ? V(floorf(from.x / 3) * 3 - 312, 0, floorf(from.z / 3) * 3 - 225)
                 : V(westEnd, 0, -limitZ);
    visits = 0;
    ++searches;
    from = from.flat();
    goal = goal.flat();
    float distance = len(goal - from);
    if (distance > 108) goal = from + (goal - from) * (108 / distance);
    if (distance < 6 || clear(from, goal)) return goal;
    int start = cell(from), target = cell(goal), best = start;
    closed.assign(N, 0);
    parent.resize(N);
    costs.assign(N, 1e9f);
    using Entry = std::pair<float, int>;
    std::priority_queue<Entry> pending;
    costs[start] = 0;
    pending.push({0, start});
    float near = len(from - goal);
    while (!pending.empty() && visits < searchLimit) {
        int v = pending.top().second;
        pending.pop();
        if (closed[v] == 3) continue;
        closed[v] = 3;
        ++visits;
        float distance = len(position(v) - goal);
        if (distance < near) {
            near = distance;
            best = v;
        }
        if (v == target || distance < 3.5f) break;
        if (near < 7 && distance > 15) break;
        for (int d : {-W, W, -1, 1, -W - 1, -W + 1, W - 1, W + 1}) {
            int n = v + d;
            if (n < 0 || n >= N || abs(n % W - v % W) > 1) continue;
            if (!closed[n]) closed[n] = open(position(n), 2.18f) ? 1 : 2;
            if (closed[n] >= 2) continue;
            float s = costs[v] + (abs(d) == 1 || abs(d) == W ? 3.f : 4.243f);
            if (s >= costs[n]) continue;
            costs[n] = s;
            parent[n] = v;
            pending.push({-s - len(position(n) - goal), n});
        }
    }
    for (int i = best; i != start && i >= 0; i = parent[i]) {
        V a = position(i);
        if (len(a - from) < 18 && clear(from, a)) return a;
    }
    return goal;
}
