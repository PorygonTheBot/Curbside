#include "world/layout.h"

float Ramp::height(float x) const {
    if (x < 0 || x > profile.back().x) return 0;
    for (size_t i = 1; i < profile.size(); i++) {
        V a = profile[i - 1], b = profile[i];
        if (x <= b.x) return mix(a.y, b.y, limit((x - a.x) / max(.001f, b.x - a.x)));
    }
    return 0;
}

vector<Block> blocks;

vector<Ramp> ramps;

vector<Rail> rails;

vector<Wet> puddles;
