#include "ui/ui.h"

#include "app/version.h"

#include "art/characters.h"
#include "audio/audio.h"
#include "game/pose.h"
#include "game/records.h"
#include "game/stops.h"
#include "net/net.h"
#include "render/renderer.h"
#include "render/street_view.h"
#include "vehicles/car_model.h"
#include "vehicles/softbody.h"
#include "world/metro.h"
#include "world/subway.h"

UI ui;

void UI::layout(const WindowGL& app, const Input& in) {
    float ratio = float(app.width) / app.height;
    h = ratio < 1.55f ? min(1300.f, 810 * 1.55f / ratio) : 810;
    w = ratio * h;
    mx = in.mx * w / app.width;
    my = in.my * h / app.height;
    left = max(0.f, w * .35f - 504.f);
    top = (h - 810) * .5f;
}

void UI::triangle(V a, V b, V d, V c, float alpha) {
    pt(a, c, alpha);
    pt(b, c, alpha);
    pt(d, c, alpha);
}

void UI::circle(V p, float radius, V c, float a, int count) {
    for (int i = 0; i < count; i++) {
        float a0 = i * TAU / count, a1 = (i + 1) * TAU / count;
        triangle(p, p + V(cosf(a0), sinf(a0)) * radius, p + V(cosf(a1), sinf(a1)) * radius, c, a);
    }
}

void UI::check(float x, float y, float s, int cols, V c, float a) {
    for (int i = 0; i < cols; i++)
        for (int j = 0; j < 3; j++)
            if ((i + j) % 2 == 0)
                rect(x + i * s + (2 - j) * s * .21f, y + j * s, s + .24f, s + .12f, c, a, s * .21f);
}

float UI::text(string str, float x, float y, float height, V col, Type style, float align,
           float maxWidth, float alpha) {
    float width = min(maxWidth, style.size(str, height));
    if (str.empty()) return 0;
    float scale = height / (9 + style.weight),
          sx = width / style.size(str, 1) * style.width / (9 + style.weight);
    auto point = [&](V v) {
        return V(x - width * align + v.x * sx + (height * .5f - v.y * scale) * style.slant, y + v.y * scale);
    };
    letters(str, style, [&](V a, V b, V c, V d) { four(point(a), point(b), point(c), point(d), col, alpha); });
    return width;
}

void UI::key(string s, float x, float y, float height, V fill, V print) {
    float width = keyWidth(s, height);
    rect(x, y, width, height, fill, 1, 2.4f);
    text(s, x + width * .5f + 1.2f, y + .235f * height, height * .53f, print, signage, .5f);
}

void UI::chevron(float x, float y, float size, int dir, V c) {
    float w = size * .56f * dir;
    line({x - w * .5f, y - size * .5f}, {x + w * .5f, y}, size * .23f, c);
    line({x - w * .5f, y + size * .5f}, {x + w * .5f, y}, size * .23f, c);
}

void UI::logo(string s, float x, float y, float width, float height, V col, float tilt) {
    float units = 0;
    for (char k : s) units += (k == 'I' ? 20 : k == 'M' ? 76 : 62) + 6;
    float sx = width / (units - 6), sy = height / 100, offset = 0;
    auto point = [&](float u, float v) {
        float px = (offset + u) * sx;
        return V(x + px + (100 - v) * sy * .18f, y + v * sy + px * tilt);
    };
    auto q = [&](float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4) {
        four(point(x1, y1), point(x2, y2), point(x3, y3), point(x4, y4), col);
    };
    auto r = [&](float x, float y, float w, float h) { q(x, y, x + w, y, x + w, y + h, x, y + h); };
    for (char k : s) {
        if (k == 'I') r(0, 0, 20, 100);
        if (k == 'C' || k == 'S') {
            q(0, 11, 11, 0, 51, 0, 62, 11);
            r(0, 11, 62, 8);
            r(0, 18, 21, k == 'S' ? 29 : 66);
            r(41, 18, 21, 14);
            q(0, 89, 62, 89, 51, 100, 11, 100);
            r(0, 81, 62, 8);
            r(41, k == 'S' ? 53 : 68, 21, k == 'S' ? 29 : 14);
            if (k == 'S') {
                r(0, 68, 21, 14);
                q(0, 38, 21, 35, 62, 54, 62, 63);
                q(0, 38, 62, 62, 41, 65, 0, 46);
            }
        }
        if (k == 'U') {
            r(0, 0, 21, 89);
            r(41, 0, 21, 89);
            r(0, 81, 62, 8);
            q(0, 89, 62, 89, 51, 100, 11, 100);
        }
        if (k == 'B' || k == 'R' || k == 'D') {
            r(0, 0, 21, 100);
            q(20, 0, 51, 0, 62, 11, 20, 11);
            r(20, 10, 42, 8);
            r(41, 11, 21, k == 'D' ? 78 : 31);
            if (k != 'D') {
                r(18, 41, 34, 17);
                q(45, 38, 62, 38, 62, 42, 50, 54);
                if (k == 'B') q(48, 46, 62, 57, 62, 64, 44, 59);
            }
            if (k == 'R')
                q(33, 54, 56, 50, 64, 100, 42, 100);
            else {
                if (k == 'B') r(41, 58, 21, 31);
                r(20, 82, 42, 7);
                q(20, 89, 62, 89, 51, 100, 20, 100);
            }
        }
        if (k == 'E') {
            r(0, 0, 21, 100);
            r(20, 0, 42, 19);
            r(20, 40, 34, 18);
            r(20, 81, 42, 19);
        }
        if (k == 'M') {
            r(0, 0, 19, 100);
            r(57, 0, 19, 100);
            q(14, 0, 25, 0, 46, 64, 31, 64);
            q(51, 0, 62, 0, 46, 64, 31, 64);
        }
        if (k == 'X') {
            q(-2, 0, 21, 0, 64, 100, 41, 100);
            q(41, 0, 64, 0, 21, 100, -2, 100);
        }
        offset += (k == 'I' ? 20 : k == 'M' ? 76 : 62) + 6;
    }
}

