#pragma once

// Street furniture and generic buildings.

#include "core/math.h"

extern const unsigned shopInk[];

void roofTank(V p, float r);

void fireEscape(float x, float bottom, int floors);

void storefront(float w, int id, int variant = 0);

void building(V pos, float angle, float w, int floors, int id, float depth = 8.6f, bool tank = false);

extern vector<std::pair<V, float>> treeCrowns;

void tree(V p, float scale = 1);

void bench(V p, V f);

void lamp(V p, V dir, bool light = false);
