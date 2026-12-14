#pragma once

// Motorcycle, helmet and traffic actor models.

#include "art/skeleton.h"
#include "core/math.h"
#include "game/pose.h"

namespace motorArt {

inline const V nickel = color(0xced7d6), alloy = color(0x727e8b), graphite = color(0x272939), tireBlack = color(0x141521),
        amber = color(0xff9219), brass = color(0xe3a446), patrolBlue = color(0x183c80), violet = color(0x6b42aa),
        scarlet = color(0xff2929);

// Chopped elliptical sections give the tank, fairings and tail a continuous
// silhouette, with a broad flat panel along the flanks for the painted stripe.
struct Section {
    float x, lo, hi, w;
};

void motorcycle(const Pose& p, int detail, bool chase = false, bool parked = false);

void helmet(int kind, int detail, bool player);

void npc(const Pose& p, int detail);

void shadow(V pos, V f, float grade, float pitch, bool chase, float time);

void debris(const LoosePose& loose, V loc, int detail);

void traffic(const Extra& e, float distance, float time);

}  // namespace motorArt
