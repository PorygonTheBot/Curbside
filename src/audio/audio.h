#pragma once

// Procedural audio: PulseAudio on Linux (runtime-loaded), waveOut on Windows,
// CoreAudio on macOS.

#include <atomic>
#include <thread>

#include "core/math.h"

// Optional stereo sound. A short original beat and all effects are synthesized
// into a small buffer. No files, background downloads or audio server required.
// Six-speed rev bands couple the dash and synthesizer. Wheel spin captures
// freewheeling over the ramps while motorPitch supplies the engine note.
int motorGear(float speed);

// Car gearing (issue #1): five forward gears plus reverse. Redlines are
// per-body so a fast coupe's tach reads differently from a van's.
inline int carGear(float speed, int kind) {
    // Issue #22: the shift gates sit below each body's top speed, so top gear
    // is actually reachable. Sixth engages near the top of the run.
    constexpr float fast[] = {9.f, 17.f, 25.f, 34.f, 43.f};
    constexpr float slow[] = {7.f, 13.f, 19.f, 27.f, 35.f};
    const float* redline = (kind == 4 || kind == 6) ? fast : slow;  // COUPE / PATROL
    if (speed < -.1f) return 0;
    int gear = 1;
    for (int i = 0; i < 5; i++)
        if (speed > redline[i]) gear++;
    return gear;
}

inline float carPitch(float speed, int kind) {
    constexpr float fast[] = {9.f, 17.f, 25.f, 34.f, 43.f, 52.f};
    constexpr float slow[] = {7.f, 13.f, 19.f, 27.f, 35.f, 44.f};
    const float* redline = (kind == 4 || kind == 6) ? fast : slow;
    int gear = carGear(speed, kind);
    if (gear == 0) return .35f;
    return .12f + .88f * limit(abs(speed) / redline[gear - 1]);
}

inline float motorPitch(float speed) {
    constexpr float redline[] = {10.3f, 16.1f, 22.8f, 30.6f, 39.2f, 49.f};
    return .12f + .88f * limit(abs(speed) / redline[motorGear(speed) - 1]);
}

enum Sound {
    TICK,
    START,
    JUMP,
    SPIN,
    LOCK,
    LAND,
    REWIND,
    BUMP,
    SPLASH,
    HORN,
    CRUNCH,
    SWISH,
    THUD,
    POP,
    SHOT,
    SOUND_COUNT
};

struct Audio {
    std::atomic<bool> active{false}, muted{false}, music{true};
    std::atomic<float> speed{0}, grind{0}, volume{1};
    std::atomic<unsigned> events{0};
    std::thread worker;
    void play(Sound event) { events.fetch_or(1u << event); }
    void run();
    float age[SOUND_COUNT];
    Audio() {
        for (float& a : age) a = 10;
    }
    uint32_t seed = 5607;
    int clock = 0;
    std::atomic<float> motor{0}, rev{0}, skidding{0};
    std::atomic<float> sportEngine{0};
    // Siren wail level (0..1) from the nearest active ambulance; the synth
    // sweeps a triangle-ish tone while level > 0.
    std::atomic<float> siren{0};
    float sirenPhase = 0, sirenGain = 0;
    float clutch = 0, motoPhase = 0;
    float piston = 0, enginePitch = 0;
    float filtered = 0, gain = 0, rolling = 0, pulse = 0;
    static constexpr float bass[] = {73.416f, 73.416f, 82.4f, 98, 65.41f, 65.41f, 55, 65.41f};
    static constexpr float riff[] = {293.66f, 0,       349.23f, 440, 523.25f, 440,     0,       392,
                                     329.63f, 293.66f, 261.63f, 0,   220,     261.63f, 329.63f, 0};
    void synthesize(int16_t* pcm, int frames);
    void start() {
        active = true;
        worker = std::thread([this] { run(); });
    }
    void stop() {
        active = false;
        if (worker.joinable()) worker.join();
    }
    ~Audio() { stop(); }
};

extern Audio audio;
