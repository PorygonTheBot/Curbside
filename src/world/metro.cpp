#include "world/metro.h"

#include "data/nyc_data.h"

GeoReader::GeoReader() {
    unsigned word = 0;
    int bits = 0;
    for (auto chunk = nycData; *chunk; ++chunk)
        for (auto s = *chunk; *s && *s != '='; ++s) {
            int c = *s;
            word = (word << 6) + (c >= 'a'   ? c - 'a' + 26
                                  : c >= 'A' ? c - 'A'
                                  : c >= '0' ? c - '0' + 52
                                  : c == '+' ? 62
                                             : 63);
            bits += 6;
            if (bits >= 8) {
                bits -= 8;
                data.push_back((word >> bits) & 255u);
            }
        }
}

string GeoReader::name() {
    int n = byte();
    string t;
    while (n--) t += char(byte());
    return t;
}

void Parcel::add(V v) {
    lo.x = min(lo.x, v.x);
    hi.x = max(hi.x, v.x);
    lo.z = min(lo.z, v.z);
    hi.z = max(hi.z, v.z);
    pt.push_back(v);
}

bool Parcel::inside(V p, float r) const {
    if (p.x < lo.x - r || p.x > hi.x + r || p.z < lo.z - r || p.z > hi.z + r) return false;
    bool in = false, near = false;
    edges([&](V a, V b) {
        if ((a.z > p.z) != (b.z > p.z) && p.x < a.x + (b.x - a.x) * (p.z - a.z) / (b.z - a.z)) in = !in;
        if (r > 0) {
            V d = b - a, v = p.flat() - a;
            v -= d * limit(dot(v, d) / max(1e-8f, dot(d, d)));
            near |= dot(v, v) < r * r;
        }
    });
    return in || near;
}

Metro ny;

bool Metro::match(V p, const vector<int>& ids, float r, float minHeight) const {
    for (int id : ids)
        if (shapes[id].h > minHeight && shapes[id].inside(p, r)) return true;
    return false;
}

bool Metro::pavement(V p) const {
    if (p.z >= -179.02f)
        return abs(p.x - 24) > 10 && abs(p.x + 24) > 8 && abs(p.x - 88) > 8 && abs(p.x + 88) > 8;
    return match(p, cell(p).sidewalk);
}

bool Metro::obstacle(V p, float r, float top) const {
    const auto& c = cell(p);
    for (int id : c.props) {
        const auto& b = solids[id];
        if (b.top > top && abs(p.x - b.p.x) < b.w + r && abs(p.z - b.p.z) < b.d + r) return true;
    }
    return match(p, c.buildings, r, top);
}

void Metro::solidAt(V p, float w, float d, float height) {
    int id = solids.size();
    solids.push_back({p.flat(), w * .5f, d * .5f, height});
    index(p, p, max(w, d) * .5f + 5, [&](MTCell& c) { c.props.push_back(id); });
}

int Metro::nearRoad(V p, float range) const {
    int best = -1;
    float d2 = range * range;
    for (int i : cell(p).lanes) {
        auto& a = lanes[i];
        V d = a.b - a.a, v = (p - a.a).flat();
        v -= d * limit(dot(v, d) / max(.0001f, dot(d, d)));
        if (dot(v, v) < d2) {
            d2 = dot(v, v);
            best = i;
        }
    }
    return best;
}

void Metro::load() {
    GeoReader r;
    grid.resize(W * H);
    while (int type = r.byte()) {
        int num = r.u16(), vertices = r.u16(), tn = r.u16(), id = shapes.size();
        Parcel s;
        s.type = type;
        if (type == 3 || type == 5) {
            s.h = r.u16() * .1f;
            s.year = r.u16();
            s.bin = r.u32();
            if (type == 5) s.baseY = r.u16() * .1f;
        }
        s.pt.reserve(vertices);
        for (int j = 0; j < num; j++) {
            int n = r.u16();
            while (n--) s.add(r.point());
            s.ends.push_back(s.pt.size());
        }
        for (int t = 0; t < tn * 3; t++) s.tris.push_back(r.u16());
        if (type != 5)
            index(s.lo, s.hi, type == 3 ? 5 : .05f, [&](MTCell& c) {
                (type == 1   ? c.land
                 : type == 2 ? c.sidewalk
                 : type == 3 ? c.buildings
                             : c.parks)
                    .push_back(id);
            });
        shapes.push_back(std::move(s));
    }
    while (int n = r.u16()) {
        V p = r.point();
        for (int j = 1; j < n; j++) {
            V q = r.point();
            shore.emplace_back(p, q);
            p = q;
        }
    }
    while (int n = r.u16()) {
        float width = r.byte() * .125f;
        bool two = r.byte();
        auto name = r.name();
        if (name == "AVE OF THE AMERICAS") name = "6 AVE";
        V a = r.point();
        for (int j = 1; j < n; j++) {
            V b = r.point();
            if (len(b - a) > .1f) {
                int id = lanes.size();
                lanes.push_back({a, b, unit(b - a), width, two, name});
                index(a, b, 55, [&](MTCell& c) { c.lanes.push_back(id); });
            }
            a = b;
        }
    }
    while (int n = r.u16()) {
        cycles.emplace_back();
        while (n--) cycles.back().push_back(r.point());
    }
    for (int n = r.u16(); n; --n) {
        V a = r.point();
        walks.emplace_back(a, r.point());
    }
    for (int n = r.u16(); n; --n) {
        V a = r.point();
        trees.emplace_back(a, r.byte());
    }
    for (int n = r.u16(); n; --n) {
        V a = r.point();
        stairs.emplace_back(a, r.name());
    }
    if (r.cursor != r.data.size()) std::abort();
    ready = true;
}

bool withinWorld(V p, float radius) {
    if (midtown(p)) return ny.edge(p, radius);
    if (p.z < -129 && p.x >= eastBank + radius && p.x <= eastEnd - radius) return true;
    if (p.x < westEnd + radius || p.x > eastEnd - radius || abs(p.z) > limitZ - radius) return false;
    if (p.x < eastBank + radius && p.x > westBank - radius && abs(p.z - crossing) > 10.48f - radius) return false;
    return true;
}
