#include "art/signal.h"

#include "render/mesh.h"
#include "render/palette.h"

void signalHead(V p, V f, int aspect) {
    Frame local(facing(p, f));
    V pole = color(0x36424a);
    taper(Y * .1f, Y * 4.4f, .13f, .09f, pole, 8, STEEL);
    blob(Y * .09f, 1.1f, 1.1f);
    // Housing and visored lamps, front (+Z local) toward the drivers.
    box({0, 4.95f, 0}, {.62f, 1.62f, .44f}, color(0x2b332b));
    tube({0, 5.55f, .06f}, {0, 5.85f, .3f}, .05f, pole, 6);
    tube({0, 4.95f, .06f}, {0, 5.1f, .3f}, .05f, pole, 6);
    const V lit[3] = {color(0xff3b26), color(0xffb300), color(0x22d95e)};
    const V dark[3] = {color(0x5a241c), color(0x5c4416), color(0x17452a)};
    for (int k = 0; k < 3; k++) {
        float lampY = 5.45f - .5f * k; // red, amber, green top to bottom
        bool on = (aspect == 0 && k == 0) || (aspect == 1 && k == 1) || (aspect == 2 && k == 2);
        tube({0, lampY, .22f}, {0, lampY, .34f}, .185f, black, 10);
        orb({0, lampY, .33f}, {.30f, .30f, .08f}, on ? lit[k] : dark[k], 9, 4, on ? LIT : ENAMEL, false);
        // Short visor over each lamp.
        quad({-.22f, lampY + .16f, .24f}, {.22f, lampY + .16f, .24f}, {.22f, lampY + .1f, .52f},
             {-.22f, lampY + .1f, .52f}, black);
    }
}
