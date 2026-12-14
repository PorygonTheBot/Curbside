#include "render/mesh.h"

#include <cstdlib>

Mesh town, actor, people, water, overlay;

void Mesh::upload(bool stream, bool keep) {
    if (!vao) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &buffer);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        for (int i = 0; i < 4; i++) {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i, i == 3 ? 1 : 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                                  (void*)(intptr_t(i * 12)));
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    count = (GLsizei)v.size();
    glBufferData(GL_ARRAY_BUFFER, sizeof(Vertex) * v.size(), v.data(),
                 stream ? GL_STREAM_DRAW : GL_STATIC_DRAW);
    if (keep) return;
    v.clear();
    if (!stream) v.shrink_to_fit();
}

void Mesh::draw() const {
    if (count) {
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, count);
    }
}

Mesh* out = &town;

Basis base;

namespace {

void emit(V p, V n, V c, int mat) {
    out->v.push_back({base.pos(p), base.dir(n), c, (float)mat});
}

}  // namespace

void tri(V a, V b, V c, V col, int m, V n) {
    // Temporary debug: log high, wide triangles to locate floating geometry.
    static FILE* dump = nullptr;
    static bool ready = false;
    if (!ready) {
        ready = true;
        const char* path = getenv("CURBSIDE_DUMP");
        if (path) dump = fopen(path, "w");
    }
    if (dump) {
        V A = base.pos(a), B = base.pos(b), C = base.pos(c);
        float lo = min(A.y, min(B.y, C.y));
        float wx = max(A.x, max(B.x, C.x)) - min(A.x, min(B.x, C.x));
        float wz = max(A.z, max(B.z, C.z)) - min(A.z, min(B.z, C.z));
        if (lo > 3.f && (wx > 8.f || wz > 8.f))
            fprintf(dump, "%.1f %.1f %.1f  %.1f %.1f %.1f  %.1f %.1f %.1f  w=%.1f h=%.1f d=%.1f c=%.0f,%.0f,%.0f\n",
                    A.x, A.y, A.z, B.x, B.y, B.z, C.x, C.y, C.z, wx, max(A.y, max(B.y, C.y)) - lo, wz,
                    col.x * 255, col.y * 255, col.z * 255);
    }
    if (dot(n, n) < .1f) n = unit(cross(b - a, c - a));
    emit(a, n, col, m);
    emit(b, n, col, m);
    emit(c, n, col, m);
}

void quad(V a, V b, V c, V d, V col, int m, V n) {
    if (dot(n, n) < .1f) n = unit(cross(b - a, c - a));
    tri(a, b, c, col, m, n);
    tri(a, c, d, col, m, n);
}

void box(V p, V sz, V col, int m) {
    V a = X * (sz.x * .5f), b = Y * (sz.y * .5f), c = Z * (sz.z * .5f);
    face(p + a, b, c, col, m);
    face(p - a, c, b, col, m);
    face(p + b, c, a, col, m);
    face(p - b, a, c, col, m);
    face(p + c, a, b, col, m);
    face(p - c, b, a, col, m);
}

void taper(V a, V b, float r, float t, V col, int sides, int m, bool caps, bool soft) {
    V h = b - a, d = unit(h), u = unit(cross(d, abs(d.y) > .94f ? X : Y)), v = cross(d, u);
    V prev = u;
    float slope = (r - t) / max(.0001f, len(h));
    for (int i = 1; i <= sides; i++) {
        float w = TAU * i / sides;
        V q = u * cosf(w) + v * sinf(w), p0 = a + prev * r, p1 = a + q * r, p2 = b + q * t, p3 = b + prev * t;
        if (soft) {
            V n = unit(prev + d * slope), k = unit(q + d * slope);
            emit(p0, n, col, m);
            emit(p1, k, col, m);
            emit(p2, k, col, m);
            emit(p0, n, col, m);
            emit(p2, k, col, m);
            emit(p3, n, col, m);
        } else
            quad(p0, p1, p2, p3, col, m);
        if (caps) {
            tri(a, p1, p0, col, m, -d);
            tri(b, p3, p2, col, m, d);
        }
        prev = q;
    }
}

void orb(V p, V sz, V col, int sides, int rings, int m, bool soft) {
    auto pos = [&](V a) { return p + V(sz.x * a.x, sz.y * a.y, sz.z * a.z); };
    auto norm = [&](V a) { return unit({a.x / sz.x, a.y / sz.y, a.z / sz.z}); };
    for (int i = 0; i < rings; i++) {
        float f = (i * 1.f / rings - .5f) * PI, g = f + PI / rings;
        V a = {cosf(f), sinf(f), 0}, d = {cosf(g), sinf(g), 0};
        for (int j = 1; j <= sides; j++) {
            float k = TAU * j / sides;
            V b = {cosf(f) * cosf(k), sinf(f), cosf(f) * sinf(k)},
              c = {cosf(g) * cosf(k), sinf(g), cosf(g) * sinf(k)};
            if (soft) {
                V na = norm(a), nb = norm(b), nc = norm(c), nd = norm(d);
                if (i) {
                    emit(pos(a), na, col, m);
                    emit(pos(d), nd, col, m);
                    emit(pos(b), nb, col, m);
                }
                if (i < rings - 1) {
                    emit(pos(b), nb, col, m);
                    emit(pos(d), nd, col, m);
                    emit(pos(c), nc, col, m);
                }
            } else {
                if (i) tri(pos(a), pos(d), pos(b), col, m);
                if (i < rings - 1) tri(pos(b), pos(d), pos(c), col, m);
            }
            a = b;
            d = c;
        }
    }
}

void ring(V p, float r, float thickness, V col, int m, int sides, int count, float width) {
    for (int i = 0; i < sides; i++) {
        float a = TAU * i / sides, b = TAU * (i + 1) / sides;
        V u(cosf(a), sinf(a)), v(cosf(b), sinf(b));
        auto vert = [&](V axis, float t) {
            V n = axis * cosf(t) + Z * sinf(t);
            emit(p + axis * r + (n + Z * ((width - 1) * n.z)) * thickness, n, col, m);
        };
        for (int j = 0; j < count; j++) {
            float q = TAU * j / count, k = q + TAU / count;
            vert(u, q);
            vert(v, q);
            vert(v, k);
            vert(u, q);
            vert(v, k);
            vert(u, k);
        }
    }
}

void blob(V p, float w, float l, V c) {
    // Local coordinates in normal.xy are interpolated for a soft contact shadow.
    auto corner = [&](float a, float b) {
        out->v.push_back({base.pos(p + V(a * w, 0, b * l)), {a, b, 0}, c, SHADE});
    };
    corner(-1, -1);
    corner(-1, 1);
    corner(1, 1);
    corner(-1, -1);
    corner(1, 1);
    corner(1, -1);
}