void UI::garage(const Game& g) {
    float x = left, y = top;
    V navy = color(0x101627), sub = color(0xa2b0c6);
    float edge = left + 557 + top * .17f, slant = .166f;
    auto e = [&](float v) { return edge - slant * v; };
    // Slashed edge with a fine print texture.
    four({0, 0}, {e(0) + 22, 0}, {e(h) + 22, h}, {0, h}, navy, .58f);
    four({0, 0}, {e(0) + 9, 0}, {e(h) + 9, h}, {0, h}, lemon);
    four({0, 0}, {e(0), 0}, {e(h), h}, {0, h}, navy);
    for (int i = 0; i < 16; i++) {
        float z = h - 13 - i * 15.f;
        line({e(z) + 1, z}, {e(z) + 9, z - 6}, 5, ink);
    }
    for (float j = 0; j < h; j += 9)
        for (float i = e(j) - 222; i <= e(j) - 12; i += 9) {
            float t = (i - e(j) + 222) / 222.f;
            if (j < 366 + y || j > h - 107) rect(i, j, 2.9f * t, 2.9f * t, milk, .16f * t, 1);
        }
    check(x + 58, y + 57, 6.3f, 7, lemon);
    text("HUDSON RUN   /   NYC + JERSEY   1999", x + 122, y + 60, 14, milk, micro, 0, 359);
    for (int k = 0; k < 2; k++) {
        float dy = k ? 0 : 7, dx = k ? 0 : 2;
        logo("CURBSIDE", x + 47 + dx, y + 126 + dy, 456, 93, k ? milk : color(0x295366), -.055f);
        logo("BMX", x + 51 + dx, y + 231 + dy, 282, 128, k ? lemon : color(0x954626), -.055f);
    }
    for (int i = 0; i < 3; i++) {
        V a(x + 360 - i * 6, y + 260 + i * 26);
        V b = a + V(105 - i * 19, -5);
        four(a, b, b + V(-4, 17), a + V(-4, 17), lemon);
    }
    float bx = x + 55, mid = bx + 181;
    text("SELECT YOUR BIKE", bx, y + 426, 15, sub, micro, 0, 235);
    text(fmt("0%d / 03", g.bike + 1), bx + 369, y + 425, 16, lemon, signage, 1);
    rect(bx, y + 456, 369, 1.5f, sub, .56f);
    for (int i : {-1, 1}) {
        float ax = mid + i * 173;
        bool hover = hot(ax - 22, y + 475, 45, 69);
        chevron(ax, y + 503, 22, i, hover ? lemon : milk);
    }
    text(bikes[g.bike].name, mid, y + 486, 31, milk, heavy, .5f, 282);
    text(bikes[g.bike].spec, mid, y + 540, 12.8f, sub, micro, .5f, 335);
    for (int i = 0; i < 3; i++) {
        float sx = mid - 75 + i * 53;
        rect(sx, y + 584, 43, 9, color(bikes[i].enamel), 1, 2);
        if (g.bike == i) rect(sx - 1, y + 598, 44, 2, milk);
    }
    V button = hot(bx, y + 641, 357, 73) ? milk : lemon;
    rect(bx - 4, y + 650, 359, 70, color(0x070a13), 1, 12);
    rect(bx - 4, y + 641, 359, 70, button, 1, 12);
    key("ENTER", bx + 21, y + 659, 34, navy, button);
    text("RIDE OUT", bx + 132, y + 662, 27, ink, heavy, 0, 164);
    text(string(stops[g.spot].title) + "   /   I   CHOOSE LOCATION", bx + 177, y + 727, 12.2f, lemon, signage,
         .5f, 360);
    for (int i = 0; i < 2; i++) chevron(bx + 308 + 14 * i, y + 676, 22, 1, ink);
    text(net::lan.node.active() ? "F9   LAN   /   " + net::lan.node.status() : string("F9   LAN GAME"), bx, y + 738,
         12.5f, lemon, signage, 0, 680);
    text("ESC   QUIT", bx, y + 760, 12.5f, sub, micro);
    text("F11   FULLSCREEN", bx + 350, y + 760, 12.5f, sub, micro, 1);
    text(string("VERSION  ") + CURBSIDE_VERSION, w - 40, h - 34, 12.5f, sub, micro, 1);
    if (g.noticeTime > 0) text(g.notice, w - 40, 35, 18, milk, heavy, 1);
}

void UI::mouse(Input& k, const Game& g) {
    if (!k.tap[CLICK] || g.mode != GARAGE) return;
    float bx = left + 55, mid = bx + 181, y = top;
    if (hot(bx, y + 641, 357, 73)) k.tap[ENTER] = true;
    if (hot(mid - 199, y + 461, 54, 83)) k.tap[LEFT] = true;
    if (hot(mid + 145, y + 461, 54, 83)) k.tap[RIGHT] = true;
    for (int i = 0; i < 3; i++)
        if (hot(mid - 79 + i * 53, y + 569, 52, 44) && g.bike != i)
            k.tap[(g.bike + 1) % 3 == i ? RIGHT : LEFT] = true;
}

void UI::replay(const Game& g) {
    const Tape& tape = g.playback();
    V bg = color(0x0a0c14);
    rect(0, 0, w, 76, bg);
    rect(0, h - 83, w, 83, bg);
    triangle({42, 28}, {42, 50}, {60, 39}, lemon);
    text("INSTANT REPLAY", 78, 28, 22, milk, heavy);
    text(fmt("00  %02d  %02d", int(tape.read), int(fmodf(tape.read, 1.f) * 24)), w - 44, 32, 15, milk, micro,
         1);
    rect(0, h - 86, w, 4, iron);
    rect(0, h - 86, w * tape.phase(), 4, lemon);
    text(tape.title, 44, h - 52, 22, milk, heavy, 0, w * .55f);
    text(g.crashView ? fmt("%d MPH", tape.award) : fmt("+%d", tape.award), w * .72f, h - 52, 23, lemon, heavy,
         1);
    key("Z", w - 200, h - 58, 32, lemon);
    text("BACK TO RIDE", w - 153, h - 49, 14, milk, micro, 0, 124);
}

