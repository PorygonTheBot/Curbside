#include "physics/ragdoll.h"

#include "art/bicycle.h"
#include "art/characters.h"
#include "vehicles/car_model.h"
#include "vehicles/softbody.h"
#include "world/metro.h"
#include "world/terrain.h"

FallWorld::FallWorld(V p, const vector<Vehicle>& cars, const Vehicle* skip) {
    if (midtown(p)) {
        auto& cell = ny.cell(p);
        for (int id : cell.props) {
            auto& b = ny.solids[id];
            boxes.push_back({b.p + Y * b.top * .5f, X, {b.w, b.top * .5f, b.d}});
        }
        for (int id : cell.buildings) {
            auto& b = ny.shapes[id];
            if (b.inside(p, 3.1f))
                b.edges([&](V a, V end) {
                    V f = unit(end - a);
                    if (len(f) > .1f)
                        boxes.push_back({(a + end) * .5f - rightOf(f) * .46f + Y * b.h * .5f,
                                         f,
                                         {len(end - a) * .5f, b.h * .5f, .461f}});
                });
        }
    }
    for (auto& b : blocks)
        if (abs(b.p.x - p.x) < b.w + 3.1f && abs(b.p.z - p.z) < b.d + 3.1f)
            boxes.push_back({b.p + Y * b.top * .5f, X, {b.w, b.top * .5f, b.d}});
    for (auto& car : cars)
        if (&car != skip && len(car.p - p) < 6.7f) {
            V f = car.facingDir();
            if (motorbike(car.kind)) {
                if (!car.spill) boxes.push_back({car.p + Y * .489f, f, {.964f, .489f, .246f}});
                continue;
            }
            const auto& h = silhouetteOf(car.kind);
            float deck = min(.965f, h.belt - .017f);
            boxes.push_back({car.p + Y * (deck * .5f), f, {2.24f, deck * .5f, .935f}});
            // A second step supports the body where a sloping windshield
            // and rear glass meet the hood and trunk.
            float shoulder = (h.roof + h.belt) * .25f;
            boxes.push_back({car.p + f * ((h.frontPost + h.rearPost) * .5f) + Y * shoulder,
                             f,
                             {(h.frontPost - h.rearPost) * .5f - .076f, shoulder, .81f}});
            boxes.push_back({car.p + f * ((h.frontGlass + h.rearGlass) * .5f) + Y * h.roof * .5f,
                             f,
                             {(h.frontGlass - h.rearGlass) * .5f + .18f, h.roof * .5f, h.crown}});
        }
    for (auto& r : rails) {
        V pt = r.a + r.f * limit(dot(r.f, p - r.a), 0, r.length);
        if (len((pt - p).flat()) < 3.3f) bars.push_back(&r);
    }
    for (auto& r : ramps)
        if (abs(dot(r.r, p - r.o)) < r.width * .5f + 3.1f) banks.push_back(&r);
}

