#pragma once

// OpenGL programs, render targets and the frame renderer.

#include "core/math.h"
#include "game/pose.h"
#include "platform/gl.h"

extern GLuint inUse;

inline GLint loc(const char* k) {
    return glGetUniformLocation(inUse, k);
}

inline void uniform(const char* k, const Mat& m) {
    glUniformMatrix4fv(loc(k), 1, GL_FALSE, m.a);
}

inline void uniform(const char* k, V v) {
    glUniform3f(loc(k), v.x, v.y, v.z);
}

inline void uniform(const char* k, float x) {
    glUniform1f(loc(k), x);
}

struct Target {
    GLuint fbo = 0, tex = 0, depth = 0;
    int w = 0, h = 0, samples = 0;
    void init(int width, int height, bool shadowMap = false, int aa = 0);
    void begin();
};

struct Renderer {
    GLuint world = 0, shadow = 0, post = 0, sky = 0, ui = 0, noise = 0, blank = 0;
    Target sunlight, local, scene, resolved, mirror;
    Mat sunVP, localVP, reflectVP;
    V sun = unit({-.57f, .91f, .46f});
    int aa = 4;
    bool offscreen = false;
    V shadeCenter{1000, 0, 0};
    void init();
    void triangle() {
        glBindVertexArray(blank);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    void render(Camera cam, const Pose& pose, int w, int h, float shift, float blur, bool menu, bool paused);
    void hud(float w, float h);
};

extern Renderer renderer;