void UI::controls(const Game& g) {
    if (g.pose.skeleton) return;
    struct Tip {
        string key, verb;
    };
    float scale = min(1.f, w / 1340);
    float y = h - 54 * scale;
    bool full = !g.hideKeys && (g.runTime < 10 || g.hintTime > 0);
    int nearby = g.motorized() ? -1 : g.street.nearest(g.pose.p);
    if (!g.hideKeys && nearby >= 0 && g.contact == PAVEMENT && g.feedback <= 0) {
        const auto& c = g.street.cars[nearby];
        string action = string(motorbike(c.kind) ? (c.fallen   ? "PICK UP "
                                                    : c.stolen ? "RIDE "
                                                               : "TAKE ")
                               : c.stolen        ? "ENTER "
                                                 : "TAKE ") +
                        models[c.kind];
        float width = signage.size(action, 15) + 82;
        float x = (w - width) * .5f, z = full ? y - 77 : y - 8;
        rect(x, z, width, 45, ink, .94f, 7);
        key("G", x + 15, z + 8, 28, lemon);
        text(action, x + 57, z + 15, 15, milk, signage);
    }
    if (!full) return;
    vector<Tip> tips;
    if (g.motorcycling())
        tips = {{"W S", "GAS / BRAKE"}, {"A D", "STEER"}, {"SPACE", "WHEELIE"}, {"X", "STOPPIE"},
                {"SHIFT", "TUCK"},      {"G", "EXIT"},    {"T", "BAIL"},        {"V", "REAR"},
                {"O", "ORBIT"},         {"Z", "REPLAY"},  {"ESC", "PAUSE"}};
    else if (g.driving())
        tips = {{"W S", "GAS / BRAKE"}, {"A D", "STEER"},   {"SPACE", "HANDBRAKE"}, {"G", "EXIT"},
                {"SHIFT", "HORN"},      {"V", "LOOK BACK"}, {"C", "CAM"},           {"O", "ORBIT"},
                {"Z", "REPLAY"},        {"ESC", "PAUSE"}};
    else {
        tips = {{"1", "WALK"},
                {"2", "BMX"},
                {"3", "SKATE"},
                {"4", "MOTO"},
                {"5", g.pose.arcade.active ? "HOLSTER" : "9MM"},
                {"G", "TAKE RIDE"}};
        if (!g.walking()) {
            tips.insert(tips.end(), {{"SPACE", g.onBoard() ? "OLLIE" : "HOP"},
                                     {"T", "BAIL"},
                                     {"Q E", "SPIN"},
                                     {"F B", "FLIP"},
                                     {"X", g.onBoard() ? "KICKFLIP" : "BARSPIN"},
                                     {"Z", "REPLAY"}});
        } else
            tips.insert(tips.end(), {{"WASD", "MOVE"},
                                     {"SHIFT", "SPRINT"},
                                     {"SPACE", "JUMP"},
                                     {"J", g.pose.arcade.active ? "FIRE" : "PUNCH"},
                                     {"K", "KICK"},
                                     {"L", "GUARD"}});
        if (g.heat) tips.push_back({"V", "LOOK BACK"});
        if (g.walking() && g.wipeout) tips.push_back({"Z", "REPLAY"});
        tips.push_back({"ESC", "PAUSE"});
    }
    float height = 25 * scale, font = 12.4f * scale, total = -20 * scale;
    for (auto& t : tips) total += keyWidth(t.key, height) + normal.size(t.verb, font) + 29 * scale;
    if (total > w - 72 * scale) {
        float ratio = (w - 72 * scale) / total;
        total *= ratio;
        scale *= ratio;
        height *= ratio;
        font *= ratio;
    }
    float x = (w - total) * .5f;
    rect(x - 19 * scale, y - 12 * scale, total + 38 * scale, 49 * scale, ink, .91f, 8);
    for (auto& t : tips) {
        bool highlight = (t.key == "Z" && !g.tape.last.empty()) || (t.key == "1" && g.walking()) ||
                         (t.key == "2" && g.pose.travel == BMX) || (t.key == "3" && g.onBoard());
        key(t.key, x, y, height, highlight ? lemon : milk);
        x += keyWidth(t.key, height) + 9 * scale;
        x += text(t.verb, x, y + 6 * scale, font, milk) + 20 * scale;
    }
}

void UI::arcadeHud(const Game& g, float y) {
    auto& a = g.pose.arcade;
    float x = w - 249;
    rect(x, y, 212, 50, ink, .93f, 8);
    rect(x, y, 5, 50, lemon, 1, 8);
    text("9MM", x + 19, y + 16, 17, lemon, heavy);
    if (a.refill > 0) {
        text("REFILL", x + 109, y + 9, 11, milk, signage);
        rect(x + 98, y + 28, 99, 6, iron);
        rect(x + 98, y + 28, 99 * limit(1 - a.refill / 1.05f), 6, mint);
    } else
        for (int i = 0; i < 10; i++) rect(x + 88 + i * 11, y + 15, 7, 20, i < a.charges ? milk : iron, 1, 3);
    if (g.rearView || g.gaze > .05f || g.fight.blocking || g.fight.attack) return;
    Camera cam = g.getCamera(g.pose, w / h);
    V f = unit(cam.aim - cam.eye), r = unit(cross(f, Y + rightOf(f) * cam.bank)), up = cross(r, f);
    V offset = (a.hit && a.flash > 0 ? a.contact : a.focus) - cam.eye;
    float depth = dot(offset, f);
    if (depth <= .01f) return;
    float scale = h * .5f / (tanf(cam.fov * .5f * deg) * depth);
    V center(w * .5f + dot(offset, r) * scale, h * .5f - dot(offset, up) * scale);
    bool confirm = a.hit && a.flash > 0;
    V hue = confirm ? red : a.locked ? lemon : milk;
    float gap = 5 + a.flash * 29;
    for (int i = 0; i < 4; i++) {
        float angle = i * PI / 2 + (confirm ? PI * .25f : 0);
        V d(cosf(angle), sinf(angle));
        line(center + d * (gap - 1), center + d * (gap + 8), 4, ink, .82f);
        line(center + d * gap, center + d * (gap + 7), 2, hue);
    }
    circle(center, 2.7f, ink);
    circle(center, 1.6f, hue);
}

