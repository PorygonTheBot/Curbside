#pragma once

// Vector glyphs and label rendering into meshes.

#include "core/math.h"
#include "render/mesh.h"

// Small, hand-drawn vector alphabet shared by the painted signs and the HUD.
// Digits are consecutive (x,y) pairs, spaces lift the pen. The cap height is 9.
const char* glyph(char k);

float letterWidth(char k);

struct Type {
    float weight = 1.5f, width = 1, slant = 0, space = 1.45f;
    float size(const string& s, float h) const;
};

inline const Type normal{}, heavy{2.28f, .94f, .15f, 1.38f}, micro{1.58f, .92f, 0, 1.78f}, signage{2.05f, .94f, 0, 1.3f};

template <class Draw> void letters(const string& str, Type style, Draw draw) {
    float pen = 0, r = style.weight * .5f;
    for (char k : str) {
        const char* s = glyph(k);
        V last;
        bool connect = false;
        while (*s) {
            if (*s == ' ') {
                connect = false;
                ++s;
                continue;
            }
            V cur(pen + r + (s[0] - '0'), r + (s[1] - '0'));
            s += 2;
            if (connect && len(cur - last) > .01f) {
                V d = unit(cur - last), perp(-d.y * r, d.x * r);
                float m = max(abs(d.x), abs(d.y)), cap = r * (1 - min(abs(d.x), abs(d.y))) / m;
                V a = last - d * cap, b = cur + d * cap;
                draw(a - perp, b - perp, b + perp, a + perp);
            }
            last = cur;
            connect = true;
        }
        pen += letterWidth(k) + style.weight + style.space;
    }
}

void label(string s, V p, float w, float h, V c, int mat = DECAL, Type ty = signage);
