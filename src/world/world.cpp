#include "world/world.h"

#include "core/math.h"
#include "render/mesh.h"
#include "world/city.h"
#include "world/skyline.h"
#include "world/terrain.h"

void makeWorld() {
    out = &town;
    dice.seed(99);
    cities();
    lines();
    waterFeatures();
    hudson();
    skyline.make();
}
