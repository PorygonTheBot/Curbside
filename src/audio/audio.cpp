#include "audio/audio.h"

#include "vehicles/softbody.h"

#ifdef _WIN32
#include "platform/win32.h"

#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#elif defined(__APPLE__)
#include <chrono>
#include <thread>

#include <AudioToolbox/AudioToolbox.h>
#else
#include <dlfcn.h>
#include <unistd.h>
#endif

int motorGear(float speed) {
    constexpr float shift[] = {10.3f, 16.1f, 22.8f, 30.6f, 39.2f};
    int gear = 1;
    for (float redline : shift)
        if (speed > redline) gear++;
    return gear;
}

Audio audio;

#if defined(__APPLE__)
namespace { Audio* audioCallbackTarget = nullptr; }
#endif

#ifdef _WIN32
void Audio::run() {
    // waveOut (winmm) is always present and adds no dependencies. Five small
    // blocks keep about 44 ms queued, close to the PulseAudio target.
    HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!ready) return;
    WAVEFORMATEX format = {};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 2;
    format.nSamplesPerSec = 44100;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 4;
    format.nAvgBytesPerSec = 44100 * 4;
    HWAVEOUT sink = nullptr;
    if (waveOutOpen(&sink, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(ready), 0, CALLBACK_EVENT) !=
        MMSYSERR_NOERROR) {
        CloseHandle(ready);
        return;
    }
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    constexpr int blocks = 5, frames = 384;
    int16_t pcm[blocks][frames * 2];
    WAVEHDR header[blocks] = {};
    for (int i = 0; i < blocks; i++) {
        header[i].lpData = reinterpret_cast<LPSTR>(pcm[i]);
        header[i].dwBufferLength = sizeof pcm[i];
        waveOutPrepareHeader(sink, &header[i], sizeof header[i]);
        header[i].dwFlags |= WHDR_DONE;  // free for the first fill
    }
    bool failed = false;
    while (active && !failed) {
        bool wrote = false;
        for (auto& h : header) {
            if (!(h.dwFlags & WHDR_DONE)) continue;
            synthesize(reinterpret_cast<int16_t*>(h.lpData), frames);
            h.dwFlags &= ~WHDR_DONE;
            if (waveOutWrite(sink, &h, sizeof h) != MMSYSERR_NOERROR) {
                failed = true;
                break;
            }
            wrote = true;
        }
        if (!wrote) WaitForSingleObject(ready, 20);
    }
    waveOutReset(sink);
    for (auto& h : header) waveOutUnprepareHeader(sink, &h, sizeof h);
    waveOutClose(sink);
    CloseHandle(ready);
}
#elif defined(__APPLE__)
void Audio::run() {
    // CoreAudio default output unit: always present, no dependencies.
    AudioComponentDescription desc = {};
    desc.componentType = kAudioUnitType_Output;
    desc.componentSubType = kAudioUnitSubType_DefaultOutput;
    desc.componentManufacturer = kAudioUnitManufacturer_Apple;
    AudioComponent component = AudioComponentFindNext(nullptr, &desc);
    if (!component) return;
    AudioUnit unit = nullptr;
    if (AudioComponentInstanceNew(component, &unit) != noErr || !unit) return;

    AudioStreamBasicDescription format = {};
    format.mSampleRate = 44100;
    format.mFormatID = kAudioFormatLinearPCM;
    format.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
    format.mChannelsPerFrame = 2;
    format.mFramesPerPacket = 1;
    format.mBitsPerChannel = 16;
    format.mBytesPerFrame = 4;
    format.mBytesPerPacket = 4;

    AURenderCallback callback = [](void*, AudioUnitRenderActionFlags*, const AudioTimeStamp*,
                                   UInt32, UInt32 frames, AudioBufferList* buffers) -> OSStatus {
        // The callback receives no Audio*, so stash it via a file-scope pointer
        // set below. Frames arrive in small blocks; synthesize exactly that many.
        AudioBuffer& buffer = buffers->mBuffers[0];
        UInt32 count = frames;
        if (buffer.mDataByteSize < count * 4) count = buffer.mDataByteSize / 4;
        if (audioCallbackTarget) audioCallbackTarget->synthesize(reinterpret_cast<int16_t*>(buffer.mData), int(count));
        return noErr;
    };
    AURenderCallbackStruct io = {callback, nullptr};
    if (AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &format,
                             sizeof format) != noErr ||
        AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &io,
                             sizeof io) != noErr ||
        AudioUnitInitialize(unit) != noErr) {
        AudioComponentInstanceDispose(unit);
        return;
    }
    audioCallbackTarget = this;
    if (AudioOutputUnitStart(unit) != noErr) {
        audioCallbackTarget = nullptr;
        AudioUnitUninitialize(unit);
        AudioComponentInstanceDispose(unit);
        return;
    }
    while (active) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    audioCallbackTarget = nullptr;
    AudioOutputUnitStop(unit);
    AudioUnitUninitialize(unit);
    AudioComponentInstanceDispose(unit);
}
#else
void Audio::run() {
    // The simple client ABI is looked up only if the desktop supplies it.
    void* lib = dlopen("libpulse-simple.so.0", RTLD_LAZY | RTLD_LOCAL);
    if (!lib) return;
    struct SampleSpec {
        int format;
        uint32_t rate;
        uint8_t channels;
    };
    struct BufferAttr {
        uint32_t maxBytes, target, prebuffer, minRequest, fragment;
    };
    using Open = void* (*)(const char*, const char*, int, const char*, const char*, const SampleSpec*,
                           const void*, const BufferAttr*, int*);
    using Write = int (*)(void*, const void*, size_t, int*);
    auto open = (Open)dlsym(lib, "pa_simple_new");
    auto write = (Write)dlsym(lib, "pa_simple_write");
    auto close = (void (*)(void*))dlsym(lib, "pa_simple_free");
    if (!open || !write || !close) {
        dlclose(lib);
        return;
    }
    SampleSpec spec{3, 44100, 2};
    BufferAttr attr{~0u, 6144, ~0u, ~0u, ~0u};
    void* sink = open(nullptr, "Curbside BMX", 1, nullptr, "Freestyle", &spec, nullptr, &attr, nullptr);
    if (!sink) {
        dlclose(lib);
        return;
    }
    int16_t pcm[512];
    while (active) {
        synthesize(pcm, 256);
        if (write(sink, pcm, sizeof pcm, nullptr) < 0) break;
    }
    close(sink);
    dlclose(lib);
}
#endif

