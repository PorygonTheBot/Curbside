#pragma once

// Skate-spot geometry records and fixed district layout constants.

#include "core/math.h"

// World descriptors also feed the contact solver, chase camera and driveable streets.
struct Block {
    V p;
    float w, d, top;
};

struct Rail {
    V a, b, f;
    float length;
};

struct Ramp {
    V o, f, r;
    float width;
    vector<V> profile;
    bool curved = false;
    float height(float x) const;
};

struct Wet {
    V p;
    float w, d;
};

extern vector<Block> blocks;

extern vector<Ramp> ramps;

extern vector<Rail> rails;

extern vector<Wet> puddles;

// Two shores share one coordinate system. +X points east and -Z points north.
constexpr float eastBank = -112, westBank = -292, crossing = 34, westEnd = -492, eastEnd = 132, limitZ = 134;

constexpr V fountain(10.f, 0, -23.5f);

inline const vector<float> avenues = {-464, -395, -320, -88, -24, 24, 88};

inline const vector<float> crossStreets = {-108, -54, 34, 102};
