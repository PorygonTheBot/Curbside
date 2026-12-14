// Windows: Win32 window and WGL context.
#ifdef _WIN32

#include "platform/window.h"

#include <cstdio>
#include <cstdlib>

#include "platform/gl.h"
#include "platform/win32.h"

#include <mmsystem.h>
#include <windowsx.h>

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")

namespace {

constexpr wchar_t className[] = L"CurbsideWindow";
constexpr int minClientWidth = 640, minClientHeight = 400;

// WGL_ARB_create_context and WGL_EXT_swap_control, looked up at runtime.
constexpr int WGL_CONTEXT_MAJOR_VERSION_ARB = 0x2091, WGL_CONTEXT_MINOR_VERSION_ARB = 0x2092,
              WGL_CONTEXT_PROFILE_MASK_ARB = 0x9126, WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB = 2;
using CreateContextAttribs = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
using SwapInterval = BOOL(WINAPI*)(int);

// Window placement saved while borderless fullscreen is active.
WINDOWPLACEMENT windowed = {sizeof(WINDOWPLACEMENT)};

[[noreturn]] void fail(const char* message) {
    std::fprintf(stderr, "%s\n", message);
    MessageBoxA(nullptr, message, "Curbside", MB_OK | MB_ICONERROR);
    std::exit(1);
}

// Render at native resolution instead of being bitmap-scaled on high-DPI
// displays. Per-monitor v2 needs Windows 10 1703; older systems fall back.
void dpiAware() {
    using SetContext = BOOL(WINAPI*)(HANDLE);
    auto set = reinterpret_cast<SetContext>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext")));
    if (set && set(reinterpret_cast<HANDLE>(-4))) return;  // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    SetProcessDPIAware();
}

DWORD styleOf(HWND w) { return DWORD(GetWindowLongPtrW(w, GWL_STYLE)); }

// Outer window size added to the client area by borders and caption.
SIZE frameExtra(HWND w) {
    RECT r = {0, 0, 0, 0};
    AdjustWindowRectEx(&r, styleOf(w), FALSE, DWORD(GetWindowLongPtrW(w, GWL_EXSTYLE)));
    return {r.right - r.left, r.bottom - r.top};
}

// Keep the client area between 5:4 and 32:9, like the X11 aspect hints.
void constrainAspect(HWND w, WPARAM edge, RECT& r) {
    SIZE extra = frameExtra(w);
    int cw = max(1, int(r.right - r.left - extra.cx)), ch = max(1, int(r.bottom - r.top - extra.cy));
    bool vertical = edge == WMSZ_TOP || edge == WMSZ_BOTTOM;
    if (vertical) {
        int lo = ch * 5 / 4, hi = ch * 32 / 9, fixed = std::clamp(cw, lo, hi);
        r.right = r.left + fixed + extra.cx;
    } else {
        int lo = cw * 9 / 32, hi = cw * 4 / 5, fixed = std::clamp(ch, lo, hi);
        if (edge == WMSZ_TOP || edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT)
            r.top = r.bottom - fixed - extra.cy;
        else
            r.bottom = r.top + fixed + extra.cy;
    }
}

LRESULT CALLBACK procedure(HWND w, UINT message, WPARAM wp, LPARAM lp) {
    auto* app = reinterpret_cast<WindowGL*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (!app) return DefWindowProcW(w, message, wp, lp);
    switch (message) {
    case WM_CLOSE:
        app->running = false;
        return 0;
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED) {
            app->mapped = false;
            app->lostSincePump = true;
        } else {
            app->mapped = IsWindowVisible(w) != FALSE;
            app->width = max(1, int(LOWORD(lp)));
            app->height = max(1, int(HIWORD(lp)));
        }
        return 0;
    case WM_SETFOCUS:
        app->focused = true;
        return 0;
    case WM_KILLFOCUS:
        app->focused = false;
        app->lostSincePump = true;
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && app->hiddenPointer) {
            SetCursor(nullptr);
            return TRUE;
        }
        break;
    case WM_GETMINMAXINFO: {
        SIZE extra = frameExtra(w);
        auto* info = reinterpret_cast<MINMAXINFO*>(lp);
        info->ptMinTrackSize = {minClientWidth + extra.cx, minClientHeight + extra.cy};
        return 0;
    }
    case WM_SIZING:
        constrainAspect(w, wp, *reinterpret_cast<RECT*>(lp));
        return TRUE;
    case WM_DPICHANGED: {
        // Moving to a monitor with a different scale: take the suggested rect.
        const RECT* r = reinterpret_cast<const RECT*>(lp);
        SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    // Windows runs a private event loop while the window is dragged, resized
    // or its system menu is open. Keep the stall watchdog fed meanwhile.
    case WM_ENTERSIZEMOVE:
    case WM_ENTERMENULOOP:
        SetTimer(w, 1, 100, nullptr);
        return 0;
    case WM_EXITSIZEMOVE:
    case WM_EXITMENULOOP:
        KillTimer(w, 1);
        return 0;
    case WM_TIMER:
        if (wp == 1 && app->heartbeat) app->heartbeat();
        return 0;
    case WM_SYSCOMMAND:
        // F10 and a lone Alt would otherwise open the (absent) menu bar and
        // freeze the game in a modal loop. Alt+F4 still closes.
        if ((wp & 0xFFF0) == SC_KEYMENU) return 0;
        break;
    case WM_ERASEBKGND:
        return TRUE;
    }
    return DefWindowProcW(w, message, wp, lp);
}

}  // namespace

