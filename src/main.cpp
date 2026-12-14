// CURBSIDE   /   HUDSON RUN     |     New York and Jersey City, 1999
// Open-world freestyle game. Linux and Windows, C++17, OpenGL 3.3.
// Build, run and controls: see README.md.
//
//   ./Curbside          play
//   ./Curbside --test   headless simulation checks
//   ./Curbside --smoke  GPU integration check (needs a display)

#include <chrono>
#include <cstdlib>
#include <thread>
#include <vector>

#include "app/frame_pacing.h"
#include "audio/audio.h"
#include "game/game.h"
#include "game/pose.h"
#include "game/records.h"
#include "platform/gl.h"
#include "platform/input.h"
#include "platform/window.h"
#include "render/renderer.h"
#include "tests/self_test.h"
#include "tests/smoke_test.h"
#include "ui/ui.h"
#include "vehicles/softbody.h"
#include "world/world.h"

int main(int argc, char** argv) {
    bool test = argc > 1 && string(argv[1]) == "--test", checkGL = argc > 1 && string(argv[1]) == "--smoke";
    if (argc > 5 && string(argv[1]) == "--capture") {
        // Temporary debug aid: render one frame at a pose into a PPM.
        WindowGL shot;
        shot.init(true);
        renderer.offscreen = true;
        makeWorld();
        renderer.init();
        Game view;
        Input none;
        view.relocate(2, true);
        view.pose.p = {float(atof(argv[2])), view.pose.p.y, float(atof(argv[3]))};
        view.pose.yaw = view.cameraYaw = float(atof(argv[4])) * PI / 180.f;
        view.mode = RIDE;
        for (int i = 0; i < 30; i++) view.update(none);
        if (argc > 6 && string(argv[6]) == "sky") {
            view.mode = SKYLINE;
            view.skyAngle = float(atof(argv[4])) * PI / 180.f;
            view.skyHeight = argc > 7 ? float(atof(argv[7])) : 215;
        }
        renderFrame(view, shot, none);
        std::vector<unsigned char> px(size_t(shot.width) * shot.height * 4);
        glBindFramebuffer(GL_FRAMEBUFFER, renderer.aa ? renderer.resolved.fbo : 0);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glReadPixels(0, 0, shot.width, shot.height, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        FILE* f = fopen(argv[5], "wb");
        if (f) {
            fprintf(f, "P6\n%d %d\n255\n", shot.width, shot.height);
            for (int y = shot.height - 1; y >= 0; y--)
                for (int x = 0; x < shot.width; x++) fwrite(&px[(size_t(y) * shot.width + x) * 4], 1, 3, f);
            fclose(f);
        }
        return 0;
    }
    if (test) {
        makeWorld();
        return checks();
    }
#if defined(__linux__) && !defined(__APPLE__)
    // Limit the software fallback's thread pool on systems without GPU acceleration.
    setenv("LP_NUM_THREADS", "2", 0);
#endif
    FrameGuard guard;
    if (!checkGL) guard.start();
    WindowGL app;
    app.heartbeat = [&guard] { ++guard.frames; };
    app.init(checkGL);
    renderer.offscreen = checkGL;
    makeWorld();
    renderer.init();
    if (checkGL) return smoke(app);
    audio.volume = 0;
    audio.start();
    Game game;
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
        {
            bool hearSiren = false;
            audio.siren = game.street.sirenLevel(display.p, hearSiren);
        }
        audio.motor = display.travel == DRIVER ? .07f + abs(display.speed) / 35.f : 0;
        audio.rev = keys.up() ? 1.f : 0.f;
        audio.skidding = display.travel == MOTO && display.braking     ? .46f * limit(abs(display.speed) / 15)
                         : display.travel == DRIVER && display.braking ? limit(abs(display.speed) / 14.f)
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
    audio.stop();
    return 0;
}
