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
