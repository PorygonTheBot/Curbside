#include "game/records.h"

#include <memory>

#include "world/terrain.h"

void Rotation::begin(int dir, float seconds) {
    direction = dir;
    duration = seconds;
    from = amount;
    elapsed = 0;
}

int Rotation::advance(float dt) {
    if (!direction) return 0;
    elapsed += dt;
    float t = limit(elapsed / duration);
    amount = from + TAU * direction * mix(t, smooth(t), .64f);
    if (t >= 1) {
        int finished = direction;
        direction = 0;
        return finished;
    }
    return 0;
}

void Tape::begin(float time) {
    if (recording) return;
    recording = true;
    current.assign(lead.begin(), lead.end());
    startTime = time;
}

void Tape::sample(const Pose& p) {
    lead.push_back(p);
    if (lead.size() > 85) lead.pop_front();
    if (recording) {
        current.push_back(p);
        if (current.size() > 2040) current.erase(current.begin(), current.begin() + 240);
    }
    if (tail > 0 && p.time > last.back().time) {
        last.push_back(p);
        tail -= step;
    }
}

void Tape::save(const Pose& p, string name, int pts) {
    if (!recording) return;
    recording = false;
    if (pts > 0 && current.size() > 4) {
        current.push_back(p);
        last.swap(current);
        title = name;
        award = pts;
        tail = .42f;
        outPoint = last.back().time;
        inPoint = startTime;
    }
    current.clear();
}

Pose Tape::get() const {
    if (last.empty()) return {};
    float index = limit(read / step, 0, float(last.size() - 1));
    size_t i = (size_t)index;
    float f = index - i;
    Pose a = last[i];
    const Pose& b = last[min(i + 1, last.size() - 1)];
    auto blendBones = [&](Skeleton& from, const Skeleton& to) {
        if (!from || !to) return;
        Bones frame;
        for (int j = 0; j < JOINTS; j++) frame[j] = mix((*from)[j], (*to)[j], f);
        from = std::make_shared<const Bones>(frame);
    };
    blendBones(a.skeleton, b.skeleton);
    if (a.loose && b.loose && a.loose->gear == b.loose->gear) {
        LoosePose gear = *a.loose;
        const Basis &u = gear.frame, &v = b.loose->frame;
        gear.frame = axes(mix(u.o, v.o, f), mix(u.y, v.y, f), mix(u.z, v.z, f));
        gear.wheel += angleDiff(b.loose->wheel, gear.wheel) * f;
        a.loose = std::make_shared<const LoosePose>(gear);
    }
    a.p = mix(a.p, b.p, f);
    a.time = mix(a.time, b.time, f);
    for (auto k : {&Pose::yaw, &Pose::pitch, &Pose::spin, &Pose::flip, &Pose::bar, &Pose::pedal, &Pose::lean,
                   &Pose::wheel, &Pose::steer})
        a.*k += angleDiff(b.*k, a.*k) * f;
    size_t sub = 0;
    for (auto& e : a.scene) {
        auto key = [](const Extra& x) { return std::pair<bool, int>{x.kind < 0, x.id}; };
        while (sub < b.scene.size() && key(b.scene[sub]) < key(e)) sub++;
        if (sub == b.scene.size()) break;
        auto& n = b.scene[sub];
        if (n.id == e.id && n.kind == e.kind) {
            blendBones(e.skeleton, n.skeleton);
            e.door = mix(e.door, n.door, f);
            e.run = mix(e.run, n.run, f);
            e.chassis.roll = mix(e.chassis.roll, n.chassis.roll, f);
            e.chassis.steer = mix(e.chassis.steer, n.chassis.steer, f);
            if (e.wrecked && n.wrecked) {
                LoosePose drop = *e.wrecked;
                const auto& u = e.wrecked->frame;
                const auto& v = n.wrecked->frame;
                drop.frame = axes(mix(u.o, v.o, f), mix(u.y, v.y, f), mix(u.z, v.z, f));
                drop.wheel += angleDiff(n.wrecked->wheel, drop.wheel) * f;
                drop.pedal += angleDiff(n.wrecked->pedal, drop.pedal) * f;
                e.wrecked = std::make_shared<const LoosePose>(drop);
            }
            e.p = mix(e.p, n.p, f);
            e.yaw += angleDiff(n.yaw, e.yaw) * f;
            e.wheel = mix(e.wheel, n.wheel, f);
            e.action = mix(e.action, n.action, f);
        }
    }
    a.tuck = mix(a.tuck, b.tuck, f);
    a.speed = mix(a.speed, b.speed, f);
    a.chassis.rise = mix(a.chassis.rise, b.chassis.rise, f);
    a.air = mix(a.air, b.air, f);
    return a;
}

string Line::name() const {
    string s;
    auto add = [&](string text) {
        if (!s.empty()) s += " + ";
        s += text;
    };
    if (spins || turns) add(fmt("%d", 360 * spins + 180 * turns));
    if (backs) add(backs == 1 ? "BACKFLIP" : fmt("%dX BACKFLIP", backs));
    if (fronts) add(fronts == 1 ? "FRONTFLIP" : fmt("%dX FRONTFLIP", fronts));
    if (bars) add(string(bars > 1 ? fmt("%dX ", bars) : "") + (skate ? "KICKFLIP" : "BARSPIN"));
    if (locks) add(fmt("GRIND %.1fM", distance));
    if (s.empty() && hops) add(skate ? "OLLIE" : "BUNNY HOP");
    return s;
}

int Line::value() const {
    int n = spins + fronts + backs + bars + locks;
    int base = turns * 165 + spins * 245 + spins * spins * 55 + fronts * 520 + backs * 480 + bars * 185 +
               locks * 145 + int(distance * 38);
    return base + max(0, n - 1) * 95 + (n == 0 && hops ? 55 : 0);
}

Circuit::Circuit(vector<V> corners) {
    int n = corners.size();
    for (int i = 0; i < n; i++) {
        V p = corners[i], a = corners[(i + n - 1) % n] - p, b = corners[(i + 1) % n] - p;
        float radius = min(6.5f, min(len(a), len(b)) * .498f);
        V from = p + unit(a) * radius, to = p + unit(b) * radius;
        for (int j = 0; j <= 9; j++) {
            float f = j / 9.f;
            path.push_back(mix(mix(from, p, f), mix(p, to, f), f));
        }
    }
    path.push_back(path.front());
    at.push_back(0);
    for (size_t i = 1; i < path.size(); i++) {
        length += len(path[i] - path[i - 1]);
        at.push_back(length);
    }
}

V Circuit::point(float distance) const {
    distance = fmodf(distance, length);
    if (distance < 0) distance += length;
    size_t i = std::upper_bound(at.begin(), at.end(), distance) - at.begin();
    i = min(path.size() - 1, max(size_t(1), i));
    return mix(path[i - 1], path[i], limit((distance - at[i - 1]) / max(.0001f, at[i] - at[i - 1])));
}

float Circuit::closest(V q) const {
    float best = 1e6f, s = 0;
    for (size_t i = 1; i < path.size(); i++) {
        V d = path[i] - path[i - 1];
        float f = limit(dot(q - path[i - 1], d) / max(.00001f, dot(d, d)));
        float r = len(q - mix(path[i - 1], path[i], f));
        if (r < best) {
            best = r;
            s = at[i - 1] + f * len(d);
        }
    }
    return s;
}

void Vehicle::place(const Circuit& lane) {
    p = lane.point(dist) + rig.laneOffset;
    p.y = floorLevel(p);
    yaw = heading(lane.point(dist + .94f) - lane.point(dist - .94f));
}
