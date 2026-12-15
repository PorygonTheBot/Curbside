#pragma once

// Underground station interior (issue #19). The hall is rebuilt when the
// player descends at a stair entrance and drawn only while they are below.

#include "core/math.h"
#include "render/mesh.h"

extern Mesh subwayMesh;
extern bool subwayMeshDirty;

// Hall frame: floor origin, facing along the platform.
extern V subwayFloor;
extern float subwayYaw;
extern float subwayTrainOff;  // current animated train offset (m)

void buildSubwayStation(V entrance, float yaw, const string& line);

// Camera anchors in the hall, in world space.
V subwayEye();
V subwayAim();
// Where the rider stands on the platform.
V subwayStand(float& yaw);
// Train riding the platform track: offset along the platform in metres.
// 3.2 s cycle — arrive (2.2 s), dwell with doors lit, depart, hide.
// Used by the renderer each frame; subwayTime advances it (see game.cpp).
float subwayTrainOffset(float time);
// Boarding pose: on the platform by the train, facing it for the ride.
V subwayBoard(float& yaw);
