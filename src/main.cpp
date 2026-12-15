// CURBSIDE   /   HUDSON RUN     |     New York and Jersey City, 1999
// Open-world freestyle game. Linux and Windows, C++17, OpenGL 3.3.
// Build, run and controls: see README.md.
//
//   ./Curbside               play
//   ./Curbside --test        headless simulation checks
//   ./Curbside --smoke       GPU integration check (needs a display)
//   ./Curbside --launch-check  window plus event loop, thirty frames (needs a display)
//   ./Curbside --host [--name NAME]          start riding and host a LAN game
//   ./Curbside --join ADDRESS [--name NAME]  join a LAN game (a.b.c.d[:port])
//   ./Curbside --lan-peer host|join ADDRESS|find [seconds]   headless LAN check

#include <chrono>
#include <cstdlib>
#include <thread>

#include "app/frame_pacing.h"
#include "audio/audio.h"
#include "game/game.h"
#include "game/pose.h"
#include "game/records.h"
#include "net/net.h"
#include "platform/gl.h"
#include "platform/input.h"
#include "platform/window.h"
#include "render/renderer.h"
#include "tests/net_test.h"
#include "tests/self_test.h"
#include "tests/smoke_test.h"
#include "ui/ui.h"
#include "vehicles/softbody.h"
#include "world/world.h"

namespace {
// A few frames of the real window and platform event loop. Enough to prove the
// app can launch on this OS at all - window, GL context, first event pump -
// without the cost of a full gameplay render pass, so CI can run it per push.
int launchCheck(WindowGL& app) {
#if defined(__APPLE__)
    if (!app.glCtx) return 0;  // no OpenGL here (a CI runner); init said so
#endif
    Game game;
    Input keys;
    constexpr int frames = 30;
    int drawn = 0;
    while (app.running && drawn < frames) {
        app.pump(keys);
        if (!app.running) break;
        // The event pump is what matters. macOS hidden windows present with a
        // zero swap interval, so exercising swap there catches missing
        // AppKit selectors (the swapBuffers launch crash of 2.1.1) without
        // waiting on a display that a headless CI machine never draws.
        renderFrame(game, app, keys);
#if defined(__APPLE__)
        app.swap();
#endif
        ++drawn;
        printf("launch check frame %d\n", drawn);
        fflush(stdout);
    }
    if (!app.running) {
        printf("The window closed during the launch check.\n");
        return 1;
    }
    printf("Window, GL context and event pump survived %d frames.\n", drawn);
    return 0;
}
}  // namespace

