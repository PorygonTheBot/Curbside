#include "game/stops.h"

int closestStop(V p) {
    int best = 0;
    float shortest = 1.e7f;
    for (int i = 0; i < stopCount; i++) {
        float d = len(p - stops[i].pos);
        if (d < shortest) {
            best = i;
            shortest = d;
        }
    }
    return best;
}
