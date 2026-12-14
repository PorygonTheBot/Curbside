#include "art/skeleton.h"

Basis axes(V origin, V up, V across) {
    up = unit(up);
    if (len(up) < .5f) up = Y;
    V x = unit(cross(up, across));
    if (len(x) < .5f) x = unit(cross(up, abs(up.z) > .8f ? X : Z));
    return {origin, x, up, unit(cross(x, up))};
}