int main(int argc, char** argv) {
    bool test = argc > 1 && string(argv[1]) == "--test", checkGL = argc > 1 && string(argv[1]) == "--smoke",
         launch = argc > 1 && string(argv[1]) == "--launch-check";
    if (test) {
        makeWorld();
        return checks();
    }
    if (argc > 1 && string(argv[1]) == "--lan-peer") return lanPeer(argc, argv);
#if defined(__linux__) && !defined(__APPLE__)
    // Limit the software fallback's thread pool on systems without GPU acceleration.
    setenv("LP_NUM_THREADS", "2", 0);
#endif
    FrameGuard guard;
    if (!checkGL && !launch) guard.start();
    WindowGL app;
    app.heartbeat = [&guard] { ++guard.frames; };
    app.init(checkGL || launch);
#if defined(__APPLE__)
    // No OpenGL on this machine (a CI runner): init already explained, and the
    // renderer cannot be initialised without a context.
    if (launch && !app.glCtx) return 0;
#endif
    renderer.offscreen = checkGL;
    makeWorld();
    renderer.init();
    if (launch) return launchCheck(app);
    if (checkGL) return smoke(app);
    audio.volume = 0;
    audio.start();
    Game game;
    // LAN multiplayer (issue #6) straight from the command line.
    string lanJoin;
    bool lanHost = false;
    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "--host") lanHost = true;
        else if (arg == "--join" && i + 1 < argc) lanJoin = argv[++i];
        else if (arg == "--name" && i + 1 < argc) game.mpName = net::cleanName(argv[++i]);
    }
    if (game.mpName.empty()) game.mpName = defaultPlayerName();
    if (lanHost || !lanJoin.empty()) {
        string err;
        bool ok = lanHost ? net::lan.host(game.mpName, err) : net::lan.join(lanJoin, game.mpName, err);
        if (!ok) fprintf(stderr, "LAN %s failed: %s\n", lanHost ? "host" : "join", err.c_str());
        else if (lanHost) game.relocate(game.spot, true);
        else game.mode = MULTIPLAYER;  // spawns beside the host once seated
    }
    Input keys;
    bool interacted = false;
    using Clock = std::chrono::steady_clock;
    auto previous = Clock::now();
    FrameQueue queue;
    FrameClock clock;
    ++guard.frames;
    while (app.running) {
        auto start = Clock::now();
        guard.stage = FrameGuard::InputPoll;
        app.pump(keys);
        if (app.focusLost && (game.mode == RIDE || game.mode == PLAYBACK)) game.mode = PAUSED;
        if (!app.running || (game.mode == GARAGE && keys.tap[ESCAPE]) || (game.mode == PAUSED && keys.tap[Q]))
            break;
        if (!app.mapped) {
            guard.stage = FrameGuard::Minimized;
            ++guard.frames;
            game.pumpNetwork();  // a minimized player stays in the LAN game
            previous = start;
            std::this_thread::sleep_for(std::chrono::milliseconds(80));
            continue;
        }
        guard.stage = FrameGuard::GpuWait;
        GLenum wait = queue.ready();
        if (wait == GL_WAIT_FAILED) {
            fprintf(stderr, "Graphics synchronization failed. Closing Curbside.\n");
            break;
        }
        if (wait == GL_TIMEOUT_EXPIRED) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }
        guard.stage = FrameGuard::Simulation;
        int ticks = clock.advance(std::chrono::duration<double>(start - previous).count());
        previous = start;
        ui.layout(app, keys);
        ui.mouse(keys, game);
        for (bool tap : keys.tap)
            if (tap) interacted = true;
        for (int tick = 0; tick < ticks; ++tick) {
            game.update(keys);
            keys.consume();
        }
        app.hidePointer(game.mode == RIDE || game.mode == PLAYBACK);
        Pose display = game.displayPose();
        audio.speed = limit(abs(display.speed) / 14);
        audio.grind = display.grind;
        audio.sportEngine = display.travel == MOTO ? motorPitch(display.speed)
                              : display.travel == DRIVER ? carPitch(display.speed, display.vehicleType)
                                                         : 0.f;
        audio.engineKind = display.travel == MOTO || display.travel == DRIVER ? display.vehicleType : -1;
        {
            bool hearSiren = false;
            audio.siren = game.street.sirenLevel(display.p, hearSiren);
        }
        audio.motor = display.travel == DRIVER ? .07f + abs(display.speed) / 35.f : 0;
        audio.rev = keys.up() ? 1.f : 0.f;
        // Braking squeal (#31): gated to a real slide at speed via
        // brakeLevel, so it eases in and fades before the stop instead of
        // whining through the whole braking zone. Burnout keeps its level.
        audio.skidding = display.burnout                              ? .82f
                         : display.travel == MOTO && display.braking     ? .46f * brakeLevel(display.speed)
                         : display.travel == DRIVER && display.braking ? .85f * brakeLevel(display.speed)
                                                                       : 0.f;
        audio.volume = app.focused && interacted ? (game.mode == PAUSED     ? .23f
                                                    : game.mode == PLAYBACK ? .62f
                                                                            : .87f)
                                                 : 0.f;
        guard.stage = FrameGuard::Draw;
        renderFrame(game, app, keys);
        if (!queue.submit()) {
            fprintf(stderr, "Graphics queue unavailable. Closing Curbside.\n");
            break;
        }
        guard.stage = FrameGuard::Present;
        app.swap();
        ++guard.frames;
        int maxFps = !app.focused ? 10 : game.mode == PAUSED || game.mode == GARAGE ? 30 : 60;
        std::this_thread::sleep_until(start + std::chrono::microseconds(1000000 / maxFps));
    }
    guard.stage = FrameGuard::Shutdown;
    ++guard.frames;
    net::lan.leave();  // tell the other players right away
    audio.stop();
    return 0;
}