void UI::play(const Game& g) {
    const Pose& p = g.pose;
    V blue = color(0x50a5ff);
    rect(27, 27, 227, 70, ink, .92f, 11);
    rect(27, 27, 6, 70, lemon, 1, 11);
    text("SCORE", 56, 38, 11, lemon, signage);
    text(fmt("%06d", g.score), 51, 59, 25, milk, heavy, 0, 175);
    text(g.dayNight.label(), 51, 84, 13, g.dayNight.night > .35f ? blue : lemon, signage);
    check(200, 40, 3.6f, 8, iron);
    if (g.chainTime > 0) {
        rect(25, 102, 192, 34, ink, .92f, 5);
        text(fmt("LINK  X%d", g.chain), 42, 112, 14, lemon, heavy);
        rect(138, 116, 64, 6, iron, 1, 1);
        rect(138, 116, 64 * limit(g.chainTime / 2.65f), 6, mint, 1, 1);
    }
    float x = 28, y = h - 126;
    bool full = !g.hideKeys && (g.runTime < 10 || g.hintTime > 0);
    if (!full) y = h - 77;
    rect(x, y, 207, 50, ink, .88f, 8);
    text(fmt("%02d", int(abs(p.speed) * 2.237f + .5f)), x + 15, y + 12, 25, milk, heavy, 0, 60);
    text("MPH", x + 80, y + 22, 11.5f, lemon, signage);
    text(g.motorized() ? models[p.vehicleType]
         : g.onBoard() ? "SKATE"
         : g.walking() ? "FOOT"
                       : "BMX",
         x + 193, y + 18, 14, milk, heavy, 1, 64);
    if (g.motorcycling()) {
        int ratio = motorGear(p.speed);
        float fill = motorPitch(p.speed);
        rect(x, y - 41, 207, 38, ink, .94f, 8);
        text(p.speed < -.1f ? "R" : fmt("%d", ratio), x + 14, y - 32, 19, lemon, heavy);
        for (int i = 0; i < 18; i++) {
            V light = i >= 15 ? red : i > 10 ? lemon : mint;
            rect(x + 41 + 8.52f * i, y - 31, 6, 16, float(i) < fill * 18 ? light : iron, 1, 2);
        }
    }
    if (g.driving()) {
        rect(x, y - 41, 207, 38, ink, .94f, 8);
        int gear = carGear(p.speed, p.vehicleType);
        float fill = carPitch(p.speed, p.vehicleType);
        text(gear == 0 ? "R" : fmt("%d", gear), x + 14, y - 32, 19, lemon, heavy);
        for (int i = 0; i < 18; i++) {
            V light = i >= 15 ? red : i > 10 ? lemon : mint;
            rect(x + 41 + 8.52f * i, y - 31, 6, 16, float(i) < fill * 18 ? light : iron, 1, 2);
        }
    }
    // Body condition sits under the dash, clear of the tachometer bars.
    if (g.driving() && g.street.controlled >= 0) {
        float dmg = g.street.cars[g.street.controlled].vehicleDamage;
        if (dmg > .5f) {
            rect(x, y + 55, 207, 12, ink, .9f, 4);
            text("BODY", x + 8, y + 57, 9.5f, milk, signage);
            rect(x + 52, y + 58, 146, 6, iron, 1, 1);
            rect(x + 52, y + 58, 146 * limit(dmg / 100.f), 6, dmg > 62.f ? red : dmg > 30.f ? lemon : mint, 1, 1);
        }
    }
    controls(g);
    if (p.arcade.active) arcadeHud(g, y);
    if (g.walking() && (g.fight.focus > 0 || g.fight.health < 100)) {
        bool rival = g.fight.opponent >= 0;
        auto bar = [&](const string& name, float value, float y, V color) {
            rect(28, y, 222, 32, ink, .93f, 6);
            text(name, 42, y + 10, 11.5f, milk, signage, 0, 68);
            rect(116, y + 11, 120, 10, iron, 1, 2);
            rect(116, y + 11, 120 * limit(value / 100), 10, color, 1, 2);
        };
        bar(g.fight.blocking ? "GUARD" : "HEALTH", g.fight.health, y - 40, g.fight.health > 28 ? mint : red);
        if (rival) bar("RIVAL", g.fight.targetHealth, y - 75, lemon);
    }
    if (g.heat) {
        float x = w - 282;
        rect(x, 26, 244, 83, ink, .94f, 13);
        bool flash = sinf(g.now * 22) > 0;
        rect(x + 12, 26, 121, 5, flash ? red : blue);
        rect(x + 133, 26, 122, 5, flash ? blue : red);
        text("HEAT", x + 30, 44, 19, milk, heavy);
        for (int i = 0; i < 4; i++) rect(x + 122 + i * 24, 42, 17, 21, i < g.heat ? red : iron, 1, 5);
        text(fmt("%d/4", g.heat), x + 232, 43, 13, lemon, heavy, 1);
        string status = g.caught > .08f ? "BUST IN PROGRESS"
                        : g.escape > .12f
                            ? "LOSING THEM"
                            : fmt(g.footChase ? "ON FOOT   %dM" : "PURSUIT   %dM", int(g.nearestCop));
        text(status, x + 22, 78, 12.6f, g.caught > .08f ? red : mint, signage, 0, 210);
        if (g.caught > 0 || g.escape > 0)
            rect(x, 103, 244 * (g.caught > 0 ? limit(g.caught / 2.35f) : limit(g.escape / g.getawayTime())), 5,
                 g.caught > 0 ? red : mint);
    } else if (g.warning()) {
        float x = w - 282;
        rect(x, 26, 244, 43, ink, .94f, 9);
        rect(x, 29, 6, 37, lemon, 1, 3);
        text("LAST WARNING", x + 123, 39, 17, lemon, heavy, .5f, 216);
    }
    if (g.walking() && !g.pose.skeleton) {
        float sd;
        int st = nearestStation(p.p, sd);
        if (st >= 0 && sd < 4.f) {
            rect(w * .5f - 170, h - 150, 340, 34, ink, .9f, 8);
            text("G   SUBWAY   /   " + stations()[st].line, w * .5f, h - 139, 13, lemon, signage, .5f, 320);
        }
    }
    minimap(g);
    lanHud(g);
    if (g.districtTime > 0 || midtown(p.p)) {
        float width = min(337.f, heavy.size(g.area, 18) + 43), y = g.heat ? 122 : g.warning() ? 82 : 34;
        rect(w - 39 - width, y, width, 39, ink, .88f, 6);
        text(g.area, w - 54, y + 11, 18, milk, heavy, 1, width - 30);
        if (midtown(p.p)) {
            int id = ny.nearRoad(p.p, 43);
            if (id >= 0) {
                auto name = ny.lanes[id].name;
                float span = limit(signage.size(name, 13) + 32, 129, 317);
                rect(w - 41 - span, y + 41, span, 29, color(0x075841), .96f, 4);
                text(name, w - 55, y + 49, 13, milk, signage, 1, span - 24);
            }
        }
    }
    if (!g.moto.stunt && g.noticeTime > 0 && g.contact == PAVEMENT && g.feedback <= 0) {
        float width = min(w * .43f, signage.size(g.notice, 15) + 46);
        rect((w - width) * .5f, 35, width, 45, ink, .9f, 8);
        text(g.notice, w * .5f + 3, 50, 15, milk, signage, .5f, width - 32);
    } else if (g.runTime < 6.3f && g.contact == PAVEMENT && g.score == 0 && !g.heat && !g.driving() &&
               g.feedback <= 0 && g.pose.travel == BMX) {
        string hint = midtown(p.p) ? "4   MOTORCYCLE     /     I   CITY DIRECTORY"
                                   : "WASD   RIDE      /      I   CITY DIRECTORY";
        float width = signage.size(hint, 13.4f) + 42;
        rect((w - width) * .5f, 35, width, 40, ink, .8f, 7);
        text(hint, w * .5f + 3, 48, 13.4f, milk, signage, .5f);
    }
    string live = g.line.name();
    if (g.contact == AIR && (g.spin.direction || g.flip.direction || g.bar.direction)) {
        if (g.flip.direction)
            live = g.flip.direction == 1 ? "BACKFLIP" : "FRONTFLIP";
        else if (g.spin.direction)
            live = fmt("%d SPIN", (g.line.spins + 1) * 360);
        else
            live = g.onBoard() ? "KICKFLIP" : "BARSPIN";
    }
    if (g.moto.stunt) live = g.moto.name();
    if ((g.contact != PAVEMENT || g.moto.stunt) && !live.empty()) {
        float width = min(max(268.f, w - 657.f), heavy.size(live, 21) + 67);
        rect((w - width) * .5f, 44, width, 48, ink, .94f, 8);
        text(live, w * .5f + 3, 57, 21, lemon, heavy, .5f, width - 33);
    } else if (g.feedback > 0) {
        float pop = 1 + .16f * sinf(limit((2.26f - g.feedback) * 3.7f) * PI);
        float v = 71 - 22 * (1 - smooth(g.feedback * 5));
        string name = g.feedbackName;
        float width = limit(heavy.size(name, 22) + 61, 267, max(268.f, w - 657.f));
        rect((w - width) * .5f, v + 8, width, 47, ink, .95f, 9);
        text(name, w * .5f + 4, v + 20, 22, milk, heavy, .5f, width - 36);
        string points = fmt("+%d", g.awarded);
        float ww = heavy.size(points, 32 * pop) + 43;
        rect((w - ww) * .5f - 3, v - 39, ww, 49, lemon, 1, 10);
        text(points, w * .5f, v - 32, 32 * pop, ink, heavy, .5f);
        key("Z", w * .5f - 79, v + 60, 24, lemon);
        rect(w * .5f - 50, v + 60, 130, 24, ink, .94f, 4);
        text("WATCH REPLAY", w * .5f + 16, v + 66, 12, milk, signage, .5f, 116);
    }
}