V FallWorld::project(V& p, float radius) const {
    V old = p;
    if (midtown(p)) {
        if (!ny.edge(p, radius)) {
            for (int i = 0; i < 12; i++) {
                V a = p + forward(i * TAU / 12) * (.37f + radius);
                if (ny.edge(a, radius)) {
                    p = a;
                    break;
                }
            }
        }
    } else {
        p.x = limit(p.x, westEnd + radius, eastEnd - radius);
        p.z = limit(p.z, -limitZ + radius, limitZ - radius);
        if (abs(p.z - crossing) > 10.38f - radius && p.x > westBank - radius && p.x < eastBank + radius) {
            float bank = p.x < (eastBank + westBank) * .5f ? westBank - radius : eastBank + radius;
            float edge = crossing + sign(p.z - crossing) * (10.38f - radius);
            if (abs(bank - p.x) < abs(edge - p.z))
                p.x = bank;
            else
                p.z = edge;
        }
    }
    float floor = floorLevel(p);
    for (auto r : banks) {
        float side = dot(p - r->o, r->r), along = dot(p - r->o, r->f);
        if (abs(side) > r->width * .5f || along < 0 || along > r->profile.back().x) continue;
        float h = r->height(along);
        if (p.y < h - .21f) {
            float edge = r->width * .5f - abs(side), end = r->profile.back().x - along;
            if (edge < end && edge < along)
                p += r->r * (sign(side) * (edge + radius));
            else
                p += r->f * (along < end ? -along - radius : end + radius);
        } else
            floor = max(floor, h);
    }
    p.y = max(p.y, floor + radius);
    for (auto& b : boxes) {
        V d = p - b.center, r = rightOf(b.front);
        float x = dot(d, b.front), z = dot(d, r);
        float ex = b.extent.x + radius - abs(x), ey = b.extent.y + radius - abs(d.y),
              ez = b.extent.z + radius - abs(z);
        if (min(ex, min(ey, ez)) <= 0) continue;
        if (ey < min(ex, ez) && d.y > 0)
            p.y += ey;
        else
            p += ex < ez ? b.front * (ex * sign(x)) : r * (ez * sign(z));
    }
    for (auto r : bars) {
        V d = r->b - r->a;
        V gap = p - (r->a + d * limit(dot(d, p - r->a) / max(.001f, dot(d, d))));
        if (len(gap) < radius + .047f) p += unit(gap) * (radius + .047f - len(gap));
    }
    return p - old;
}

void Ragdoll::launch(const Bones& initial, V momentum, V angular) {
    age = 0;
    landed = false;
    points = initial;
    V center = points[BELLY];
    for (int i = 0; i < JOINTS; i++) {
        V q = points[i] - center;
        speed[i] = momentum + cross(angular, q);
        if (i >= ELBOW && i <= HAND + 1) speed[i] += unit(q) * 1.77f + Y * (i % 2 ? .72f : 1.4f);
        if (i >= KNEE && i <= FOOT + 1) speed[i] += unit(q) * .86f;
    }
}

void Ragdoll::link(int i, int j, float low, float high, float stiffness) {
    V d = points[j] - points[i];
    float length = len(d);
    if (length < .000001f) return;
    float a = inverseMass[i], b = inverseMass[j];
    V delta = d * ((length - limit(length, low, high)) * stiffness / (length * (a + b)));
    points[i] += delta * a;
    points[j] -= delta * b;
}

void Ragdoll::solve() {
    bone(HIP, HIP + 1, .209f);
    bone(SHOULDER, SHOULDER + 1, .409f);
    Basis chest = torso(points);
    for (int i : {0, 1}) {
        int h = HIP + i, s = SHOULDER + i, k = KNEE + i, a = FOOT + i, e = ELBOW + i, w = HAND + i;
        bone(h, s, .477f);
        bone(h, SHOULDER + 1 - i, .558f);
        bone(BELLY, h, .254f);
        bone(BELLY, s, .338f);
        link(s, HEAD, .287f, .325f);
        link(h, HEAD, .638f, .724f);
        // The range of the third side of each triangle sets the bending limits.
        bone(h, k, .434f);
        bone(k, a, .426f);
        link(h, a, .332f, .859f);
        bone(a, TOE + i, .146f);
        link(k, TOE + i, .408f, .531f);
        bone(s, e, .315f);
        bone(e, w, .302f);
        link(s, w, .148f, .615f);
        link(BELLY, e, .245f, 1.1f);
        link(BELLY, w, .241f, 1.18f);
        link(h, w, .194f, 1.28f);
        link(HEAD, w, .225f, 1.05f);
        link(s, k, .358f, 1.01f);
        link(BELLY, k, .294f, .855f);
        V axis = unit(points[a] - points[h]);
        V bend = unit(chest.x - axis * dot(axis, chest.x));
        float direction = dot(points[k] - (points[a] + points[h]) * .5f, bend);
        if (direction < -.024f) {
            // Couple the bend correction to both ends. A one-sided push
            // on a trapped knee can otherwise accelerate the whole body.
            V adjust = bend * (-direction * .107f);
            points[k] += adjust;
            points[h] -= adjust * (.5f * inverseMass[h] / inverseMass[k]);
            points[a] -= adjust * (.5f * inverseMass[a] / inverseMass[k]);
        }
        link(k, HIP + 1 - i, .471f, .73f);
    }
    link(KNEE, KNEE + 1, .18f, .873f);
    link(FOOT, FOOT + 1, .164f, 1.32f);
    link(HAND, HAND + 1, .122f, 1.65f);
    link(BELLY, HEAD, .425f, .524f);
}