void WindowGL::hidePointer(bool hide) {
    if (hide == hiddenPointer) return;
    hiddenPointer = hide;
    // Apply now if the pointer is over the client area; otherwise the next
    // WM_SETCURSOR does it.
    POINT p;
    RECT client;
    HWND w = static_cast<HWND>(hwnd);
    if (GetCursorPos(&p) && ScreenToClient(w, &p) && GetClientRect(w, &client) && PtInRect(&client, p))
        SetCursor(hide ? nullptr : LoadCursorW(nullptr, IDC_ARROW));
}

void WindowGL::init(bool hidden) {
    dpiAware();
    // 1 ms scheduler ticks so frame pacing sleeps are not rounded to 15.6 ms.
    timeBeginPeriod(1);
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc = {sizeof wc};
    wc.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = procedure;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.lpszClassName = className;
    if (!RegisterClassExW(&wc)) fail("Cannot register the Curbside window class.");

    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int screenW = work.right - work.left, screenH = work.bottom - work.top;
    if (!hidden) {
        width = min(width, screenW * 9 / 10);
        height = min(width * 9 / 16, screenH * 87 / 100);
        width = height * 16 / 9;
    }
    DWORD style = WS_OVERLAPPEDWINDOW;
    RECT r = {0, 0, width, height};
    AdjustWindowRectEx(&r, style, FALSE, 0);
    int outerW = r.right - r.left, outerH = r.bottom - r.top;
    HWND w = CreateWindowExW(0, className, L"CURBSIDE  /  Hudson Run 1999", style,
                             work.left + (screenW - outerW) / 2, work.top + max(0, (screenH - outerH) / 2), outerW,
                             outerH, nullptr, nullptr, instance, nullptr);
    if (!w) fail("Cannot create the Curbside window.");
    hwnd = w;
    SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    HDC dc = GetDC(w);
    hdc = dc;

    PIXELFORMATDESCRIPTOR pfd = {sizeof pfd, 1};
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 24;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    pfd.iLayerType = PFD_MAIN_PLANE;
    int format = ChoosePixelFormat(dc, &pfd);
    if (!format || !SetPixelFormat(dc, format, &pfd)) fail("No OpenGL pixel format is available.");

    // A legacy context is needed to look up wglCreateContextAttribsARB; then
    // ask for an explicit 3.3 compatibility context where the driver can.
    HGLRC legacy = wglCreateContext(dc);
    if (!legacy || !wglMakeCurrent(dc, legacy)) fail("Cannot create an OpenGL context.");
    HGLRC context = legacy;
    auto create = reinterpret_cast<CreateContextAttribs>(
        reinterpret_cast<void*>(wglGetProcAddress("wglCreateContextAttribsARB")));
    if (create) {
        const int attributes[] = {WGL_CONTEXT_MAJOR_VERSION_ARB,
                                  3,
                                  WGL_CONTEXT_MINOR_VERSION_ARB,
                                  3,
                                  WGL_CONTEXT_PROFILE_MASK_ARB,
                                  WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB,
                                  0};
        if (HGLRC modern = create(dc, nullptr, attributes)) {
            wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(legacy);
            context = modern;
            if (!wglMakeCurrent(dc, context)) fail("Cannot activate the OpenGL context.");
        }
    }
    ctx = context;
    if (loadGL() < 33) fail("Curbside needs OpenGL 3.3. Update the graphics driver and try again.");

    if (!hidden) {
        auto vsync = reinterpret_cast<SwapInterval>(
            reinterpret_cast<void*>(wglGetProcAddress("wglSwapIntervalEXT")));
        if (vsync) vsync(1);
        ShowWindow(w, SW_SHOWNORMAL);
        SetForegroundWindow(w);
        UpdateWindow(w);
        mapped = true;
    }
}

