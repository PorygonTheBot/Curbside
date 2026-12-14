#pragma once

// Midtown street props and subway entrances.

#include "core/math.h"

// Sidewalk furniture is built in local space. X runs along the curb, Z faces
// the pedestrian. Thin graphics use a single painted face each.
void mtProp(int type, int variant);

// The station stair darkens into the sidewalk. Green globe lights and route
// medallions remain legible from either side of the street.
void mtSubway(string lines);