void UI::pause(const Game& g) {
    float cx = w * .5f, y = h * .5f - 328;
    rect(0, 0, w, h, ink, .57f);
    rect(cx - 399, y, 798, 656, ink, .98f, 13);
    rect(cx - 386, y, 798, 7, lemon);
    check(cx - 333, y + 64, 8, 8, lemon);
    text("PAUSED", cx - 240, y + 45, 54, milk, heavy);
    text(fmt("BEST LINE  %d", g.best), cx + 345, y + 71, 16, lemon, heavy, 1, 291);
    rect(cx - 332, y + 125, 670, 1.5f, iron);
    string a[][2] = {{"1 2 3", "WALK / BMX / SKATE"},
                     {"G", "TAKE RIDE / EXIT"},
                     {"W S", "GO / BRAKE / REVERSE"},
                     {"A D", "TURN"},
                     {"SHIFT", "BOOST / SPRINT / HORN"},
                     {"SPACE", "JUMP / HANDBRAKE"},
                     {"V", "LOOK BACK"},
                     {"C O", "CAMERA / ORBIT"},
                     {"Q E", "SPIN LEFT / RIGHT"},
                     {"F B", "FRONT / BACKFLIP"},
                     {"X", "BARSPIN / KICKFLIP"},
                     {"Z", "REPLAY TRICK / CRASH"},
                     {"R T", "RESET / BAIL"},
                     {"H", "TOGGLE KEY GUIDE"},
                     {"M N", "SOUND / MUSIC"},
                     {"F11", "FULLSCREEN / F10 QUIT"}};
    for (int i = 0; i < 16; i++) {
        float x = cx - 332 + (i / 8) * 355, t = y + 146 + (i % 8) * 37.5f;
        key(a[i][0], x, t, 25, milk);
        text(a[i][1], x + 98, t + 6, 13.6f, milk, normal, 0, 216);
    }
    rect(cx - 332, y + 457, 670, 1.5f, iron);
    text("I   CITY DIRECTORY       U   LOOK UP       Y   SKYLINE", cx, y + 480, 13.1f, milk, micro, .5f, 665);
    text("ON FOOT     J  PUNCH      K  KICK      L  GUARD", cx, y + 504, 13.4f, milk, micro, .5f, 659);
    text(string("5   9MM     J / CLICK   FIRE     F8   BLOOD FX  ") + (g.blood ? "ON" : "OFF"), cx, y + 528,
         13.3f, lemon, micro, .5f, 659);
    text("MOTORCYCLE     4  TAKE     SPACE  WHEELIE     X  STOPPIE", cx, y + 552, 13.4f, milk, micro, .5f,
         659);
    key("ESC", cx - 333, y + 583, 32, lemon);
    text("RESUME", cx - 259, y + 592, 15, milk, signage);
    key("B", cx - 78, y + 583, 32);
    text("BIKE SELECT", cx - 28, y + 592, 15, milk, signage);
    key("Q", cx + 226, y + 583, 32);
    text("QUIT", cx + 272, y + 592, 15, milk, signage);
    text(string("VERSION  ") + CURBSIDE_VERSION, cx + 333, y + 625, 12.2f, color(0xa2b0c6), micro, 1);
}

V UI::mapPoint(V world, V centre, float cx, float cy, float span, float heading, bool rotate) const {
    V d = (world - centre).flat();
    if (rotate) {
        // Heading-up: screen axes are the player's own right/forward axes.
        // forward(yaw) = (sin, 0, -cos) and rightOf(it) = (cos, 0, sin), so
        // screen x = d . right and screen y (down positive) = -d . forward:
        // a point ahead lands above centre, a point to the left lands left,
        // at every yaw. (The old rotation by +heading was the transpose:
        // at yaw PI/2 it put ahead below centre and swapped left/right.)
        V f = forward(heading), r = rightOf(f);
        d = {dot(d, r), 0, -dot(d, f)};
    }
    // World: +x east, -z north. Screen: +x right, +y down. North-up when
    // unrotated: north (-z) has d.z < 0 and so lands above centre.
    return {cx + d.x / span, cy + d.z / span, 0};
}

V UI::mapPanel(V world, V centre, V anchor, float size, float spanMetres, float heading) const {
    V q = mapPoint(world, centre, 0.f, 0.f, 1.f, heading, true);
    return {anchor.x + q.x * size / spanMetres, anchor.y + q.y * size / spanMetres, 0};
}

void UI::minimap(const Game& g) {
    const Pose& p = g.pose;
    float size = 196.f, x = w - 39 - size, y = g.heat ? 122 : g.warning() ? 82 : 34;
    if (g.districtTime > 0 || midtown(p.p)) y += 48;
    float cx = x + size * .5f, cy = y + size * .5f;
    float span = 900.f;  // metres across the panel
    // mapPoint is a unit-scale projection: scale the metre offset into the
    // panel. Without this every road and stop collapsed onto the centre pixel
    // and the map never appeared to move.
    auto point = [&](V world) { return mapPanel(world, p.p, {cx, cy}, size, span, p.yaw); };
    rect(x - 3, y - 3, size + 6, size + 6, ink, .92f, 10);
    rect(x, y, size, size, color(0x0d1420), .94f, 10);
    // Roads (metro lanes) clipped to the panel.
    for (auto& lane : ny.lanes) {
        V a = point(lane.a), b = point(lane.b);
        auto inside = [&](V q) { return q.x >= x && q.x <= x + size && q.y >= y && q.y <= y + size; };
        if (!inside(a) && !inside(b)) continue;
        line(a, b, 1.6f, steel, .8f);
    }
    // Travel stops as dots; nearest highlighted.
    int near = closestStop(p.p);
    for (int i = 0; i < stopCount; i++) {
        V q = point(stops[i].pos);
        if (q.x < x || q.x > x + size || q.y < y || q.y > y + size) continue;
        circle(q, i == near ? 4.5f : 3.f, i == near ? lemon : mint, .9f, 10);
    }
    // Subway stations (#32): small violet squares, under the vehicle markers.
    for (auto& st : stations()) {
        V q = point(st.pos);
        if (q.x < x || q.x > x + size || q.y < y || q.y > y + size) continue;
        rect(q.x - 3.2f, q.y - 3.2f, 6.4f, 6.4f, color(0xc07fff), .95f, 1.5f);
    }
    // Police (incl. SWAT vans) and ambulances (#32): flashing blue/red dots
    // and white dots with a red cross, readable at minimap span. The car the
    // player is driving sits under the arrow, so skip it.
    bool flash = sinf(g.now * 22.f) > 0;
    for (int i = 0; i < (int)g.street.cars.size(); i++) {
        const Vehicle& c = g.street.cars[i];
        bool police = policeVehicle(c.kind) || c.swat;
        bool medic = c.kind == AMBULANCE;
        if (!police && !medic) continue;
        if (i == g.street.controlled) continue;
        V q = point(c.p);
        if (q.x < x || q.x > x + size || q.y < y || q.y > y + size) continue;
        if (police) {
            circle(q, 5.f, ink, .9f, 12);
            circle(q, 3.8f, flash ? color(0x287dff) : red, 1, 12);
        } else {
            circle(q, 5.f, ink, .9f, 12);
            circle(q, 3.8f, white, 1, 12);
            rect(q.x - 1.1f, q.y - 3.f, 2.2f, 6.f, red, 1);
            rect(q.x - 3.f, q.y - 1.1f, 6.f, 2.2f, red, 1);
        }
    }
    // Other LAN players (#6), pinned to the rim when out of range.
    if (net::lan.node.online()) {
        float t = net::lan.now();
        for (int s = 1; s <= net::kMaxPlayers; s++) {
            net::Avatar a;
            if (!net::lan.node.sample(s, t, a) || (a.flags & net::AV_HIDDEN)) continue;
            V q = point(a.p), d = q - V(cx, cy);
            float reach = size * .46f;
            if (len(d) > reach) q = V(cx, cy) + d * (reach / len(d));
            circle(q, 5.5f, ink, .9f, 12);
            circle(q, 4.f, playerColor(s), 1, 12);
        }
    }
    // Player arrow (heading-up).
    V nose = {cx, cy - 9}, tailL = {cx - 6, cy + 7}, tailR = {cx + 6, cy + 7};
    triangle(nose, tailL, tailR, lemon, 1);
    // North marker sits on the rim, so heading-up rotation still reads.
    V n = mapPoint({0, 0, -1}, {}, 0.f, 0.f, 1.f, p.yaw, true);
    V rim = V(cx + n.x * size * .42f, cy + n.y * size * .42f, 0);
    text("N", rim.x - 4, rim.y + 4, 12, milk, signage, .5f);
}

