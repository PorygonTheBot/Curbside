#include "tests/smoke_test.h"

#include <chrono>

#include "core/math.h"
#include "game/game.h"
#include "game/records.h"
#include "game/stops.h"
#include "game/street.h"
#include "platform/gl.h"
#include "platform/input.h"
#include "ui/ui.h"
#include "vehicles/softbody.h"
#include "world/metro.h"

int smoke(WindowGL& app) {
    Game g;
    g.spot = stopCount - 2;
    Input in;
    int samples = 0;
    bool replayOK = false, walkOK = false, boardOK = false, chaseOK = false;
    bool fightOK = false, impactOK = false;
    bool ragdollOK = false, doorOK = false, officerOK = false;
    bool wheelieOK = false, stoppieOK = false, motoSpillOK = false, highwayOK = false;
    bool panelOK = false, cityOK = false, skyOK = false;
    constexpr int frames = 900;
    auto start = std::chrono::steady_clock::now();
    for (int frame = 0; frame < frames; frame++) {
        // Drive the platform event loop too: a window API that the OS dropped
        // (or a broken pump) must fail this check, not the first launch.
        app.pump(in);
        if (frame == 5 || frame == 10) in.tap[RIGHT] = true;
        if (frame == 15) in.tap[ENTER] = true;
        if (frame >= 16 && frame < 180) in.held[W] = true;
        if (frame == 70) in.tap[B] = true;
        if (frame == 142) in.tap[REPLAY] = true;
        if (frame == 180) {
            replayOK = g.mode == PLAYBACK && g.score > 1000;
            in.clear();
            g.reset(true);
            in.tap[FOOT_KEY] = true;
        }
        if (frame == 193) {
            walkOK = g.walking();
            in.tap[BOARD_KEY] = true;
        }
        if (frame == 202) {
            boardOK = g.onBoard();
            g.report(1);
            g.report(1);
            in.tap[GRAB] = true;
        }
        if (frame == 230) {
            chaseOK = g.driving() && g.heat > 0;
            in.held[REAR] = true;
        }
        if (frame == 250) in.held[W] = true;
        if (frame == 266) in.held[REAR] = false;
        if (frame == 288) {
            g.reset(true);
            in.clear();
            in.tap[FOOT_KEY] = true;
            in.held[PUNCH] = true;
        }
        if (frame == 323) {
            fightOK = g.notice == "KNOCKDOWN";
            g.reset(true);
            in.clear();
            g.street.parked({-17.5f, 0, 28.73f}, -X, SEDAN);
            in.tap[GRAB] = true;
            in.held[W] = true;
        }
        if (frame == 327) in.tap[ORBIT] = true;
        if (frame == 374) in.clear();
        if (frame == 390) in.tap[REPLAY] = true;
        if (frame == 445) impactOK = g.mode == PLAYBACK && g.crashView && g.displayPose().chassis.dent;
        if (frame == 459) {
            in.clear();
            g.reset(true);
            g.pose.p.x = 6.92f;
            in.held[W] = true;
        }
        if (frame == 503) {
            in.clear();
            for (auto& e : g.pose.scene)
                if (e.skeleton && g.pose.skeleton && g.pose.loose) ragdollOK = true;
        }
        if (frame == 530) {
            in.clear();
            g.reset(true);
            in.tap[FOOT_KEY] = true;
            in.held[REAR] = true;
            for (int i = 0; i < 3; ++i) g.report(1);
        }
        if (frame == 639) {
            in.clear();
            g.reset(true);
            g.report(1);
            g.report(1);
            in.tap[MOTO_KEY] = true;
            in.held[W] = true;
        }
        if (frame == 660) in.held[SPACE] = true;
        if (frame == 685) {
            wheelieOK = g.motorcycling() && g.pose.pitch > .84f;
            in.held[SPACE] = false;
        }
        if (frame == 699) {
            in.clear();
            in.held[BAR] = true;
        }
        if (frame == 725) {
            stoppieOK = g.motorcycling() && g.pose.pitch < -.7f;
            in.clear();
        }
        if (frame == 742) in.held[REAR] = true;
        if (frame >= 742 && frame < 753) {
            for (auto& e : g.pose.scene)
                if (e.kind == MOTORCOP && e.action > 1 && e.mounted) highwayOK = true;
        }
        if (frame == 753) {
            in.clear();
            in.tap[BAIL] = true;
        }
        if (frame == 770) {
            for (auto& e : g.pose.scene)
                if (g.pose.skeleton && e.kind == SPORTBIKE && e.wrecked) motoSpillOK = true;
        }
        if (frame > 530 && frame <= 639)
            for (auto& e : g.pose.scene) {
                if (e.kind == PATROL && abs(e.door) > .8f) doorOK = true;
                if (e.kind == -2 && e.run > .7f) officerOK = true;
            }

        if (frame == 774) {
            in.clear();
            g = Game{};
            in.tap[SPOTS] = true;
        }
        if (frame == 784) {
            panelOK = g.mode == DIRECTORY;
            in.tap[ENTER] = true;
        }
        if (frame == 798) {
            in.tap[MOTO_KEY] = true;
            in.held[W] = true;
        }
        if (frame == 819) in.held[SPACE] = true;
        if (frame == 841) {
            cityOK = midtown(g.pose.p) && g.motorcycling() && g.pose.pitch > .69f && g.pose.scene.size() > 35;
            in.clear();
            in.tap[SKYLINE_KEY] = true;
        }
        if (frame == 851) {
            skyOK = g.mode == SKYLINE;
            in.clear();
        }
        if (frame >= 860 && frame % 5 == 0) {
            g.relocate((frame - 860) / 5 + 1, true);
            in.held[LOOK_UP] = true;
        }

        for (int j = 0; j < 4; j++) {
            g.update(in);
            in.consume();
        }
        renderFrame(g, app, in);
        if (frame % 9 == 0) {
            unsigned char rgb[4] = {};
            glReadPixels(app.width / 2, app.height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgb);
            if (rgb[0] + rgb[1] + rgb[2] > 0) samples++;
        }
        GLenum err = glGetError();
        if (err != GL_NO_ERROR) {
            fprintf(stderr, "OpenGL error 0x%x on frame %d\n", err, frame);
            return 1;
        }
    }
    // Ambulance crew on screen: rear doors open, two medics and a stretcher.
    bool emsOK = false;
    {
        g = Game{};
        g.spot = stopCount - 2;
        g.relocate(g.spot, true);
        g.mode = RIDE;
        in.clear();
        g.street.footpath({0, 0, 16}, {-1, 0, 16}, 1);
        int casualty = (int)g.street.people.size() - 1;
        g.street.people[casualty].p = {0, 0, 16};
        Street::knockDown(g.street.people[casualty], X * 3.f, true);
        for (int i = 0; i < 120 * 120; i++) {
            g.update(in);
            in.consume();
            bool crew = false;
            for (auto& m : g.street.ems.unit) crew |= m.phase == Street::Ems::LOADING && m.crewOut;
            if (!crew) continue;
            // Face the scene from the square while the crew is out.
            V look = (g.street.people[casualty].p - g.pose.p).flat();
            if (len(look) > 1) g.pose.yaw = g.cameraYaw = heading(look);
            renderFrame(g, app, in);
            int medics = 0, stretchers = 0;
            bool doors = false;
            for (auto& e : g.pose.scene) {
                medics += e.kind == -3;
                stretchers += e.kind == -4;
                doors |= e.kind == AMBULANCE && e.door > .5f && e.action > 1;
            }
            emsOK = medics == 2 && stretchers == 1 && doors;
            if (emsOK) break;
        }
        if (glGetError() != GL_NO_ERROR) emsOK = false;
    }
    glFinish();
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    bool ok = emsOK && replayOK && walkOK && boardOK && chaseOK && fightOK && impactOK && ragdollOK && doorOK &&
              officerOK && wheelieOK && stoppieOK && motoSpillOK && highwayOK && cityOK && panelOK && skyOK &&
              samples == frames / 9;
    printf("Rendered %d frames in %.2fs, %d/%d samples. Replay, movement, crashes, combat, ragdolls and foot "
           "pursuit, motorcycle stunts, highway patrol, ambulance crew, directory and Midtown %s\n",
           frames, sec, samples, frames / 9, ok ? "passed" : "failed");
    return ok ? 0 : 1;
}
