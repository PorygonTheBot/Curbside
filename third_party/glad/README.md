# glad (vendored)

OpenGL 3.3 function loader used by the Windows build only (opengl32.dll exports
OpenGL 1.1; everything newer is loaded at runtime). Linux links Mesa directly.

Generated with glad 2.0.8 (MIT / Apache-2.0 for the Khronos headers):

    pip install glad2
    glad --api 'gl:compatibility=3.3' --extensions '' --out-path . c --header-only

`src/platform/gl_loader.cpp` defines `GLAD_GL_IMPLEMENTATION`.
