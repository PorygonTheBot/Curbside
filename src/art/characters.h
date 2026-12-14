#pragma once

// Rider and pedestrian skeletons and drawing.

#include "art/skeleton.h"
#include "core/math.h"
#include "game/pose.h"

Basis rideFrame(const Pose& p);

Bones riderBones(const Pose& p, int id);

void rider(const Pose& p, int id);

// LAN multiplayer (issue #6): per-slot jersey colour. Slot 0 keeps the
// classic teal; riderTint() recolours the riders drawn after it.
V playerColor(int slot);
void riderTint(int slot);

void drawDroppedRide(const Pose& p, int id);

// Short-lived, flat-colour particles. No new random draws during replays.
void drawImpacts(const Pose& p, bool blood);

void drawBike(const Pose& p, int id, bool showcase);

Bones pedestrianBones(int id, float stride, const CombatPose& action, float run = 0, bool patrol = false);

inline Basis humanFrame(V p, float yaw, const CombatPose& a) {
    return facing(p, forward(yaw)) * at(Y * .88f) * rz(.237f * a.reel) * at(-Y * .88f);
}

void pedestrian(const Extra& e, bool close);
