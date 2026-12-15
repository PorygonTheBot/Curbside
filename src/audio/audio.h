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

// Braking-squeal gate (#31): 0 below `low`, ramps to 1 at `high`, so the
// squeal eases in while sliding at speed instead of blasting the whole stop.
inline float brakeLevel(float speed, float low = 5.f, float high = 11.f) {
    return limit((abs(speed) - low) / max(.001f, high - low));
}

// Per-body engine voice (#18): firing-rate base/span and harmonic mix. A taxi
// inline-four, a lumpy V8, a diesel van and a screaming sport bike should not
// share one oscillator.
struct Timbre {
    float base, span;               // idle firing Hz, extra Hz at redline
    float h1, h2, h3, h4;           // harmonic weights
    float rough;                    // induction/filtered noise mix
};
inline const Timbre& engineTimbre(int kind) {
    static constexpr Timbre voice[] = {
        {30, 92, .92f, .52f, .32f, .16f, .16f},   // TAXI
        {27, 86, .88f, .58f, .38f, .20f, .18f},   // SEDAN
        {24, 78, .90f, .62f, .30f, .18f, .22f},   // TOWNCAR
        {18, 54, .96f, .78f, .34f, .22f, .46f},   // VAN (diesel)
        {40, 155, .72f, .40f, .48f, .40f, .10f},  // COUPE (REDLINE)
        {26, 98, .86f, .60f, .36f, .22f, .20f},   // WAGON
        {33, 132, .78f, .46f, .44f, .34f, .12f},  // PATROL V8
        {58, 335, .62f, .30f, .54f, .30f, .30f},  // SPORTBIKE
        {22, 170, .70f, .92f, .26f, .30f, .28f},  // CRUISER V-twin
        {24, 182, .70f, .94f, .24f, .28f, .26f},  // MOTORCOP V-twin
        {16, 46, .98f, .82f, .30f, .24f, .52f},   // AMBULANCE diesel
        {19, 62, .97f, .74f, .36f, .26f, .44f},   // TRUCK diesel
        {28, 92, .86f, .62f, .34f, .20f, .24f},   // PICKUP V6
        {36, 145, .74f, .44f, .46f, .36f, .12f},  // CONVERTIBLE V8
    };
    int k = kind < 0 ? 0 : kind > 13 ? 13 : kind;
    return voice[k];
}

// Car gearing (issue #1): five forward gears plus reverse. Redlines are
// per-body so a fast coupe's tach reads differently from a van's.
inline int carGear(float speed, int kind) {
    // Issue #22: the shift gates sit below each body's top speed, so top gear
    // is actually reachable. Sixth engages near the top of the run.
    constexpr float fast[] = {9.f, 17.f, 25.f, 34.f, 43.f};
    constexpr float slow[] = {7.f, 13.f, 19.f, 27.f, 35.f};
    // Fast bodies: COUPE, PATROL, CONVERTIBLE (see Body enum order).
    const float* redline = (kind == 4 || kind == 6 || kind == 13) ? fast : slow;
    if (speed < -.1f) return 0;
    int gear = 1;
    for (int i = 0; i < 5; i++)
        if (speed > redline[i]) gear++;
    return gear;
}

inline float carPitch(float speed, int kind) {
    constexpr float fast[] = {9.f, 17.f, 25.f, 34.f, 43.f, 52.f};
    constexpr float slow[] = {7.f, 13.f, 19.f, 27.f, 35.f, 44.f};
    const float* redline = (kind == 4 || kind == 6 || kind == 13) ? fast : slow;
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
    HORN_MOTO,
    HORN_TRUCK,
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
    // Current body (-1 on foot / BMX), so the synth can pick its voice.
    std::atomic<int> engineKind{-1};
    // Siren wail level (0..1) from the nearest active ambulance; the synth
    // sweeps a triangle-ish tone while level > 0.
    std::atomic<float> siren{0};
    float sirenPhase = 0, sirenGain = 0;
    float clutch = 0, motoPhase = 0;
    float piston = 0, enginePitch = 0;
    float filtered = 0, gain = 0, rolling = 0, pulse = 0;
    // Braking squeal (#31): band-shaped noise around a slowly wandering,
    // intermittently gated tone instead of the old fixed 5811 Hz screech.
    float brakeBand = 0, brakeTone = 0, brakePhase = 0, brakeGate = 0;
    unsigned brakeChop = 0x2545F491u;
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
