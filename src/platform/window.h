#pragma once

// Game window and OpenGL 3.3 context: X11 + GLX on Linux, Cocoa + NSOpenGL on
// macOS, Win32 + WGL on Windows. Native handles stay opaque so the platform
// headers (<windows.h>, Xlib, Cocoa) do not leak into every includer.

#include <chrono>
#include <functional>

#include "core/math.h"
#include "platform/input.h"
#if defined(__linux__) && !defined(__APPLE__)
#include "platform/x11.h"
#endif

struct WindowGL {
#ifdef _WIN32
    void* hwnd = nullptr;  // HWND
    void* hdc = nullptr;   // HDC
    void* ctx = nullptr;   // HGLRC
    bool lostSincePump = false;
    void swap();
#elif defined(__APPLE__)
    void* nsWindow = nullptr;  // NSWindow*
    void* glView = nullptr;    // NSOpenGLView*
    void* glCtx = nullptr;     // NSOpenGLContext*
    bool lostSincePump = false;
    void swap();
#else
    Display* dpy = nullptr;
    Window win = 0;
    GLXContext ctx = nullptr;
    Atom closeMessage = 0;
    Cursor blank = 0;
    void swap() { glXSwapBuffers(dpy, win); }
#endif
    int width = 1440, height = 810;
    bool hiddenPointer = false;
    void hidePointer(bool hide);
    bool running = true, focusLost = false, focused = true, mapped = false;
    std::chrono::steady_clock::time_point nextFullscreen{};
    // Called about ten times a second while the OS runs its own event loop
    // (Windows: dragging, resizing or the system menu), so the stall
    // watchdog can tell that apart from a hang.
    std::function<void()> heartbeat;
    void init(bool hidden);
    void fullscreen();
    void pump(Input& in);
    ~WindowGL();
};
