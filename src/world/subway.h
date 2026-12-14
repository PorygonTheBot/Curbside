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

void buildSubwayStation(V entrance, float yaw, const string& line);

// Camera anchors in the hall, in world space.
V subwayEye();
V subwayAim();
// Where the rider stands on the platform.
V subwayStand(float& yaw);
