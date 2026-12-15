#pragma once

// Working traffic-light heads: a pole-mounted three-lamp signal whose
// lit aspect follows the street simulation clock.

#include "core/math.h"
#include "game/pose.h"

// aspect: 0 red, 1 amber, 2 green. The head faces direction f (toward
// the drivers who must read it); lamps are drawn on that face.
void signalHead(V p, V f, int aspect);
