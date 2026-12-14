#pragma once

// Streamed Midtown skyline sectors and street-level detail.

#include "core/math.h"
#include "render/mesh.h"
#include "world/metro.h"

struct Detail {
    V p, f;
    float w, h;
    int id, seed;
};

struct Sector {
    Mesh shell, detail;
    vector<Detail> fronts;
    vector<int> furniture;
    bool loaded = false;
};

struct Skyline {
    static constexpr int W = 51, H = 42;
    vector<Sector> areas;
    size_t vertices = 0;
    int count = 0;
    static int col(float x) { return std::clamp(int((x + 960) / 96), 0, W - 1); }
    static int row(float z) { return std::clamp(int(-z / 96), 0, H - 1); }
    Sector& tile(V p) { return areas[col(p.x) + row(p.z) * W]; }
    void atPoint(V p) { out = &tile(p).shell; }
    void upload();
    void buildDetail(Sector& t);
    void prepare(V p);
    void draw(V p, V eye, V f, int pass);
    void place(V p, V f, int what, int seed, string lines = {}) {
        tile(p).furniture.push_back(ny.props.size());
        ny.props.push_back({p, f, what, seed, lines});
    }
    void make();
};

// Survey overhead footprints include entrance canopies and sidewalk sheds.
// Rendered from a bare footprint they hang in the air, so the flat, low ones
// are skipped; decks, viaducts and planted roofs still draw.
inline bool overheadStructure(const Parcel& s) {
    return s.type == 5 && !(s.h - s.baseY < 1.5f && s.baseY < 5.5f);
}

extern Skyline skyline;