void UI::stopsPanel(const Game& g) {
    float cx = w * .5f, y = h * .5f - 352, L = cx - 479;
    rect(0, 0, w, h, ink, .48f);
    rect(L - 12, y + 11, 954, 704, color(0x080a12), .77f, 9);
    rect(L, y, 958, 704, ink, .99f, 9);
    rect(L + 9, y, 958, 8, lemon);
    check(L + 34, y + 33, 5.4f, 8, lemon);
    text("CURBSIDE   /   CITY DIRECTORY", L + 99, y + 34, 15, lemon, micro);
    text("PICK A SPOT", L + 36, y + 64, 40, milk, heavy);
    text("14 TO 59 ST    /    MANHATTAN    +    JERSEY", L + 914, y + 83, 14.5f, milk, micro, 1, 470);
    {
        // Full map: roads + stops + player; selected stop ringed.
        float mx = L + 668, my = y + 118, mw = 252, mh = 495, span = 4200.f;
        V centre = {640, 0, -1900};
        // Use square-ish projection: metres per point same both axes via span/width on x, span on y scaled.
        rect(mx - 3, my - 3, mw + 6, mh + 6, iron, .9f, 8);
        rect(mx, my, mw, mh, color(0x0d1420), .95f, 8);
        auto proj = [&](V wp) {
            // North-up: +x east right, -z north up (d.z < 0 => above centre).
            V d = (wp - centre).flat();
            return V(mx + mw * .5f + d.x / span * mw, my + mh * .5f + d.z / span * mw, 0);
        };
        for (auto& lane : ny.lanes) {
            V a = proj(lane.a), b = proj(lane.b);
            bool ina = a.x >= mx && a.x <= mx + mw && a.y >= my && a.y <= my + mh;
            bool inb = b.x >= mx && b.x <= mx + mw && b.y >= my && b.y <= my + mh;
            if (!ina && !inb) continue;
            line(a, b, 1.2f, steel, .75f);
        }
        for (int i = 0; i < stopCount; i++) {
            V q = proj(stops[i].pos);
            if (q.x < mx || q.x > mx + mw || q.y < my || q.y > my + mh) continue;
            bool active = g.spot == i;
            circle(q, active ? 6.f : 3.5f, active ? lemon : mint, active ? 1.f : .85f, 12);
            if (active) circle(q, 10.f, lemon, .5f, 20);
        }
        // Subway stations (#32): small violet squares, matching the minimap.
        for (auto& st : stations()) {
            V q = proj(st.pos);
            if (q.x < mx || q.x > mx + mw || q.y < my || q.y > my + mh) continue;
            rect(q.x - 3.2f, q.y - 3.2f, 6.4f, 6.4f, color(0xc07fff), .95f, 1.5f);
        }
        V pq = proj(g.pose.p);
        if (pq.x >= mx && pq.x <= mx + mw && pq.y >= my && pq.y <= my + mh)
            triangle(pq + V(0, -6), pq + V(-4.5f, 5), pq + V(4.5f, 5), red, 1);
        text("N", mx + mw * .5f, my + 8, 13, milk, signage, .5f);
        text(stops[g.spot].title, mx + mw * .5f, my + mh + 10, 13, lemon, signage, .5f);
    }
    for (int i = 0; i < stopCount; i++) {
        bool active = g.spot == i;
        float x = L + 38, topRow = y + 131 + i * 24.6f;
        if (i >= 10) x = L + 350, topRow = y + 131 + (i - 10) * 24.6f;
        rect(x - 5, topRow - 4, 290, 24, active ? lemon : iron, active ? 1 : .35f, 4);
        V tint = active ? ink : milk;
        text(fmt("%02d", i + 1), x + 8, topRow + 2, 13, active ? ink : mint, signage);
        text(stops[i].title, x + 44, topRow - 1, 13.5f, tint, heavy, 0, 238);
        if (active) chevron(x + 268, topRow + 10, 13, 1, ink);
    }
    key("WASD", L + 36, y + 645, 30, milk);
    text("CHOOSE", L + 129, y + 654, 14, milk, signage);
    key("ENTER", L + 335, y + 645, 30, lemon);
    text("RIDE HERE", L + 441, y + 654, 14, lemon, signage);
    key("ESC", L + 751, y + 645, 30, milk);
    text("BACK", L + 829, y + 654, 14, milk, signage);
}

