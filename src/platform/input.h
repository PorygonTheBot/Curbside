#pragma once

// Keyboard and mouse state.

#include "core/math.h"

// Native key codes: an X11 KeySym on Linux, a virtual-key code on Windows,
// or a macOS hardware key code. Repeated key events are separated from the
// rising edge so a tap is reliable even at a low frame rate.
#ifdef _WIN32
using KeySym = unsigned long;
inline constexpr KeySym NATIVE_KEY_5 = '5', NATIVE_KEY_F8 = 0x77;  // VK_F8
#elif defined(__APPLE__)
using KeySym = unsigned short;
inline constexpr KeySym NATIVE_KEY_5 = 23, NATIVE_KEY_F8 = 71;  // kVK_ANSI_5, kVK_F10
#else
#include "platform/x11.h"
inline constexpr KeySym NATIVE_KEY_5 = XK_5, NATIVE_KEY_F8 = XK_F8;
#endif

enum Key {
    W,
    S,
    A,
    D,
    UP,
    DOWN,
    LEFT,
    RIGHT,
    SPACE,
    Q,
    E,
    F,
    B,
    BAR,
    REPLAY,
    BOOST,
    RESET,
    CAM,
    ENTER,
    ESCAPE,
    PAUSE,
    MUTE,
    MUSIC,
    FULL,
    HELP,
    CLICK,
    FOOT_KEY,
    BMX_KEY,
    BOARD_KEY,
    SWAP,
    GRAB,
    REAR,
    ORBIT,
    PUNCH,
    KICK,
    GUARD,
    BAIL,
    MOTO_KEY,
    SPOTS,
    LOOK_UP,
    ARCADE_KEY,
    BLOOD_KEY,
    SKYLINE_KEY,
    TIME_KEY,
    MULTIPLAYER_KEY,
    BACKSPACE_KEY,
    KEY_COUNT
};

struct Input {
    bool held[KEY_COUNT] = {}, tap[KEY_COUNT] = {};
    int mx = -1, my = -1;
    string typed;  // printable characters typed since the last tick
    bool up() const { return held[W] || held[UP]; }
    bool down() const { return held[S] || held[DOWN]; }
    int steer() const { return int(held[D] || held[RIGHT]) - int(held[A] || held[LEFT]); }
    void consume() {
        std::fill(tap, tap + KEY_COUNT, false);
        typed.clear();
    }
    void clear() {
        consume();
        std::fill(held, held + KEY_COUNT, false);
    }
};

// Map a native key code to a game key, or -1.
int lookup(KeySym k);
