#pragma once

// X11 window and GLX context.

#include <chrono>

#include "core/math.h"
#include "platform/input.h"
#include "platform/x11.h"

struct WindowGL {
    Display* dpy = nullptr;
    Window win = 0;
    GLXContext ctx = nullptr;
    int width = 1440, height = 810;
    Atom closeMessage = 0;
    Cursor blank = 0;
    bool hiddenPointer = false;
    void hidePointer(bool hide);
    bool running = true, focusLost = false, focused = true, mapped = false;
    std::chrono::steady_clock::time_point nextFullscreen{};
    void init(bool hidden);
    void fullscreen();
    void pump(Input& in);
    void swap() { glXSwapBuffers(dpy, win); }
    ~WindowGL();
};
