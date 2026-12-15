#include "platform/input.h"

#ifdef _WIN32
#include "platform/win32.h"

// Windows virtual-key codes. Letters and digits use their ASCII capitals;
// VK_SHIFT covers both shift keys and VK_RETURN includes keypad Enter.
int lookup(KeySym k) {
    switch (k) {
    case '5':
        return ARCADE_KEY;
    case VK_F8:
        return BLOOD_KEY;
    case VK_F7:
        return TIME_KEY;
    case VK_F9:
        return MULTIPLAYER_KEY;
    case VK_BACK:
        return BACKSPACE_KEY;
    case 'Y':
        return SKYLINE_KEY;
    case 'I':
        return SPOTS;
    case 'U':
        return LOOK_UP;
    case '1':
        return FOOT_KEY;
    case '2':
        return BMX_KEY;
    case '4':
        return MOTO_KEY;
    case '3':
        return BOARD_KEY;
    case VK_TAB:
        return SWAP;
    case 'G':
        return GRAB;
    case 'J':
        return PUNCH;
    case 'K':
        return KICK;
    case 'T':
        return BAIL;
    case 'L':
        return GUARD;
    case 'O':
        return ORBIT;
    case 'V':
        return REAR;
    case 'W':
        return W;
    case 'A':
        return A;
    case 'S':
        return S;
    case 'D':
        return D;
    case VK_UP:
        return UP;
    case VK_DOWN:
        return DOWN;
    case VK_LEFT:
        return LEFT;
    case VK_RIGHT:
        return RIGHT;
    case VK_SPACE:
        return SPACE;
    case 'Q':
        return Q;
    case 'E':
        return E;
    case 'F':
        return F;
    case 'B':
        return B;
    case 'X':
        return BAR;
    case 'Z':
        return REPLAY;
    case VK_SHIFT:
        return BOOST;
    case 'R':
        return RESET;
    case 'C':
        return CAM;
    case VK_RETURN:
        return ENTER;
    case VK_ESCAPE:
        return ESCAPE;
    case 'P':
        return PAUSE;
    case 'M':
        return MUTE;
    case 'N':
        return MUSIC;
    case VK_F11:
        return FULL;
    case 'H':
        return HELP;
    default:
        return -1;
    }
}

#elif defined(__APPLE__)
// macOS hardware key codes (CGKeyCode), by physical position on a US layout.
int lookup(KeySym k) {
    switch (k) {
    case 23:  // 5
        return ARCADE_KEY;
    case 100:  // F8
        return BLOOD_KEY;
    case 98:  // F7
        return TIME_KEY;
    case 101:  // F9
        return MULTIPLAYER_KEY;
    case 51:  // Delete/backspace
        return BACKSPACE_KEY;
    case 16:  // Y
        return SKYLINE_KEY;
    case 34:  // I
        return SPOTS;
    case 32:  // U
        return LOOK_UP;
    case 18:  // 1
        return FOOT_KEY;
    case 19:  // 2
        return BMX_KEY;
    case 21:  // 4
        return MOTO_KEY;
    case 20:  // 3
        return BOARD_KEY;
    case 48:  // Tab
        return SWAP;
    case 5:  // G (43 is Comma, which stays unmapped)
        return GRAB;
    case 38:  // J
        return PUNCH;
    case 40:  // K
        return KICK;
    case 17:  // T
        return BAIL;
    case 37:  // L
        return GUARD;
    case 31:  // O
        return ORBIT;
    case 9:  // V
        return REAR;
    case 13:  // W
        return W;
    case 0:  // A
        return A;
    case 1:  // S
        return S;
    case 2:  // D
        return D;
    case 126:  // Up
        return UP;
    case 125:  // Down
        return DOWN;
    case 123:  // Left
        return LEFT;
    case 124:  // Right
        return RIGHT;
    case 49:  // Space
        return SPACE;
    case 12:  // Q
        return Q;
    case 14:  // E
        return E;
    case 3:  // F
        return F;
    case 11:  // B
        return B;
    case 7:  // X
        return BAR;
    case 6:  // Z
        return REPLAY;
    case 56:  // Left Shift
    case 60:  // Right Shift
        return BOOST;
    case 15:  // R
        return RESET;
    case 8:  // C
        return CAM;
    case 36:  // Return
    case 76:  // Keypad Enter
        return ENTER;
    case 53:  // Escape
        return ESCAPE;
    case 35:  // P
        return PAUSE;
    case 46:  // M
        return MUTE;
    case 45:  // N
        return MUSIC;
    case 103:  // F11
        return FULL;
    case 4:  // H
        return HELP;
    default:
        return -1;
    }
}

#else

int lookup(KeySym k) {
    switch (k) {
    case XK_5:
        return ARCADE_KEY;
    case XK_F8:
        return BLOOD_KEY;
    case XK_F7:
        return TIME_KEY;
    case XK_F9:
        return MULTIPLAYER_KEY;
    case XK_BackSpace:
        return BACKSPACE_KEY;
    case XK_y:
        return SKYLINE_KEY;
    case XK_i:
        return SPOTS;
    case XK_u:
        return LOOK_UP;
    case XK_1:
        return FOOT_KEY;
    case XK_2:
        return BMX_KEY;
    case XK_4:
        return MOTO_KEY;
    case XK_3:
        return BOARD_KEY;
    case XK_Tab:
        return SWAP;
    case XK_g:
        return GRAB;
    case XK_j:
        return PUNCH;
    case XK_k:
        return KICK;
    case XK_t:
        return BAIL;
    case XK_l:
        return GUARD;
    case XK_o:
        return ORBIT;
    case XK_v:
        return REAR;
    case XK_w:
        return W;
    case XK_a:
        return A;
    case XK_s:
        return S;
    case XK_d:
        return D;
    case XK_Up:
        return UP;
    case XK_Down:
        return DOWN;
    case XK_Left:
        return LEFT;
    case XK_Right:
        return RIGHT;
    case XK_space:
        return SPACE;
    case XK_q:
        return Q;
    case XK_e:
        return E;
    case XK_f:
        return F;
    case XK_b:
        return B;
    case XK_x:
        return BAR;
    case XK_z:
        return REPLAY;
    case XK_Shift_L:
    case XK_Shift_R:
        return BOOST;
    case XK_r:
        return RESET;
    case XK_c:
        return CAM;
    case XK_Return:
    case XK_KP_Enter:
        return ENTER;
    case XK_Escape:
        return ESCAPE;
    case XK_p:
        return PAUSE;
    case XK_m:
        return MUTE;
    case XK_n:
        return MUSIC;
    case XK_F11:
        return FULL;
    case XK_h:
        return HELP;
    default:
        return -1;
    }
}

#endif
