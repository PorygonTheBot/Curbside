#pragma once

// Ground height, collision solids, rails and ramps.

#include "core/math.h"
#include "world/layout.h"
#include "world/metro.h"

extern vector<Block> pavement;

void solid(V p, float w, float d, float h);

bool sidewalk(V p);

inline float floorLevel(V p) {
    return (midtown(p) ? 0.f : deck(p.x)) + (sidewalk(p) ? .105f : 0);
}

float ground(V p);

bool hardObstacle(V p, float radius, float minHeight = .24f);

bool wet(V p);

// Kickers, funboxes, quarter pipes, stairs and coping. Positive X follows the line.
void addRail(V a, V b, bool chunky = false);

void ramp(V o, V f, float w, vector<V> profile, int style = 0);

void lines();
