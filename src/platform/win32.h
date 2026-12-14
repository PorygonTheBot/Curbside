#pragma once

// <windows.h> with the macro fallout trimmed. Include only in .cpp files that
// talk to Win32 directly: it still defines names such as near, far and PURE.
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
