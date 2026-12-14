// Linux: X11 window and GLX context.
#if defined(__linux__) && !defined(__APPLE__)

#include "platform/window.h"

#include <chrono>
#include <cstdlib>
#include <cstring>

#include "platform/gl.h"

void WindowGL::hidePointer(bool hide) {
    if (hide == hiddenPointer) return;
    if (hide)
        XDefineCursor(dpy, win, blank);
    else
        XUndefineCursor(dpy, win);
    hiddenPointer = hide;
}

void WindowGL::init(bool hidden) {
    dpy = XOpenDisplay(nullptr);
    if (!dpy) {
        fprintf(stderr, "Open Curbside from a graphical desktop (DISPLAY required).\n");
        exit(1);
    }
    int screen = DefaultScreen(dpy);
    int attr[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_RED_SIZE, 8,   GLX_GREEN_SIZE, 8, GLX_BLUE_SIZE,
                  8,        GLX_DEPTH_SIZE,   24,           None};
    XVisualInfo* visual = glXChooseVisual(dpy, screen, attr);
    if (!visual) {
        fprintf(stderr, "A GLX display with OpenGL 3.3 is required.\n");
        exit(1);
    }
    if (!hidden) {
        width = min(width, DisplayWidth(dpy, screen) * 9 / 10);
        height = min(width * 9 / 16, DisplayHeight(dpy, screen) * 87 / 100);
        width = height * 16 / 9;
    }
    auto root = RootWindow(dpy, screen);
    XSetWindowAttributes a = {};
    a.colormap = XCreateColormap(dpy, root, visual->visual, AllocNone);
    a.event_mask = KeyPressMask | KeyReleaseMask | StructureNotifyMask | FocusChangeMask | ButtonPressMask |
                   PointerMotionMask | ExposureMask;
    win = XCreateWindow(dpy, root, (DisplayWidth(dpy, screen) - width) / 2,
                        (DisplayHeight(dpy, screen) - height) / 2, width, height, 0, visual->depth,
                        InputOutput, visual->visual, CWColormap | CWEventMask, &a);
    XColor empty = {};
    Pixmap mask = XCreateBitmapFromData(dpy, win, "", 1, 1);
    blank = XCreatePixmapCursor(dpy, mask, mask, &empty, &empty, 0, 0);
    XFreePixmap(dpy, mask);
    XStoreName(dpy, win, "CURBSIDE  /  Hudson Run 1999");
    closeMessage = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(dpy, win, &closeMessage, 1);
    XSizeHints hints = {};
    hints.flags = PMinSize | PAspect;
    hints.min_aspect = {5, 4};
    hints.max_aspect = {32, 9};
    hints.min_width = 640;
    hints.min_height = 400;
    XSetWMNormalHints(dpy, win, &hints);
    Bool supported;
    XkbSetDetectableAutoRepeat(dpy, True, &supported);
    ctx = glXCreateContext(dpy, visual, nullptr, True);
    XFree(visual);
    if (!hidden) XMapWindow(dpy, win);
    if (!ctx || !glXMakeCurrent(dpy, win, ctx)) {
        fprintf(stderr, "Cannot create GL context.\n");
        exit(1);
    }
    if (!hidden) {
        auto vsync = (PFNGLXSWAPINTERVALEXTPROC)glXGetProcAddress((const GLubyte*)"glXSwapIntervalEXT");
        if (vsync && strstr(glXQueryExtensionsString(dpy, screen), "GLX_EXT_swap_control")) vsync(dpy, win, 1);
    }
}

void WindowGL::fullscreen() {
    XEvent e = {};
    e.type = ClientMessage;
    e.xclient.window = win;
    e.xclient.message_type = XInternAtom(dpy, "_NET_WM_STATE", False);
    e.xclient.format = 32;
    e.xclient.data.l[0] = 2;
    e.xclient.data.l[1] = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);
    XSendEvent(dpy, DefaultRootWindow(dpy), False, SubstructureRedirectMask | SubstructureNotifyMask, &e);
}

void WindowGL::pump(Input& in) {
    focusLost = false;
    // A stream of motion events must not indefinitely delay a frame.
    for (int count = min(XPending(dpy), 1024); count > 0 && running; --count) {
        XEvent e;
        XNextEvent(dpy, &e);
        switch (e.type) {
        case ClientMessage:
            if ((Atom)e.xclient.data.l[0] == closeMessage) running = false;
            break;
        case MapNotify:
            mapped = true;
            break;
        case UnmapNotify:
            mapped = false;
            focusLost = true;
            in.clear();
            break;
        case ConfigureNotify:
            width = max(1, e.xconfigure.width);
            height = max(1, e.xconfigure.height);
            break;
        case FocusOut:
            focusLost = true;
            focused = false;
            in.clear();
            break;
        case FocusIn:
            focused = true;
            break;
        case MotionNotify:
            in.mx = e.xmotion.x;
            in.my = e.xmotion.y;
            break;
        case ButtonPress:
            if (e.xbutton.button == 1) {
                in.tap[CLICK] = true;
                in.mx = e.xbutton.x;
                in.my = e.xbutton.y;
            }
            break;
        case KeyPress:
        case KeyRelease: {
            KeySym sym = XLookupKeysym(&e.xkey, 0);
            if (e.type == KeyPress && sym == XK_F10) {
                running = false;
                break;
            }
            if (e.type == KeyPress) {
                // Text entry (LAN menu) sees every printable key, bound or not.
                KeySym typedSym = 0;
                char buf[32] = {};
                int n = XLookupString(&e.xkey, buf, sizeof(buf), &typedSym, nullptr);
                if (n > 0 && buf[0] >= 32 && buf[0] < 127 && in.typed.size() < 32) in.typed += buf[0];
            }
            int k = lookup(sym);
            if (k < 0) break;
            if (e.type == KeyPress && !in.held[k]) {
                in.tap[k] = true;
                if (k == FULL && std::chrono::steady_clock::now() >= nextFullscreen) {
                    nextFullscreen = std::chrono::steady_clock::now() + std::chrono::milliseconds(350);
                    fullscreen();
                }
            }
            in.held[k] = e.type == KeyPress;
            break;
        }
        }
    }
}

WindowGL::~WindowGL() {
    if (ctx) {
        glXMakeCurrent(dpy, None, nullptr);
        glXDestroyContext(dpy, ctx);
        XFreeCursor(dpy, blank);
        XDestroyWindow(dpy, win);
        XCloseDisplay(dpy);
    }
}

#endif
