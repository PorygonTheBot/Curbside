#pragma once

// Fixed-step clock, stall watchdog and GPU frame queue.

#include <atomic>
#include <thread>

#include "core/math.h"
#include "platform/gl.h"

// Retain a fractional tick, but never let one long frame turn into a stream
// of catch-up work. Physics still uses the same 120 Hz step.
struct FrameClock {
    static constexpr int maxSteps = 4;
    double remainder = step;
    int advance(double elapsed);
};

// A stalled driver or event call can stop the main thread before it can
// process Quit. This thread uses no window-system, GL, game or audio locks.
struct FrameGuard {
    enum Stage { Startup, InputPoll, Simulation, Draw, Present, GpuWait, Minimized, Shutdown };
    std::atomic<Stage> stage{Startup};
    std::atomic<uint64_t> frames{0};
    std::atomic<bool> done{false};
    std::thread worker;
    static constexpr long memoryLimitKB = 3L * 1024 * 1024;
    void watch();
    void start() { worker = std::thread([this] { watch(); }); }
    ~FrameGuard() {
        done = true;
        if (worker.joinable()) worker.join();
    }
};

// Peak resident memory in KiB, normalised per platform: getrusage reports
// bytes on macOS and KiB on Linux, GetProcessMemoryInfo reports bytes on
// Windows. The regression check asserts this stays in a sane range.
long peakMemoryKiB();

// Permit at most two outstanding frames. Wait in short intervals so the
// window can still process close requests when the GPU falls behind.
struct FrameQueue {
    GLsync pending[2]{};
    unsigned index = 0;
    GLenum ready();
    bool submit();
    ~FrameQueue() {
        for (auto fence : pending)
            if (fence) glDeleteSync(fence);
    }
};