void WindowGL::fullscreen() {
    // Borderless fullscreen on the window's current monitor; toggles back to
    // the saved placement.
    HWND w = static_cast<HWND>(hwnd);
    DWORD style = styleOf(w);
    if (style & WS_OVERLAPPEDWINDOW) {
        MONITORINFO monitor = {sizeof monitor};
        if (GetWindowPlacement(w, &windowed) &&
            GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTOPRIMARY), &monitor)) {
            SetWindowLongPtrW(w, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            const RECT& m = monitor.rcMonitor;
            SetWindowPos(w, HWND_TOP, m.left, m.top, m.right - m.left, m.bottom - m.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        }
    } else {
        SetWindowLongPtrW(w, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(w, &windowed);
        SetWindowPos(w, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
}

void WindowGL::pump(Input& in) {
    focusLost = false;
    MSG m;
    // A stream of mouse messages must not indefinitely delay a frame.
    for (int count = 1024; count > 0 && running && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE); --count) {
        switch (m.message) {
        case WM_QUIT:
            running = false;
            break;
        case WM_MOUSEMOVE:
            in.mx = GET_X_LPARAM(m.lParam);
            in.my = GET_Y_LPARAM(m.lParam);
            break;
        case WM_LBUTTONDOWN:
            in.tap[CLICK] = true;
            in.mx = GET_X_LPARAM(m.lParam);
            in.my = GET_Y_LPARAM(m.lParam);
            break;
        case WM_CHAR:
            // Text entry (LAN menu): TranslateMessage turns key presses into
            // WM_CHAR with the real character, bound to a game key or not.
            if (m.wParam >= 32 && m.wParam < 127 && in.typed.size() < 32) in.typed += char(m.wParam);
            break;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYUP: {
            bool press = m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN;
            if (press && m.wParam == VK_F10) {
                running = false;
                break;
            }
            int k = lookup(KeySym(m.wParam));
            if (k < 0) break;
            if (press && !in.held[k]) {
                in.tap[k] = true;
                if (k == FULL && std::chrono::steady_clock::now() >= nextFullscreen) {
                    nextFullscreen = std::chrono::steady_clock::now() + std::chrono::milliseconds(350);
                    fullscreen();
                }
            }
            in.held[k] = press;
            break;
        }
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    // Focus loss and minimizing arrive as sent messages, possibly between
    // pumps; key-up events for held keys are never delivered after that.
    if (lostSincePump) {
        lostSincePump = false;
        focusLost = true;
        in.clear();
    }
}

void WindowGL::swap() { SwapBuffers(static_cast<HDC>(hdc)); }

WindowGL::~WindowGL() {
    HWND w = static_cast<HWND>(hwnd);
    if (ctx) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(static_cast<HGLRC>(ctx));
    }
    if (w) {
        SetWindowLongPtrW(w, GWLP_USERDATA, 0);
        if (hdc) ReleaseDC(w, static_cast<HDC>(hdc));
        DestroyWindow(w);
        UnregisterClassW(className, GetModuleHandleW(nullptr));
        timeEndPeriod(1);
    }
}

#endif
