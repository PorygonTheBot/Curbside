#pragma once

// Downtown, Jersey City and Hudson river set dressing.

#include "core/math.h"

void plaza();

void waterFeatures();

void asphalt(V a, V b, bool doubleLine = true);

// Shops wrap two sides of each block. The gap in the middle is an open alley.
void row(V p, V f, float width, int id, int floors, bool jersey);

void tower(V p, float w, float d, float h, int id);

void cities();

void hudson();