void UI::subwayPanel(const Game& g) {
    const auto& list = stations();
    float cx = w * .5f, y = h * .5f - 300, L = cx - 330;
    rect(0, 0, w, h, ink, .5f);
    rect(L - 10, y + 10, 684, 614, color(0x080a12), .77f, 9);
    rect(L, y, 688, 614, ink, .99f, 9);
    rect(L + 9, y, 670, 8, mint);
    text("SUBWAY   /   RIDE THE LINE", L + 36, y + 30, 15, mint, micro);
    text("CHOOSE A STATION", L + 36, y + 58, 36, milk, heavy);
    // Nearest-first order from where you entered, so the useful stations
    // are at the top of the picker (issue #29).
    vector<int> order;
    order.reserve(list.size());
    for (int i = 0; i < (int)list.size(); i++)
        if (i != g.subwayStation) order.push_back(i);
    V origin = (g.subwayStation >= 0 && g.subwayStation < (int)list.size()) ? list[g.subwayStation].pos : g.pose.p;
    sort(order.begin(), order.end(), [&](int a, int b) {
        float da = len((list[a].pos - origin).flat()), db = len((list[b].pos - origin).flat());
        return da < db;
    });
    order.insert(order.begin(), g.subwaySpot);
    int rows = (int)order.size();
    int per = min(rows, 12);
    int sel = 0;
    for (int i = 0; i < rows; i++)
        if (order[i] == g.subwaySpot) { sel = i; break; }
    int first = max(0, min(sel - per / 2, rows - per));
    string dest = (g.subwaySpot >= 0 && g.subwaySpot < (int)list.size()) ? list[g.subwaySpot].line : string("");
    text(fmt("ENTER  RIDE TO  %s", dest.c_str()), L + 36, y + 100, 15, lemon, heavy);
    for (int r = 0; r < per; r++) {
        int oi = first + r;
        if (oi >= rows) break;
        int i = order[oi];
        bool active = i == g.subwaySpot;
        float topRow = y + 124 + r * 34.f;
        rect(L + 31, topRow - 3, 620, 30, active ? lemon : iron, active ? 1 : .3f, 4);
        string label = list[i].name.empty() ? list[i].line : list[i].name + "  " + list[i].line;
        text(label, L + 48, topRow + 6, 14, active ? ink : milk, heavy, 0, 400);
        float d = len((list[i].pos - origin).flat());
        text(fmt("%.0f M", d), L + 620, topRow + 9, 12, active ? iron : steel, signage, 1, 80);
    }
    key("W/S", L + 36, y + 545, 28, milk);
    text("LINE", L + 115, y + 553, 14, milk, signage);
    key("A/D", L + 200, y + 545, 28, milk);
    text("WALK", L + 272, y + 553, 14, milk, signage);
    key("ENTER", L + 400, y + 545, 28, lemon);
    text("BOARD", L + 500, y + 553, 14, lemon, signage);
    key("G/ESC", L + 590, y + 545, 28, milk);
    text("EXIT", L + 660, y + 553, 14, milk, signage);
}

void UI::multiplayerPanel(const Game& g) {
    const auto& lan = net::lan;
    const auto& node = lan.node;
    V blue = color(0x50a5ff);
    float cx = w * .5f, y = h * .5f - 310, L = cx - 330;
    rect(0, 0, w, h, ink, .52f);
    rect(L - 10, y + 10, 684, 634, color(0x080a12), .77f, 9);
    rect(L, y, 688, 634, ink, .99f, 9);
    rect(L + 9, y, 670, 8, blue);
    text("LAN MULTIPLAYER   /   SERVERLESS", L + 36, y + 30, 15, blue, micro);
    text("PLAY TOGETHER", L + 36, y + 58, 36, milk, heavy);
    string status = node.status().empty() ? string("SINGLE PLAYER") : node.status();
    if (node.role() == net::Node::JOINING) status += string("   ") + "...."[size_t(int(lan.now() * 3) % 4)];
    text(status, L + 36, y + 98, 13, node.online() ? mint : lemon, signage, 0, 600);
    const auto& hosts = lan.hosts();
    const char* choices[] = {node.active() ? "LEAVE   /   SINGLE PLAYER" : "SINGLE PLAYER", "HOST GAME",
                             "JOIN LAN GAME", "JOIN BY IP", "PLAYER NAME"};
    for (int i = 0; i < 5; i++) {
        bool active = g.mpChoice == i;
        float row = y + 132 + i * 42.f;
        bool typing = (i == 3 && g.mpTyping == 2) || (i == 4 && g.mpTyping == 1);
        rect(L + 31, row - 3, 620, 34, active ? lemon : iron, active ? 1 : .3f, 4);
        text(choices[i], L + 48, row + 9, 14, active ? ink : milk, heavy, 0, 300);
        string value;
        if (i == 2) {
            if (hosts.empty()) {
                value = "SEARCHING THE LAN" + string("...", size_t(int(lan.now() * 2) % 4));
            } else {
                const auto& hst = hosts[size_t(min(g.mpHostSpot, int(hosts.size()) - 1))];
                value = hst.name + fmt("   %d/%d   ", hst.players, net::kMaxPlayers) +
                        net::toString(hst.at, hst.at.port != net::kPort);
                if (hosts.size() > 1) value = fmt("< %d/%d >   ", g.mpHostSpot + 1, int(hosts.size())) + value;
            }
        }
        if (i == 3) value = g.mpIp + (typing ? "_" : "");
        if (i == 4) value = g.mpName + (typing ? "_" : "");
        text(value, L + 636, row + 11, 12.5f, active ? ink : typing ? lemon : steel, signage, 1, 330);
    }
    float rosterY = y + 352;
    text("IN THIS GAME", L + 36, rosterY, 12, blue, micro);
    if (node.online()) {
        int col = 0;
        for (int s = 1; s <= net::kMaxPlayers; s++) {
            const auto& peer = node.peer(s);
            if (!peer.present) continue;
            float px = L + 36 + (col % 2) * 310, py = rosterY + 24 + (col / 2) * 28;
            rect(px, py, 10, 18, playerColor(s), 1, 2);
            text(peer.name + (s == node.slot() ? "   (YOU)" : s == 1 ? "   (HOST)" : ""), px + 20, py + 2, 13,
                 milk, signage, 0, 280);
            col++;
        }
    } else {
        text("NOBODY YET   /   HOST A GAME OR JOIN ONE", L + 36, rosterY + 26, 13, steel, signage, 0, 600);
    }
    string help = g.mpTyping ? "TYPE, THEN ENTER" : g.mpChoice == 2 ? "A/D PICKS A HOST" : "SAME BUILD, SAME LAN";
    text(help, L + 36, y + 498, 12, steel, signage, 0, 600);
    key("W/S", L + 36, y + 572, 28, milk);
    text("CHOOSE", L + 115, y + 580, 14, milk, signage);
    key("ENTER", L + 250, y + 572, 28, lemon);
    text(g.mpChoice >= 3 ? "EDIT" : "GO", L + 337, y + 580, 14, lemon, signage);
    key("ESC", L + 560, y + 572, 28, milk);
    text("BACK", L + 625, y + 580, 14, milk, signage, 1);
}

