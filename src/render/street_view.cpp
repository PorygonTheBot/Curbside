#include "render/street_view.h"

#include "art/bicycle.h"
#include "art/characters.h"
#include "art/motorcycle.h"
#include "art/signal.h"
#include "render/mesh.h"
#include "render/palette.h"
#include "vehicles/car_model.h"
#include "vehicles/softbody.h"
#include "world/layout.h"
#include "world/metro.h"

Camera reflectedCamera(Camera cam, V center) {
    float plane = overWater(center) ? -2.65f : 0;
    cam.eye.y = 2 * plane - cam.eye.y;
    cam.aim.y = 2 * plane - cam.aim.y;
    return cam;
}

StreetView::StreetView(Camera cam, float aspect, float shift) : eye(cam.eye) {
    V f = unit(cam.aim - eye), r = unit(cross(f, Y + rightOf(f) * cam.bank)), u = cross(r, f);
    float y = tanf(cam.fov * .5f * deg), x = y * aspect;
    sides[0] = unit(f * (x * (1 + shift)) + r);
    sides[1] = unit(f * (x * (1 - shift)) - r);
    sides[2] = unit(f * y + u);
    sides[3] = unit(f * y - u);
}

bool StreetView::sees(V p, float radius) const {
    for (V n : sides)
        if (dot(n, p - eye) < -radius) return false;
    return true;
}

void animateStreet(const Pose& pose, Camera cam, float aspect, float shift, V sun) {
    StreetView view(cam, aspect, shift), mirror(reflectedCamera(cam, pose.p), aspect, shift);
    V side = unit(cross(Y, sun)), up = cross(sun, side);
    auto visible = [&](V p, float radius) {
        V d = p - pose.p;
        bool casts = max(abs(dot(side, d)), abs(dot(up, d))) < 16.5f + radius;
        return casts || view.sees(p, radius) || mirror.sees(p, radius);
    };
    out = &people;
    float time = pose.time;
    for (const auto& head : pose.signals) {
        if (!visible(head.p, 2.8f)) continue;
        bool alongZ = abs(head.f.z) > abs(head.f.x);
        signalHead(head.p, head.f, alongZ ? head.ns : head.ew);
    }
    for (const auto& e : pose.scene) {
        if (!e.skeleton && !e.wrecked && !visible(e.p, e.kind < 0 ? 2.5f : 5.2f)) continue;
        if (motorbike(e.kind)) {
            motorArt::traffic(e, len(e.p - pose.p), time);
            continue;
        }
        if (e.kind == -4) {
            // Wheeled stretcher: aluminium frame, mattress and two leg pairs.
            Frame gurney(facing(e.p, forward(e.yaw)));
            blob({0, .016f, 0}, 2.1f, .7f);
            box({0, .74f, 0}, {1.95f, .05f, .58f}, steel, STEEL);
            box({0, .8f, 0}, {1.85f, .08f, .52f}, color(0xe9edf0), CLOTH);
            box({.78f, .86f, 0}, {.3f, .06f, .44f}, milk, CLOTH);
            for (int end : {-1, 1})
                for (int side : {-1, 1}) {
                    V top(end * .72f, .72f, side * .25f), foot(end * .62f, .09f, side * .25f);
                    tube(foot, top, .018f, steel, 5, STEEL);
                    orb(foot - Y * .03f, {.055f, .055f, .03f}, ink, 6, 4);
                }
            continue;
        }
        if (e.ghost) {
            // LAN multiplayer (#6): another player, drawn exactly like the
            // local rider (tricks, bails and all) in their slot colour.
            riderTint(e.helmet);
            if (e.ghost->seatDriver && e.ghost->travel == MOTO) {
                // Pillion on another player's motorcycle (#28/#34): draw only
                // the rider in the driver's bike frame; the driver's own
                // ghost/local bike is the one motorcycle on screen.
                Frame ride(motorFrame(*e.ghost));
                rider(*e.ghost, int(e.action) % 3);
            } else
                drawBike(*e.ghost, int(e.action) % 3, false);
            riderTint(0);
            continue;
        }
        if (e.kind < 0)
            pedestrian(e, len(e.p - pose.p) < 17.f);
        else
            car(e.p, forward(e.yaw), e.kind, e.chassis, time, e.action > 1, e.action < 0, len(e.p - pose.p),
                e.door, e.swat, e.paint);
    }
    if (visible(fountain, 4.f)) {
        for (int i = 0; i < 13; i++) {
            V f = forward(TAU * i / 13);
            for (int j = 0; j < 9; j++) {
                float t = fmodf(time * 1.24f + j / 9.f + i * .74f, 1.f);
                V p = fountain + f * (.96f + t * 1.46f) + Y * (1.94f + .91f * t - 2.24f * t * t);
                V vel = f * 1.46f + Y * (.91f - 4.48f * t);
                tube(p, p + vel * .066f, .023f, mix(mint, white, t), 5, SPARK);
            }
        }
        for (int j = 0; j < 53; j++) {
            float t = fmodf(time * 1.31f + .631f * j, 1.f);
            V p = fountain + forward(j * 2.4f) * (.93f * t) + Y * (2.78f + 2.97f * t - 3.85f * t * t);
            orb(p, {.032f, .069f, .035f}, milk, 4, 3, SPARK);
        }
    }
    // Procedural trails use recorded pose time so they also run in slow motion.
    if (pose.grind > 0 || pose.wetness > 0) {
        bool fire = pose.grind > 0;
        V f = forward(pose.yaw), r = rightOf(f);
        for (int i = 0; i < 32; i++) {
            float t = fmodf(time * 3.35f + i * .618f, 1.f);
            float side = fire ? pose.grind : sign(sinf(i * 5.31f));
            V a = pose.p - f * (.43f + t * (.11f * abs(pose.speed) + .53f)) +
                  r * (side * (.124f + .31f * t * (.65f + .49f * sinf(i))));
            a.y += (fire ? .25f : .029f) + t * (.28f + .85f * abs(sinf(i * 35.41f))) - .96f * t * t;
            V ray = -f * .101f + Y * (.035f - .08f * t);
            tube(a, a + ray, fire ? .009f : .017f, fire ? mix(lemon, red, t) : color(0xb7e3ff), 4, SPARK);
        }
    }
}
