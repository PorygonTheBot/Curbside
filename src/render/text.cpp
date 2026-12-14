#include "render/text.h"

#include <cstring>

const char* glyph(char k) {
    switch (k) {
    case 'A':
        return "090220406269 0565";
    case 'B':
        return "09005061635404 5465685909";
    case 'C':
        return "62615010010819596867";
    case 'D':
        return "09004062674909";
    case 'E':
        return "60000969 0454";
    case 'F':
        return "600009 0454";
    case 'G':
        return "6261501001081959686434";
    case 'H':
        return "0009 6069 0464";
    case 'I':
        return "0009";
    case 'J':
        return "606859190807 2060";
    case 'K':
        return "0009 0660 2469";
    case 'L':
        return "000969";
    case 'M':
        return "0900356069";
    case 'N':
        return "09006960";
    case 'O':
        return "100108195968615010";
    case 'P':
        return "09005061635404";
    case 'Q':
        return "100108194968615010 3679";
    case 'R':
        return "09005061635404 3469";
    case 'S':
        return "6261501001031454656859190807";
    case 'T':
        return "0060 3039";
    case 'U':
        return "000819596860";
    case 'V':
        return "003960";
    case 'W':
        return "0009356960";
    case 'X':
        return "0069 6009";
    case 'Y':
        return "003560 3539";
    case 'Z':
        return "00600969";
    case '0':
        return "100108195968615010";
    case '1':
        return "023039 0969";
    case '2':
        return "02011050616355070969";
    case '3':
        return "005061635424 5465685909";
    case '4':
        return "400666 5059";
    case '5':
        return "6000045465685909";
    case '6':
        return "50200208195968655404";
    case '7':
        return "006029";
    case '8':
        return "100103145463615010 1405081959686554";
    case '9':
        return "09596861501001031464";
    case '-':
        return "0454";
    case '+':
        return "0464 3137";
    case '.':
        return "0809";
    case ',':
        return "1809";
    case '/':
        return "0960";
    case ':':
        return "0203 0708";
    case '>':
        return "006409";
    case '<':
        return "600469";
    case '!':
        return "0005 0809";
    case '*':
        return "0167 0761 3038";
    case '=':
        return "0262 0666";
    case '"':
        return "0002 3032";
    case 39:
        return "0002";
    case '(':
        return "40020749";
    case ')':
        return "00626709";
    case '&':
        return "69552401104051430819295862";
    default:
        return "";
    }
}

float letterWidth(char k) {
    if (strchr("I!.:,", k)) return 0;
    if (k == ' ') return 3;
    if (k == '"') return 3;
    if (k == 39) return 0;
    return 6;
}

float Type::size(const string& s, float h) const {
    float w = -space;
    for (char k : s) w += letterWidth(k) + weight + space;
    return w * width * h / (9 + weight);
}

void label(string s, V p, float w, float h, V c, int mat, Type ty) {
    float scale = h / (9 + ty.weight), sx = min(w / ty.size(s, 1), h) * ty.width / (9 + ty.weight);
    float mid = ty.size(s, 1) * (9 + ty.weight) / ty.width * .5f;
    auto point = [&](V a) {
        return p + V((a.x - mid) * sx + (h * .5f - a.y * scale) * ty.slant, h * .5f - a.y * scale);
    };
    letters(s, ty, [&](V a, V b, V u, V v) { quad(point(a), point(v), point(u), point(b), c, mat, Z); });
}
