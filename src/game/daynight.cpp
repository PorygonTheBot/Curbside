// Time-of-day: a 24h clock (one day ~ 20 real minutes) driving sun
// position, sky/fog/ambient lighting, and streetlight/headlight state.
// Deterministic: derived from accumulated sim time (fixed step), so
// headless --test checks see the same values every run.

#include "game/daynight.h"

namespace {

struct Key {
    float hour;    // 0..24
    V sunDir;      // unit direction TO the sun (below horizon at night)
    V sunColor;    // directional light colour
    float sunAmt;  // directional intensity 0..1
    V skyZenith;
    V skyHorizon;
    V fogColor;
    float fogDensity;  // multiplier on shader fog
    float ambient;     // ambient floor 0..1 (night readability)
    float night;       // 0 day .. 1 night (streetlights, headlights, stars)
};

// Keyframes through a full day. Start of day (0h = midnight) is deep night;
// the session starts at 8:00 (morning, close to the old fixed lighting).
const Key keys[] = {
    {0.0f,  {-0.42f, -0.55f, 0.30f}, {0.30f, 0.36f, 0.50f}, 0.14f, {0.015f, 0.030f, 0.070f},
     {0.045f, 0.070f, 0.120f}, {0.030f, 0.045f, 0.085f}, 1.15f, 0.34f, 1.0f},
    {4.5f,  {-0.50f, -0.38f, 0.24f}, {0.30f, 0.36f, 0.50f}, 0.14f, {0.020f, 0.038f, 0.085f},
     {0.055f, 0.085f, 0.140f}, {0.038f, 0.055f, 0.100f}, 1.15f, 0.34f, 1.0f},
    {6.0f,  {-0.72f, 0.02f, 0.18f}, {0.85f, 0.55f, 0.32f}, 0.45f, {0.10f, 0.16f, 0.30f},
     {0.85f, 0.55f, 0.32f}, {0.45f, 0.38f, 0.34f}, 1.05f, 0.42f, 0.55f},
    {7.5f,  {-0.66f, 0.38f, 0.34f}, {1.00f, 0.82f, 0.60f}, 0.85f, {0.24f, 0.45f, 0.80f},
     {0.95f, 0.80f, 0.62f}, {0.72f, 0.74f, 0.80f}, 1.0f, 0.75f, 0.06f},
    {9.0f,  {-0.57f, 0.91f, 0.46f}, {1.00f, 0.94f, 0.82f}, 1.0f, {0.244f, 0.593f, 0.875f},
     {0.90f, 0.82f, 0.70f}, {0.772f, 0.784f, 0.842f}, 1.0f, 1.0f, 0.0f},
    {13.0f, {-0.30f, 0.96f, 0.30f}, {1.00f, 0.96f, 0.88f}, 1.0f, {0.26f, 0.60f, 0.88f},
     {0.92f, 0.85f, 0.74f}, {0.78f, 0.80f, 0.85f}, 1.0f, 1.0f, 0.0f},
    {17.0f, {0.25f, 0.72f, 0.38f}, {1.00f, 0.88f, 0.66f}, 0.92f, {0.32f, 0.52f, 0.82f},
     {0.96f, 0.76f, 0.56f}, {0.78f, 0.76f, 0.78f}, 1.02f, 0.95f, 0.02f},
    {18.75f, {0.78f, 0.16f, 0.30f}, {1.00f, 0.58f, 0.30f}, 0.62f, {0.22f, 0.28f, 0.52f},
     {1.00f, 0.55f, 0.28f}, {0.55f, 0.42f, 0.36f}, 1.08f, 0.60f, 0.42f},
    {19.75f, {0.80f, -0.14f, 0.22f}, {0.70f, 0.42f, 0.30f}, 0.28f, {0.05f, 0.08f, 0.22f},
     {0.55f, 0.28f, 0.22f}, {0.20f, 0.18f, 0.24f}, 1.12f, 0.38f, 0.85f},
    {21.0f, {0.55f, -0.45f, 0.20f}, {0.30f, 0.36f, 0.50f}, 0.14f, {0.015f, 0.030f, 0.070f},
     {0.045f, 0.070f, 0.120f}, {0.030f, 0.045f, 0.085f}, 1.15f, 0.34f, 1.0f},
    {24.0f, {-0.42f, -0.55f, 0.30f}, {0.30f, 0.36f, 0.50f}, 0.14f, {0.015f, 0.030f, 0.070f},
     {0.045f, 0.070f, 0.120f}, {0.030f, 0.045f, 0.085f}, 1.15f, 0.34f, 1.0f},
};
constexpr int keyCount = sizeof(keys) / sizeof(keys[0]);

}  // namespace

void DayNight::advance(float dt) {
    clockHours += dt * hoursPerSecond;
    if (clockHours >= 24.f) clockHours -= 24.f;
}

void DayNight::evaluate() const {
    const Key* a = &keys[keyCount - 1];
    const Key* b = &keys[0];
    for (int i = 0; i + 1 < keyCount; i++)
        if (clockHours >= keys[i].hour && clockHours < keys[i + 1].hour) {
            a = &keys[i];
            b = &keys[i + 1];
            break;
        }
    float t = (clockHours - a->hour) / max(.001f, b->hour - a->hour);
    t = limit(t);
    sunDir = unit(mix(a->sunDir, b->sunDir, t));
    sunColor = mix(a->sunColor, b->sunColor, t);
    sunAmt = mix(a->sunAmt, b->sunAmt, t);
    skyZenith = mix(a->skyZenith, b->skyZenith, t);
    skyHorizon = mix(a->skyHorizon, b->skyHorizon, t);
    fogColor = mix(a->fogColor, b->fogColor, t);
    fogDensity = mix(a->fogDensity, b->fogDensity, t);
    ambient = mix(a->ambient, b->ambient, t);
    night = mix(a->night, b->night, t);
    // Moon direction: roughly opposite the sun, kept above the horizon.
    V moon = -sunDir;
    moon.y = abs(moon.y) * .8f + .25f;
    moonDir = unit(moon);
}

string DayNight::label() const {
    int h = int(clockHours) % 24;
    int m = int((clockHours - h) * 60.f);
    int hh = h % 12;
    if (hh == 0) hh = 12;
    return fmt("%d:%02d %s", hh, m, h < 12 ? "AM" : "PM");
}
