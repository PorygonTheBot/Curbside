#pragma once

// CPU-side mesh building: surfaces, vertex batches and solid primitives.

#include "core/math.h"
#include "platform/gl.h"

// Immediate procedural modelling. Static batches stay on the GPU.
enum Surface {
    PAINT,
    BRICK,
    ROAD,
    STONE,
    SLAB,
    GLASS,
    STEEL,
    PLANK,
    LIT,
    POND,
    POOL,
    SHADE,
    CLOTH,
    RUBBER,
    BARK,
    LEAVES,
    ENAMEL,
    AUTO_GLASS,
    SPARK = 18,
    DECAL,
    RIVER
};

struct Vertex {
    V p, n, c;
    float mat;
};

struct Mesh {
    vector<Vertex> v;
    GLuint vao = 0, buffer = 0;
    GLsizei count = 0;
    void upload(bool stream = false, bool keep = false);
    void draw() const;
};

extern Mesh town, actor, people, water, overlay;

extern Mesh* out;

extern Basis base;

struct Frame {
    Basis prev;
    explicit Frame(Basis t) : prev(base) { base = base * t; }
    ~Frame() { base = prev; }
    Frame(const Frame&) = delete;
};

void tri(V a, V b, V c, V col, int m = 0, V n = {});

void quad(V a, V b, V c, V d, V col, int m = 0, V n = {});

inline void face(V p, V u, V v, V col, int m = 0) {
    quad(p - u - v, p + u - v, p + u + v, p - u + v, col, m);
}

void box(V p, V sz, V col, int m = 0);

void taper(V a, V b, float r, float t, V col, int sides = 10, int m = 0, bool caps = true, bool soft = true);

inline void tube(V a, V b, float r, V col, int sides = 9, int m = 0, bool caps = true) {
    taper(a, b, r, r, col, sides, m, caps);
}

void orb(V p, V sz, V col, int sides = 10, int rings = 7, int m = 0, bool soft = true);

// Ring in the XY plane, used for tyres, wheels and the headset.
void ring(V p, float r, float thickness, V col, int m = 0, int sides = 44, int count = 8, float width = 1);

inline void strip(V a, V b, V width, V col, int m = 0) {
    quad(a - width, b - width, b + width, a + width, col, m);
}

void blob(V p, float w, float l, V c = color(0x232133));
