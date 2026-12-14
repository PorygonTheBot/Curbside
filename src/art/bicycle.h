#pragma once

// BMX and skateboard models, motorcycle rider geometry.

#include "art/skeleton.h"
#include "core/math.h"
#include "game/pose.h"
#include "vehicles/softbody.h"

constexpr float tireR = .279f;

extern V crank;

inline V pedalPos(float a, int i) {
    return crank + V(cosf(a) * .172f, sinf(a) * .172f, .163f) * i;
}

inline V headTube(int id) {
    return {.349f, .702f + bikes[id].lift, 0};
}

inline V grip(int id, int i) {
    return headTube(id) + V(.042f, .257f, .319f * i);
}

inline V barPoint(V a, float angle, int id) {
    V p = headTube(id);
    return p + (rz(.22f) * ry(angle) * rz(-.22f)).dir(a - p);
}

void bicycle(const Pose& p, int id, bool close);

// A two-bone solve keeps both soles planted as the cranks turn. The same
// construction puts the elbows outside the torso through a steering turn.
V joint(V a, V b, float lenA, float lenB, V bend);

// Curved, layered deck with grip tape, two trucks and eight mounting bolts.
void board(const Pose& p);

// Motorcycles share the tire diameter and wheelbase used by the stunt solver.
// The steering head, hands and spinning front assembly use the same transform.
inline Basis motorFrame(const Pose& p) {
    V pivot((p.pitch >= 0 ? -1 : 1) * motoAxle, motoRadius);
    return facing(p.p, forward(p.yaw)) * rz(p.bar) * rx(p.lean) * at(pivot) * rz(p.pitch) * at(-pivot);
}

Basis steeringHead(int kind, float steer);

inline V motorGrip(int kind, int side) {
    return {kind == CRUISER ? .293f : .351f, kind == SPORTBIKE ? .932f : 1.012f,
            side * (kind == SPORTBIKE ? .331f : .36f)};
}

inline V motorPeg(int kind, int side) {
    return {kind == CRUISER ? .026f : -.147f, .329f, side * .232f};
}

Bones motorBones(const Pose& p);
