#pragma once

// Xlib + GLX. Include only where the window system is needed: Xlib defines
// macros such as None, Bool and True that leak into every includer.
#include "platform/gl.h"

#include <GL/glx.h>
#include <X11/XKBlib.h>
#include <X11/keysym.h>