void Audio::synthesize(int16_t* pcm, int frames) {
    unsigned e = events.exchange(0);
    for (int j = 0; j < SOUND_COUNT; j++)
        if (e & (1u << j)) age[j] = 0;
    float roll = speed.load(), spark = grind.load(), level = muted ? 0 : volume.load();
    bool beat = music.load();
    float motorNote = sportEngine.load();
    float pitch = motor.load(), drift = skidding.load(), accel = rev.load();
    for (int i = 0; i < frames; i++) {
        seed = seed * 1664525u + 1013904223u;
        float hiss = int32_t(seed) / 2147483648.f;
        filtered += .17f * (hiss - filtered);
        rolling += .0035f * (roll - rolling);
        pulse = fmodf(pulse + (.0005f * rolling), 1.f);
        float y = (filtered * .066f + hiss * .013f + (pulse < .05f ? .026f : 0)) * rolling;
        float t = clock / 44100.f;
        y += spark * (.112f * hiss + .052f * sinf(t * 6153 + hiss));
        int kind = engineKind.load();
        bool bike = kind >= SPORTBIKE && kind <= MOTORCOP;
        const Timbre& voice = engineTimbre(kind);
        enginePitch += (pitch - enginePitch) * .0012f;
        piston = fmodf(piston + TAU * (voice.base + enginePitch * voice.span) / 44100.f, TAU);
        if (!bike && kind >= 0)
            y += limit(enginePitch * 18.f) * (.039f + .038f * accel) *
                 (voice.h1 * sinf(piston) + voice.h2 * sinf(2 * piston) +
                  voice.h3 * sinf(3 * piston) + voice.h4 * sinf(4 * piston) + voice.rough * filtered);
        clutch += (motorNote - clutch) * .00091f;
        if (bike) {
            // Bikes fire faster and carry the voice's own harmonic signature:
            // a V-twin's uneven second pulse, an inline-four's scream.
            float bikeFreq = .5f * TAU * (voice.base * .85f + voice.span * .82f * clutch);
            motoPhase = fmodf(motoPhase + bikeFreq / 44100.f, TAU);
            float throttle = .052f + .039f * accel + .025f * clutch;
            y += throttle * limit(clutch * 16.f) *
                 (voice.h1 * sinf(motoPhase) + voice.h2 * sinf(2 * motoPhase) +
                  voice.h3 * sinf(3 * motoPhase) + voice.h4 * sinf(4 * motoPhase) +
                  voice.rough * filtered);
        }
        // Braking squeal (#31): filtered noise band plus a soft tone that
        // wanders in pitch and chops in and out, instead of a constant pure
        // 5811 Hz screech. `drift` already carries the speed gate from
        // main.cpp and the burnout level, so both mellow together.
        if (drift > .001f) {
            brakeBand += .16f * (hiss - brakeBand);               // ~1.5 kHz band
            brakeTone += .0011f * (hiss - brakeTone);             // slow pitch wander
            brakeChop = brakeChop * 1664525u + 1013904223u;
            float chop = (brakeChop >> 28) < 9 ? 1.f : .28f;      // mostly on, catching air
            brakeGate += .01f * (chop - brakeGate);                // smooth the chopping
            float freq = 2400.f + 900.f * brakeTone - 500.f * drift;
            brakePhase = fmodf(brakePhase + TAU * freq / 44100.f, TAU);
            float squeal = brakeBand + .55f * sinf(brakePhase) + .2f * sinf(2 * brakePhase);
            y += .030f * drift * brakeGate * squeal;
        } else {
            brakeGate *= .995f;
        }
        {
            float target = siren.load();
            sirenGain += (target - sirenGain) * .004f;
            if (sirenGain > .003f) {
                float sweep = .5f + .5f * sinf(((clock % 54000) / 54000.f) * TAU);
                float freq = 640.f + 470.f * sweep;
                sirenPhase = fmodf(sirenPhase + TAU * freq / 44100.f, TAU);
                float wail = sinf(sirenPhase) + .35f * sinf(2 * sirenPhase) + .12f * sinf(3 * sirenPhase);
                y += sirenGain * .085f * wail;
            }
        }
        if (beat) {
            int b = clock / 7200, bar = b % 16;
            float u = (clock % 7200) / 44100.f;
            if (bar == 0 || bar == 7 || bar == 10 || bar == 14)
                y += .19f * sinf(u * 314 + 18 * (1 - expf(-u * 21))) * expf(-u * 21);
            if (bar == 4 || bar == 12) y += .148f * (hiss + filtered) * expf(-u * 19);
            y += .058f * hiss * expf(-u * (b % 2 ? 58 : 101));
            float bt = (clock % 28800) / 44100.f, nt = (clock % 14400) / 44100.f;
            float low = bt * bass[(b / 4) % 8] * TAU;
            y += .105f * (sinf(low) + .29f * sinf(2 * low)) * expf(-bt * 3.6f) *
                 limit((28800 - clock % 28800) / 300.f);
            float n = riff[(b / 2) % 16] * nt * TAU;
            y += .047f * (sinf(n + .84f * sinf(n * 2)) + sinf(n * 1.498f) * .5f) * expf(-nt * 9) *
                 limit((14400 - clock % 14400) / 300.f);
        }
        for (int j = 0; j < SOUND_COUNT; j++) {
            float a = age[j];
            if (a >= 1) continue;
            age[j] += 1.f / 44100;
            switch (j) {
            case TICK:
                y += .138f * sinf(a * 3600) * expf(-81 * a);
                break;
            case START:
            case LAND: {
                float note = j == START ? 392 : 660;
                y += .142f * sinf(TAU * (a + max(0.f, a - .072f) * .5f) * note) * expf(-a * 10);
                break;
            }
            case JUMP:
                y += .23f * (filtered + sinf(a * 510) * .4f) * expf(-a * 26);
                break;
            case SPIN:
                y += .076f * (filtered * 2 + sinf(a * (2411 - a * 2414))) * expf(-a * 6);
                break;
            case LOCK:
                y += .195f * (sinf(a * 7520) + hiss) * expf(-a * 17);
                break;
            case CRUNCH:
                y += (.39f * filtered + .16f * hiss + .24f * sinf(a * (364.f - 154 * a))) * expf(-8 * a);
                y += .086f * (sinf(a * 4661) + sinf(a * 2734) + hiss) * expf(-10 * a) * cosf(a * 95);
                break;
            case SWISH:
                y += .214f * filtered * expf(-112.f * (a - .087f) * (a - .087f));
                break;
            case POP:
                y += (.52f * hiss + .45f * filtered) * expf(-47 * a);
                y += .31f * sinf(1320 * a / (1 + 6 * a)) * expf(-23 * a);
                break;
            case THUD:
                y += (.326f * sinf(a * (689 - 1160 * a)) + .27f * filtered) * expf(-20 * a);
                break;
            case BUMP:
                y += .28f * (filtered + sinf(a * 348)) * expf(-a * 34);
                break;
            case REWIND:
                y += .129f * sinf(a * (9401 - 13274 * a) + sinf(a * 121) * 4) * expf(-a * 6);
                break;
            case HORN: {
                // Two-tone car horn with a short attack, breath and tail.
                float env = limit(a * 55.f) * limit((.34f - a) * 9.f);
                y += .115f * env * (sinf(a * 1961) + .82f * sinf(a * 2470) +
                                    .38f * sinf(a * 3930) + .13f * filtered);
                break;
            }
            case HORN_MOTO: {
                // A small bike beeper: one bright note.
                float env = limit(a * 90.f) * limit((.2f - a) * 16.f);
                y += .085f * env * (sinf(a * 3180) + .35f * sinf(a * 6360));
                break;
            }
            case HORN_TRUCK: {
                // Air horns on a van: deep, slow and loud.
                float env = limit(a * 30.f) * limit((.46f - a) * 7.f);
                y += .145f * env * (sinf(a * 342) + .9f * sinf(a * 431) + .3f * sinf(a * 862));
                break;
            }
            case SPLASH:
                y += .24f * (filtered + .45f * hiss) * expf(-a * 6);
                break;
            case SHOT:
                // Pistol crack: a short bright burst with a low thump under it.
                y += (.57f * hiss + .33f * filtered) * expf(-58 * a);
                y += .22f * sinf(310 * a / (1 + 24 * a)) * expf(-17 * a);
                break;
            }
        }
        gain += .002f * (level - gain);
        pcm[2 * i] = pcm[2 * i + 1] = int16_t(limit(y * gain, -1.f, 1.f) * 21800);
        clock = (clock + 1) % (7200 * 32);
    }
}