bool Ragdoll::tick(const FallWorld& scene) {
    bool wasDown = landed;
    age += step;
    Bones old = points, normal{};
    float before = 0, after = 0;
    for (int i = 0; i < JOINTS; i++) {
        speed[i].y -= gravity * step;
        before += dot(speed[i], speed[i]) / inverseMass[i];
        points[i] += speed[i] * step;
    }
    for (int pass = 0; pass < 10; pass++) {
        solve();
        if (pass % 3 == 0)
            for (int i = 0; i < JOINTS; i++) normal[i] += scene.project(points[i], radius[i]);
    }
    for (int i = 0; i < JOINTS; i++) {
        V v = (points[i] - old[i]) / step;
        if (len(normal[i]) > .000001f) {
            V n = unit(normal[i]);
            float closing = max(0.f, -dot(n, speed[i]));
            V tangent = v - n * dot(v, n);
            float friction = min(len(tangent), .47f * closing + .05f);
            v = tangent - unit(tangent) * friction +
                n * max(closing > .97f ? .165f * closing : 0.f, min(.7f, max(0.f, dot(v, n))));
            if ((i < 4 || i == HEAD || i == BELLY) && age > .103f && n.y > .3f) landed = true;
        }
        speed[i] = capped(v * .9954f, 21.f);
        after += dot(speed[i], speed[i]) / inverseMass[i];
    }
    if (after > before) {
        float keep = sqrtf(before / after);
        for (auto& v : speed) v *= keep;
    }
    return landed && !wasDown;
}

void LooseRide::release(const Pose& p, V v, float side) {
    bool bike = p.travel == BMX;
    active = true;
    age = 0;
    pose = {rideFrame(p), p.travel, p.wheel, p.pedal, p.steer, p.bar};
    bool moto = p.travel == MOTO;
    if (moto) {
        pose.kind = p.vehicleType;
        pose.bar = 0;
    }
    if (!bike && !moto) {
        pose.frame = pose.frame * at(Y * .085f) * rx(p.bar) * at(-Y * .085f);
        pose.bar = 0;
    }
    spin = limit(p.speed / (moto ? motoRadius : bike ? tireR : .031f), -180, 180);
    offset = moto ? V(.03f, .553f) : bike ? V(-.025f, .465f) : V(0, .084f);
    center = pose.frame.pos(offset);
    velocity = v;
    omega = moto ? pose.frame.dir({3.84f * side, 1.72f * side, -2.42f})
                 : pose.frame.dir(V((bike ? 4.8f : 12.4f) * side, 2.8f * side, bike ? -3.54f : -6.84f));
}

