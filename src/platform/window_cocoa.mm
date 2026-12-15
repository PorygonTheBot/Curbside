// macOS: Cocoa window and NSOpenGL core-profile context.
#ifdef __APPLE__

#include "platform/window.h"

#include <cstdio>
#include <cstdlib>

#include <unistd.h>

#include <ApplicationServices/ApplicationServices.h>
#include <Cocoa/Cocoa.h>

#include "platform/gl.h"

namespace {

// A modal panel waits for a click that no automated run can give it, so show
// one only when nothing else can carry the message: a Finder launch, where
// stderr goes nowhere. Anything started from a terminal reads stderr instead.
bool wantsDialog() {
    if (getenv("CURBSIDE_NO_DIALOG")) return false;
    return !isatty(STDERR_FILENO);
}

[[noreturn]] void fail(const char* message) {
    std::fprintf(stderr, "%s\n", message);
    if (wantsDialog()) NSRunAlertPanel(@"Curbside", [NSString stringWithUTF8String:message], @"OK", nil, nil);
    std::exit(1);
}
}  // namespace

// The render view only needs to accept key events; pump() drains the event
// queue itself, the same shape as the X11 and Win32 backends.
@interface GameView : NSOpenGLView
@end

@implementation GameView
- (BOOL)acceptsFirstResponder {
    return YES;
}
@end

// Keeps the client area between 5:4 and 32:9, like the X11 size hints.
@interface GameDelegate : NSObject <NSWindowDelegate> {
    WindowGL* app;
}

- (void)setApp:(WindowGL*)value;
@end

@implementation GameDelegate

- (void)setApp:(WindowGL*)value {
    app = value;
}

- (NSSize)windowWillResize:(NSWindow*)sender toSize:(NSSize)frameSize {
    // frameSize is the outer size in points; the title bar adds a roughly
    // constant strip, so clamp on the content size instead.
    NSRect content = [sender contentRectForFrameRect:NSMakeRect(0, 0, frameSize.width, frameSize.height)];
    CGFloat w = content.size.width, h = content.size.height;
    if (h > 0 && w / h > 32.0 / 9.0)
        h = w * 9.0 / 32.0;
    else if (h > 0 && w / h < 5.0 / 4.0)
        w = h * 5.0 / 4.0;
    w = fmax(w, 640);
    h = fmax(h, 400);
    NSRect outer = [sender frameRectForContentRect:NSMakeRect(0, 0, w, h)];
    return outer.size;
}

- (BOOL)windowShouldClose:(id)sender {
    if (app) app->running = false;
    return NO;
}

@end

namespace {
// Window placement saved while borderless fullscreen is active.
NSRect windowedFrame;
NSUInteger windowedStyle = 0;
bool windowedSaved = false;

}  // namespace

void WindowGL::hidePointer(bool hide) {
    if (hide == hiddenPointer) return;
    hiddenPointer = hide;
    if (hide)
        [NSCursor hide];
    else
        [NSCursor unhide];
}

