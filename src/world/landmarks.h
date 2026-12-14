#pragma once

// Signature Midtown landmark buildings and neighbourhood names.

#include "core/math.h"

// Mid-rise silhouettes are generated from the footprint data. These eleven
// sites have additional architecture tied to their city building IDs. All
// offsets are in metres, relative to the footprint's bounding-box centre.
namespace midtownArt {

inline const V stone = color(0xd8cbb4), ivory = color(0xeee6d0), silver = color(0xc4cdd3), bronze = color(0xb58343),
        granite = color(0x988c81), lead = color(0x536575), brass = color(0xf8ce68), pane = color(0x27354a),
        copper = color(0x6e9485);

}  // namespace midtownArt

float landmark(int bin, V center, float width, float depth, float height);

bool signatureBuilding(int bin);

// Local names are displayed as you ride. Street centerlines also drive
// lane paint, corner signs, and the traffic network.
string neighborhood(V p);
