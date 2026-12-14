#pragma once

// Per-frame animated street mesh assembly.

#include "core/math.h"
#include "game/pose.h"

// Only skip an actor when its complete bounds miss the main view, the
// reflection and the local shadow map. Simulation and replay stay full-size.
Camera reflectedCamera(Camera cam, V center);

struct StreetView {
    V eye, sides[4];
    StreetView(Camera cam, float aspect, float shift);
    bool sees(V p, float radius) const;
};

void animateStreet(const Pose& pose, Camera cam, float aspect, float shift, V sun);
