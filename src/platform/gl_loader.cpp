// Windows only: OpenGL 3.3 loader (glad) backed by WGL.
#ifdef _WIN32

#define GLAD_GL_IMPLEMENTATION
#include "platform/gl.h"
#include "platform/win32.h"

namespace {
GLADapiproc resolve(const char* name) {
    PROC p = wglGetProcAddress(name);
    // Drivers return null or small sentinels for the OpenGL 1.1 exports.
    auto value = reinterpret_cast<intptr_t>(p);
    if (value >= -1 && value <= 3) {
        static HMODULE system = LoadLibraryW(L"opengl32.dll");
        p = system ? GetProcAddress(system, name) : nullptr;
    }
    return reinterpret_cast<GLADapiproc>(p);
}
}  // namespace

int loadGL() {
    int version = gladLoadGL(resolve);
    return GLAD_VERSION_MAJOR(version) * 10 + GLAD_VERSION_MINOR(version);
}

#endif