void UI::lanHud(const Game& g) {
    const auto& node = net::lan.node;
    if (!node.online()) return;
    // Name tags over the other players.
    Camera cam = g.getCamera(g.pose, w / h);
    V f = unit(cam.aim - cam.eye), r = unit(cross(f, Y + rightOf(f) * cam.bank)), up = cross(r, f);
    float t = net::lan.now();
    for (int s = 1; s <= net::kMaxPlayers; s++) {
        net::Avatar a;
        if (!node.sample(s, t, a) || (a.flags & net::AV_HIDDEN)) continue;
        bool down = a.flags & net::AV_RAGDOLL;
        V head = down ? a.bones[14] + Y * .45f  // ragdoll HEAD joint
                       : a.p + Y * (a.travel == DRIVER ? 1.95f : 2.f);
        V offset = head - cam.eye;
        float depth = dot(offset, f), dist = len(a.p - g.pose.p);
        if (depth <= .5f || dist > 140.f) continue;
        float scale = h * .5f / (tanf(cam.fov * .5f * deg) * depth);
        V at(w * .5f + dot(offset, r) * scale, h * .5f - dot(offset, up) * scale);
        if (at.x < -80 || at.x > w + 80 || at.y < -40 || at.y > h + 40) continue;
        string label = node.peer(s).name + (dist > 25.f ? fmt("   %dM", int(dist)) : string());
        float size = limit(17.f - dist * .06f, 11.f, 17.f), width = signage.size(label, size) + 22;
        float fade = 1 - smooth((dist - 110.f) / 30.f);
        rect(at.x - width * .5f, at.y - size - 8, width, size + 12, ink, .78f * fade, 4);
        rect(at.x - width * .5f, at.y - 3, width, 3, playerColor(s), fade);
        text(label, at.x, at.y - size - 3, size, milk, signage, .5f, width, fade);
    }
    // Roster and session feed under the score.
    float x = 27, y = g.chainTime > 0 ? 146 : 108;
    int count = node.players();
    rect(x, y, 227, 30 + 22.f * count, ink, .88f, 8);
    rect(x, y, 6, 30 + 22.f * count, color(0x50a5ff), 1, 8);
    text(fmt("LAN   %d/%d", count, net::kMaxPlayers) + (node.role() == net::Node::HOST ? "   HOST" : ""), x + 22, y + 9,
         11.5f, color(0x50a5ff), signage);
    float row = y + 30;
    for (int s = 1; s <= net::kMaxPlayers; s++) {
        const auto& peer = node.peer(s);
        if (!peer.present) continue;
        rect(x + 22, row + 2, 8, 14, playerColor(s), 1, 2);
        text(peer.name + (s == node.slot() ? "  (YOU)" : ""), x + 38, row + 2, 12, milk, signage, 0, 180);
        row += 22;
    }
    row += 12;
    for (const auto& line : g.lanFeed) {
        float alpha = 1 - smooth((line.age - 5.f) / 1.f);
        float width = min(w * .4f, signage.size(line.text, 12.5f) + 30);
        rect(x, row, width, 26, ink, .82f * alpha, 5);
        rect(x, row, 4, 26, playerColor(line.slot), alpha, 2);
        text(line.text, x + 16, row + 7, 12.5f, milk, signage, 0, width - 24, alpha);
        row += 30;
    }
}

void UI::draw(const Game& g) {
    if (g.mode == SKYLINE) {
        rect(28, 28, 340, 79, ink, .92f, 6);
        rect(29, 28, 6, 79, lemon, 1, 6);
        text("NYC   /   SKYLINE", 53, 42, 12.5f, mint, signage);
        text(g.area, 53, 66, 21, milk, heavy, 0, 297);
        rect(w * .5f - 326, h - 59, 652, 38, ink, .88f, 7);
        text("A D   ROTATE       W S   ALTITUDE       Y   BACK TO STREET", w * .5f, h - 47, 14, milk, signage,
             .5f, 613);
        return;
    }
    if (g.mode == DIRECTORY) {
        stopsPanel(g);
        return;
    }
    if (g.mode == SUBWAY) {
        subwayPanel(g);
        return;
    }
    if (g.mode == MULTIPLAYER) {
        multiplayerPanel(g);
        return;
    }
    if (g.mode == GARAGE)
        garage(g);
    else if (g.mode == PLAYBACK)
        replay(g);
    else if (g.mode == PAUSED)
        pause(g);
    else
        play(g);
}

void renderFrame(const Game& game, WindowGL& app, const Input& keys) {
    ui.layout(app, keys);
    Pose p = game.displayPose();
    bool menu = game.mode == GARAGE, replay = game.mode == PLAYBACK,
         paused = game.mode == PAUSED || game.mode == DIRECTORY;
    Camera cam = game.getCamera(p, float(app.width) / app.height);
    if (game.mode == SKYLINE) {
        float h = game.skyHeight;
        V offset = forward(game.skyAngle) * min(358.f, h * .82f);
        V eye = p.p + Y * h - offset;
        for (int k = 0; k < 17; k++) {
            bool clear = true;
            for (int j = 0; j < 10; ++j) {
                V ray = mix(eye, p.p + Y * 126.f, .051f * j);
                if (ny.obstacle(ray, 1.f, ray.y - 66.f)) {
                    clear = false;
                    break;
                }
            }
            if (clear) break;
            eye.y += 15;
        }
        cam = {eye, p.p + Y * min(114.f, h * .28f), 59};
    }
    if (game.mode == SUBWAY) {
        // Ride the camera down the stairs into the hall, then hold on the platform.
        float t = smooth(game.subwayDepth);
        cam.eye = mix(cam.eye, subwayEye(), t);
        cam.aim = mix(cam.aim, subwayAim(), t);
        cam.fov = mix(cam.fov, 63.f, t);
    }
    if (game.mode == RIDE && game.gaze > .001f && !p.skeleton) {
        V f = forward(game.cameraYaw);
        V eye = p.p + Y * 1.49f - f * 1.71f + rightOf(f) * 1.25f;
        eye = mix(p.p + Y * 1.49f, eye, Game::clearPath(p.p + Y * 1.49f, eye));
        cam.eye = mix(cam.eye, eye, game.gaze);
        cam.aim = mix(cam.aim, eye + f * 2.31f + Y * 3.6f, game.gaze);
        cam.fov = mix(cam.fov, 76.f, game.gaze);
    }
    out = &actor;
    drawDroppedRide(p, game.bike);
    drawImpacts(p, game.blood);
    if (p.travel == DRIVER) {
        car(p.p, forward(p.yaw), p.vehicleType, p.chassis, p.time, false, p.braking, 0, 0, false, p.paint);
    } else {
        // In a LAN session the local rider wears their slot colour too.
        riderTint(net::lan.node.online() && !menu ? net::lan.node.slot() : 0);
        drawBike(p, game.bike, menu);
        riderTint(0);
    }
    animateStreet(p, cam, float(app.width) / app.height, menu ? .36f : 0, renderer.sun);
    renderer.render(cam, p, app.width, app.height, menu ? .36f : 0,
                    menu     ? 5.5f
                    : replay ? 2.96f
                    : paused ? 9.f
                             : 0,
                    menu, paused);
    ui.draw(game);
    renderer.hud(ui.w, ui.h);
}