void WindowGL::init(bool hidden) {
    @autoreleasepool {
        // Launched from a terminal (CurbsideCLI) the process has no app
        // identity; promote it so the window can take focus and key events.
        ProcessSerialNumber psn = {0, kCurrentProcess};
        TransformProcessType(&psn, kProcessTransformToForegroundApplication);
        SetFrontProcess(&psn);

        NSApplication* app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];

        // A minimal menu so Cmd+Q and hiding work outside a bundle too. The
        // game window handles Cmd+Q and F10 itself during pump().
        NSMenu* menubar = [[NSMenu alloc] init];
        NSMenuItem* appItem = [[NSMenuItem alloc] init];
        [menubar addItem:appItem];
        NSMenu* appMenu = [[NSMenu alloc] init];
        NSString* quitTitle = [NSString stringWithFormat:@"Quit %@", @"Curbside"];
        NSMenuItem* quitItem = [[NSMenuItem alloc] initWithTitle:quitTitle
                                                          action:@selector(terminate:)
                                                   keyEquivalent:@"q"];
        [appMenu addItem:quitItem];
        [appItem setSubmenu:appMenu];
        [app setMainMenu:menubar];

        NSScreen* screen = [NSScreen mainScreen];
        CGFloat scale = screen ? [screen backingScaleFactor] : 1;
        if (scale < 1) scale = 1;
        if (!hidden && screen) {
            NSRect visible = [screen visibleFrame];
            width = min(width, int(visible.size.width * scale * 9 / 10));
            height = min(width * 9 / 16, int(visible.size.height * scale * 87 / 100));
            width = height * 16 / 9;
        }
        NSRect content = NSMakeRect(0, 0, width / scale, height / scale);

        NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                  NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
        NSWindow* win = [[NSWindow alloc] initWithContentRect:content
                                                    styleMask:style
                                                      backing:NSBackingStoreBuffered
                                                        defer:NO];
        if (!win) fail("Cannot create the Curbside window.");
        [win setTitle:@"CURBSIDE  /  Hudson Run 1999"];
        [win setMinSize:NSMakeSize(640, 400)];

        // The renderer uses GLSL 330 shaders, which needs an OpenGL 3.3+
        // core context; macOS offers 3.2 or 4.1 core, so ask for 4.1.
        NSOpenGLPixelFormatAttribute attrs[] = {
            NSOpenGLPFAOpenGLProfile, NSOpenGLProfileVersion4_1Core, NSOpenGLPFADepthSize, 24,
            NSOpenGLPFAStencilSize,   8,                             NSOpenGLPFADoubleBuffer,
            NSOpenGLPFAAccelerated,   0,
        };
        NSOpenGLPixelFormat* format = [[NSOpenGLPixelFormat alloc] initWithAttributes:attrs];
        if (!format) {
            // CI machines have no accelerated OpenGL at all. A check run there
            // reports "skipped" so the caller can carry on; a player needs the
            // real message.
            if (hidden) {
                std::fprintf(stderr, "No OpenGL 3.3+ core pixel format on this machine; skipping the window check.\n");
                return;
            }
            fail("No OpenGL 3.3+ core pixel format is available on this Mac.");
        }

        GameView* view = [[GameView alloc] initWithFrame:content pixelFormat:format];
        if (!view) fail("Cannot create the OpenGL view.");
        // Draw at native backing resolution on Retina displays, like the
        // other backends keep the client area at monitor resolution.
        [view setWantsBestResolutionOpenGLSurface:YES];
        glView = view;
        nsWindow = win;
        [win setContentView:view];

        NSOpenGLContext* context = [view openGLContext];
        if (!context) fail("Cannot create an OpenGL context.");
        [context makeCurrentContext];
        glCtx = context;
        {
            const GLubyte* version = glGetString(GL_VERSION);
            int major = 0, minor = 0;
            if (!version || std::sscanf(reinterpret_cast<const char*>(version), "%d.%d", &major, &minor) != 2 ||
                major < 3 || (major == 3 && minor < 2))
                fail("Curbside needs OpenGL 3.3. Update macOS and try again.");
        }

        // A hidden window (--smoke, --launch-check) has nothing to present to,
        // and waiting for a display that never draws blocks the caller.
        GLint swapInterval = hidden ? 0 : 1;
        [context setValues:&swapInterval forParameter:NSOpenGLCPSwapInterval];

        GameDelegate* delegate = [[GameDelegate alloc] init];
        [delegate setApp:this];
        [win setDelegate:delegate];

        NSNotificationCenter* center = [NSNotificationCenter defaultCenter];
        [center addObserverForName:NSWindowDidResizeNotification
                            object:win
                             queue:nil
                        usingBlock:^(NSNotification*) {
                            NSRect backing = [view convertRectToBacking:[view bounds]];
                            width = max(1, int(backing.size.width));
                            height = max(1, int(backing.size.height));
                        }];
        [center addObserverForName:NSWindowDidBecomeKeyNotification
                            object:win
                             queue:nil
                        usingBlock:^(NSNotification*) { focused = true; }];
        [center addObserverForName:NSWindowDidResignKeyNotification
                            object:win
                             queue:nil
                        usingBlock:^(NSNotification*) {
                            focused = false;
                            lostSincePump = true;
                        }];
        [center addObserverForName:NSWindowDidMiniaturizeNotification
                            object:win
                             queue:nil
                        usingBlock:^(NSNotification*) {
                            mapped = false;
                            lostSincePump = true;
                        }];
        [center addObserverForName:NSWindowDidDeminiaturizeNotification
                            object:win
                             queue:nil
                        usingBlock:^(NSNotification*) { mapped = true; }];
        // macOS runs a modal loop while the window is live-resized. Keep the
        // stall watchdog fed meanwhile, like the Win32 timer.
        __block NSTimer* heartbeatTimer = nil;
        [center addObserverForName:NSWindowWillStartLiveResizeNotification
                            object:win
                             queue:nil
                        usingBlock:^(NSNotification*) {
                            heartbeatTimer = [NSTimer scheduledTimerWithTimeInterval:0.1
                                                                               repeats:YES
                                                                                 block:^(NSTimer*) {
                                                                                     if (heartbeat) heartbeat();
                                                                                 }];
                        }];
        [center addObserverForName:NSWindowDidEndLiveResizeNotification
                            object:win
                             queue:nil
                        usingBlock:^(NSNotification*) {
                            [heartbeatTimer invalidate];
                            heartbeatTimer = nil;
                        }];

        if (!hidden) {
            [win center];
            [win makeKeyAndOrderFront:nil];
            [win makeFirstResponder:view];
            [NSApp activateIgnoringOtherApps:YES];
            mapped = true;
            focused = true;
        }
    }
}