void LooseRide::tick(const vector<Vehicle>& cars, int bike, const Vehicle* skip) {
    if (!active || age > 5.2f) return;
    age += step;
    bool bmx = pose.gear == BMX;
    float invI = pose.gear == MOTO ? 2.47f : bmx ? 4.28f : 18.3f;
    FallWorld scene(center, cars, skip);
    velocity.y -= gravity * step;
    center += velocity * step;
    auto& basis = pose.frame;
    basis = axes({}, basis.y + cross(omega, basis.y) * step, basis.z + cross(omega, basis.z) * step);
    float load = 0;
    auto contact = [&](V point, float r) {
        V arm = basis.dir(point - offset), q = center + arm;
        V push = scene.project(q, r);
        if (dot(push, push) < 1e-11f) return;
        V n = unit(push), relative = velocity + cross(omega, arm);
        center += push * .86f;
        float into = -dot(relative, n);
        if (into <= 0) return;
        V lever = cross(arm, n);
        float j = into * (into > 1.5f ? 1.33f : 1.f) / (1 + invI * dot(lever, lever));
        V friction = capped((relative + n * into) * .33f, j * .67f);
        V impulse = n * j - friction;
        velocity += impulse;
        omega += cross(arm, impulse) * invI;
        load += j;
    };
    if (pose.gear == MOTO) {
        for (int s : {-1, 1}) {
            V hub(motoAxle * s, motoRadius);
            for (int i = 0; i < 12; i++) {
                float angle = i * TAU / 12;
                contact(hub + V(cosf(angle), sinf(angle)) * (motoRadius - .067f), .067f);
            }
            contact({-.147f, .331f, s * .257f}, .061f);
            contact({.329f, .984f, s * .345f}, .042f);
            contact({-.906f, .847f, s * .161f}, .093f);
            contact({.639f, 1.187f, s * .167f}, .051f);
            contact({.106f, .57f, s * .167f}, .112f);
        }
    } else if (bmx) {
        for (int s : {-1, 1}) {
            V axle(s < 0 ? bikes[bike].rear : .528f, tireR);
            for (int i = 0; i < 10; i++)
                contact(axle + V(cosf(i * TAU / 10), sinf(i * TAU / 10)) * .247f, .036f);
            for (int i : {-1, 1}) contact(axle + Z * (i * .133f), .037f);
            contact(barPoint(grip(bike, s), -pose.steer, bike), .036f);
            contact(pedalPos(pose.pedal, s), .055f);
        }
        contact({-.302f, .721f}, .081f);
        contact({0, .479f}, .063f);
    } else
        for (int s : {-1, 1}) {
            contact({s * .413f, .139f, 0}, .033f);
            for (int i : {-1, 1}) {
                contact({s * .253f, .031f, i * .099f}, .032f);
                contact({s * .277f, .084f, i * .107f}, .016f);
            }
        }
    velocity = capped(velocity, 15.f) * expf(-step * .21f - load * .032f);
    omega = capped(omega, 21.f) * expf(-step * .42f - load * .104f);
    spin *= expf(-step * .52f - load * .051f);
    pose.wheel += spin * step;
    if (pose.gear == MOTO) pose.pedal += spin * step;
    basis.o = center - basis.dir(offset);
    if (age > 1.48f && len(velocity) < .092f && len(omega) < .21f) age = 6;
}

V recoverySpot(V origin, const vector<Vehicle>& cars) {
    for (int i = 0; i < 193; i++) {
        V p = origin.flat() + forward(i * 2.39996f) * (.31f * sqrtf(i));
        if (hardObstacle(p, .452f, .32f)) continue;
        p.y = ground(p);
        bool ok = true;
        for (auto& c : cars) {
            V d = p - c.p, f = c.facingDir();
            if (abs(dot(d, f)) < c.halfLength() + .5f && abs(dot(d, rightOf(f))) < c.halfWidth() + .488f) {
                ok = false;
                break;
            }
        }
        if (ok) return p;
    }
    origin.y = floorLevel(origin);
    return origin;
}

void standUp(Ragdoll& body, Bones target, float timeLeft) {
    float t = limit(1 - timeLeft / .61f);
    auto& p = body.points;
    Basis basis = torso(target);
    for (int i = 0; i < JOINTS; i++) {
        float bend = sinf(PI * t);
        V goal = target[i];
        if (i == KNEE || i == KNEE + 1)
            goal += basis.x * ((i == KNEE ? .31f : .12f) * bend);
        else if (i == HAND || i == HAND + 1)
            goal += basis.x * (.34f * bend);
        if (i < FOOT || (i >= ELBOW && i < TOE) || i >= HEAD) goal.y -= bend * (i == HEAD ? .43f : .28f);
        if (i == HEAD || i == BELLY) goal += basis.x * (.24f * bend);
        p[i] = mix(p[i], goal, min(1.f, step * (4.2f + 21 * t) + smooth((t - .88f) * 8)));
    }
    for (int i = 0; i < 3; i++) body.solve();
}
