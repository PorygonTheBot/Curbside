#pragma once

// OpenGL 3.3 entry points.
//   Linux:   linked directly (Mesa exports them).
//   macOS:   linked directly from the OpenGL framework (core profile).
//   Windows: opengl32.dll exports only OpenGL 1.1, so the vendored glad loader
//            (third_party/glad) resolves the rest once a context is current.
#ifdef _WIN32
#include <glad/gl.h>

// Load every OpenGL 3.3 entry point from the current context. Returns the
// context version as major * 10 + minor, or 0 on failure.
int loadGL();
#elif defined(__APPLE__)
#define GL_SILENCE_DEPRECATION 1
#include <OpenGL/gl3.h>
#else
#ifndef GL_GLEXT_PROTOTYPES
#define GL_GLEXT_PROTOTYPES 1
#endif
#include <GL/gl.h>
#include <GL/glext.h>
#endif