void WindowGL::fullscreen() {
    NSWindow* win = (NSWindow*)nsWindow;
    if (!win) return;
    if (!windowedSaved) {
        windowedFrame = [win frame];
        windowedStyle = [win styleMask];
        NSScreen* screen = [win screen] ?: [NSScreen mainScreen];
        [win setStyleMask:NSWindowStyleMaskBorderless];
        if (screen) [win setFrame:[screen frame] display:YES];
        windowedSaved = true;
    } else {
        [win setStyleMask:windowedStyle];
        [win setFrame:windowedFrame display:YES];
        windowedSaved = false;
    }
}

void WindowGL::pump(Input& in) {
    focusLost = false;
    NSWindow* win = (NSWindow*)nsWindow;
    NSView* view = (NSView*)glView;
    // A stream of motion events must not indefinitely delay a frame.
    @autoreleasepool {
        for (int count = 1024; count > 0 && running; --count) {
            // The three-argument nextEventMatchingMask:untilDate:dequeue: is
            // long deprecated and macOS 26 no longer implements it: the call
            // throws "unrecognized selector" and aborts the app on the first
            // frame. Always use the four-argument run-loop-mode form.
            NSEvent* event = [NSApp nextEventMatchingMask:NSEventMaskAny
                                                untilDate:[NSDate distantPast]
                                                   inMode:NSDefaultRunLoopMode
                                                  dequeue:YES];
            if (!event) break;
            BOOL ours = [event window] == nil || [event window] == win;
            auto setMouse = [&] {
                NSPoint p = [event locationInWindow];
                NSPoint backing = view ? [view convertPointToBacking:p] : p;
                NSRect bounds = view ? [view convertRectToBacking:[view bounds]] : NSZeroRect;
                in.mx = int(backing.x);
                in.my = int(bounds.size.height - backing.y);
            };
            switch ([event type]) {
            case NSEventTypeKeyDown:
            case NSEventTypeKeyUp: {
                if (!ours) {
                    [NSApp sendEvent:event];
                    break;
                }
                bool press = [event type] == NSEventTypeKeyDown;
                uint16_t code = [event keyCode];
                if (press && code == 79) {  // F10
                    running = false;
                    break;
                }
                if (press && ([event modifierFlags] & NSEventModifierFlagCommand) && code == 12) {
                    running = false;  // Cmd+Q
                    break;
                }
                if (press) {
                    // Text entry (LAN menu) sees every printable key, bound or not.
                    NSString* chars = [event characters];
                    for (NSUInteger i = 0; i < chars.length && in.typed.size() < 32; i++) {
                        unichar c = [chars characterAtIndex:i];
                        if (c >= 32 && c < 127) in.typed += char(c);
                    }
                }
                int k = lookup(code);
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
            case NSEventTypeFlagsChanged: {
                if (!ours) {
                    [NSApp sendEvent:event];
                    break;
                }
                uint16_t code = [event keyCode];
                if (code != 56 && code != 60) break;  // left/right Shift
                bool press = ([event modifierFlags] & NSEventModifierFlagShift) != 0;
                int k = lookup(code);
                if (k < 0) break;
                if (press && !in.held[k]) in.tap[k] = true;
                in.held[k] = press;
                break;
            }
            case NSEventTypeLeftMouseDown:
                if (!ours) {
                    [NSApp sendEvent:event];
                    break;
                }
                in.tap[CLICK] = true;
                setMouse();
                break;
            case NSEventTypeMouseMoved:
            case NSEventTypeLeftMouseDragged:
                if (ours) setMouse();
                break;
            default:
                [NSApp sendEvent:event];
                break;
            }
        }
    }
    // Focus loss and miniaturizing arrive as notifications, possibly between
    // pumps; key-up events for held keys are never delivered after that.
    if (lostSincePump) {
        lostSincePump = false;
        focusLost = true;
        in.clear();
    }
}

void WindowGL::swap() {
    [(NSOpenGLContext*)glCtx flushBuffer];
}

WindowGL::~WindowGL() {
    if (glCtx) {
        [NSOpenGLContext clearCurrentContext];
        glCtx = nullptr;
    }
    if (nsWindow) {
        [(NSWindow*)nsWindow setDelegate:nil];
        [(NSWindow*)nsWindow close];
        nsWindow = nullptr;
    }
    if (hiddenPointer) [NSCursor unhide];
}

#endif
