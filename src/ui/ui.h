#pragma once

// HUD, menus and frame composition.

#include "core/math.h"
#include "game/game.h"
#include "platform/input.h"
#include "platform/window.h"
#include "render/mesh.h"
#include "render/palette.h"
#include "render/text.h"

// HUD in height-relative points. The bold title is cut from a second set of
// custom shapes so it stays sharp at any window size.
struct UI {
    float w = 1440, h = 810, mx = 0, my = 0;

    float left = 0, top = 0;
    void layout(const WindowGL& app, const Input& in);
    bool hot(float x, float y, float l, float height) const {
        return mx >= x && mx < x + l && my >= y && my < y + height;
    }
    void pt(V v, V c, float a = 1) { overlay.v.push_back({v, {}, c, a}); }
    void triangle(V a, V b, V d, V c, float alpha = 1);
    void four(V a, V b, V d, V e, V c, float alpha = 1) {
        triangle(a, b, d, c, alpha);
        triangle(a, d, e, c, alpha);
    }
    void rect(float x, float y, float width, float height, V c, float a = 1, float skew = 0) {
        four({x + skew, y}, {x + width + skew, y}, {x + width, y + height}, {x, y + height}, c, a);
    }
    void line(V a, V b, float t, V c, float alpha = 1) {
        V p = unit({a.y - b.y, b.x - a.x}) * (t * .5f);
        four(a + p, b + p, b - p, a - p, c, alpha);
    }
    void circle(V p, float radius, V c, float a = 1, int count = 16);
    void check(float x, float y, float s, int cols, V c, float a = 1);
    float text(string str, float x, float y, float height, V col, Type style = normal, float align = 0,
               float maxWidth = 10000, float alpha = 1);
    void key(string s, float x, float y, float height, V fill = milk, V print = ink);
    float keyWidth(string s, float height) const {
        return max(height, signage.size(s, height * .53f) + .53f * height);
    }
    void chevron(float x, float y, float size, int dir, V c);
    void logo(string s, float x, float y, float width, float height, V col, float tilt);
    void garage(const Game& g);
    void mouse(Input& k, const Game& g);
    void replay(const Game& g);
    void controls(const Game& g);
    void arcadeHud(const Game& g, float y);

    void play(const Game& g);
    void pause(const Game& g);
    void stopsPanel(const Game& g);
    void subwayPanel(const Game& g);
    void multiplayerPanel(const Game& g);
    void lanHud(const Game& g);
    void minimap(const Game& g);
    // World -> map-screen projection. North-up by default; minimap can
    // rotate with heading. centre = world point at panel centre; the
    // x/z span (metres) mapped across the panel width.
    V mapPoint(V world, V centre, float cx, float cy, float span, float heading = 0.f, bool rotate = false) const;
    // World -> a square panel drawn with `size` pixels across `spanMetres`.
    // anchor is where the centre point lands on screen.
    V mapPanel(V world, V centre, V anchor, float size, float spanMetres, float heading) const;

    void draw(const Game& g);
};

extern UI ui;

void renderFrame(const Game& game, WindowGL& app, const Input& keys);
