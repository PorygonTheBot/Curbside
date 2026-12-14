#pragma once

// Decoded NYC survey data: parcels, streets, furnishings and lookups.

#include "core/math.h"
#include "world/layout.h"

struct GeoReader {
    vector<unsigned char> data;
    size_t cursor = 0;
    GeoReader();
    int byte() { return data.at(cursor++); }
    int u16() {
        int a = byte();
        return a + (byte() << 8);
    }
    int u32() {
        int a = u16();
        return a + (u16() << 16);
    }
    V point() {
        float x = u16() / 12.f - 1200;
        return {x, 0, -u16() / 12.f};
    }
    string name();
};

struct Parcel {
    int type = 0, bin = 0, year = 0;
    float h = 0, baseY = 0;
    V lo = {1e5f, 0, 1e5f}, hi = -lo;
    vector<V> pt;
    vector<unsigned> ends;
    vector<unsigned short> tris;
    void add(V v);
    template <typename Fn> void edges(Fn callback) const {
        unsigned start = 0;
        for (unsigned end : ends) {
            for (unsigned i = start; i < end; ++i) callback(pt[i], pt[(i + 1 == end) ? start : i + 1]);
            start = end;
        }
    }
    bool inside(V p, float r = 0) const;
};

struct Avenue {
    V a, b, f;
    float width;
    bool two;
    string name;
};

struct Furnishing {
    V p, f;
    int style, seed;
    string lines;
};

struct MTCell {
    vector<int> land, sidewalk, buildings, parks, props, lanes;
};

struct Metro {
    static constexpr int W = 130, H = 104;
    vector<MTCell> grid;
    vector<Parcel> shapes;
    vector<Avenue> lanes;
    vector<Furnishing> props;
    vector<vector<V>> cycles;
    vector<std::pair<V, V>> walks, shore;
    vector<Block> solids;
    vector<std::pair<V, int>> trees;
    vector<std::pair<V, string>> stairs;
    bool ready = false;
    static int col(float x) { return std::clamp(int((x + 1050) / 38), 0, W - 1); }
    static int row(float z) { return std::clamp(int(-z / 38), 0, H - 1); }
    const MTCell& cell(V p) const { return grid[row(p.z) * W + col(p.x)]; }
    template <typename Fn> void index(V a, V b, float r, Fn insert) {
        for (int i = row(max(a.z, b.z) + r); i <= row(min(a.z, b.z) - r); i++)
            for (int j = col(min(a.x, b.x) - r); j <= col(max(a.x, b.x) + r); j++) insert(grid[i * W + j]);
    }
    bool match(V p, const vector<int>& ids, float r = 0, float minHeight = -1) const;
    bool land(V p) const {
        if (p.z >= -179.02f && p.z <= -129.f && p.x >= -112 && p.x <= 132) return true;
        return ready && p.z < -178 && match(p, cell(p).land);
    }
    bool pavement(V p) const;
    bool edge(V p, float r) const {
        return land(p) && (r == 0 || (land(p - X * r) && land(p + X * r) && land(p + Z * r) && land(p - Z * r)));
    }
    bool obstacle(V p, float r, float top) const;
    void solidAt(V p, float w, float d, float height);
    int nearRoad(V p, float range = 52.f) const;
    void load();
};

extern Metro ny;

inline bool midtown(V p) {
    return p.z < -134;
}

inline bool overWater(V p) {
    return !midtown(p) && p.x < eastBank && p.x > westBank;
}

bool withinWorld(V p, float radius = 0);

inline float deck(float x) {
    float v = sinf(PI * limit((x - westBank) / (eastBank - westBank)));
    return 6.8f * v * v;
}

inline float slopeAngle(V p, V f) {
    if (midtown(p)) return 0;
    return atanf((deck(p.x + f.x) - deck(p.x - f.x)) * .5f);
}
