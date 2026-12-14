#pragma once

// Time-of-day clock and lighting keyframes (issue #7).

#include "core/math.h"

struct DayNight {
    // One full day lasts ~20 real minutes (1 game-hour ~ 50 s).
    static constexpr float daySeconds = 1200.f;
    static constexpr float hoursPerSecond = 24.f / daySeconds;
    static constexpr float startHour = 8.f;  // morning, near the old fixed light

    float clockHours = startHour;
    mutable V sunDir = {-.57f, .91f, .46f}, moonDir = {.4f, .6f, -.3f};
    mutable V sunColor = {1.f, .94f, .82f}, skyZenith = {.244f, .593f, .875f};
    mutable V skyHorizon = {.9f, .82f, .7f}, fogColor = {.772f, .784f, .842f};
    mutable float sunAmt = 1.f, fogDensity = 1.f, ambient = 1.f, night = 0.f;

    void advance(float dt);
    void evaluate() const;
    string label() const;
    bool streetlights() const { return night > .35f; }
};
