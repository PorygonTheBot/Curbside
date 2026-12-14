#pragma once

// Car body meshes, dent skinning and instanced car drawing.

#include <memory>

#include "core/math.h"
#include "platform/gl.h"
#include "render/mesh.h"
#include "vehicles/softbody.h"

// Loft the doors, fenders and roof around actual openings for the tires.
// The more expensive trim is cached in vehicle space for cars near the viewer.
struct Silhouette {
    unsigned paint;
    float belt, roof, rearPost, frontPost, rearGlass, frontGlass, crown;
};

inline const Silhouette silhouettes[] = {{0xffaf16, .96f, 1.48f, -1.58f, 1.19f, -1.04f, .69f, .735f},
                                  {0xab3744, .91f, 1.39f, -1.57f, 1.28f, -.89f, .55f, .703f},
                                  {0x24416c, .99f, 1.46f, -1.49f, 1.11f, -1.07f, .62f, .75f},
                                  {0xeae1c9, 1.04f, 1.99f, -2.18f, 1.46f, -2.12f, .87f, .847f},
                                  {0xec261a, .878f, 1.303f, -1.76f, 1.22f, -.935f, .422f, .687f},
                                  {0x17766b, .959f, 1.57f, -2.08f, 1.22f, -1.86f, .62f, .766f},
                                  {0x162a44, .958f, 1.462f, -1.58f, 1.16f, -1.05f, .63f, .73f},
                                  {0xf3f1ea, 1.04f, 2.08f, -2.18f, 1.42f, -2.12f, .87f, .858f},
                                  {0xd8d6cf, 1.08f, 2.16f, -2.2f, 1.5f, -2.16f, .84f, .86f},
                                  {0xd9d4c6, .97f, 1.56f, -1.04f, 1.18f, -.84f, .58f, .73f},
                                  {0xd8322a, .86f, .93f, -.5f, 1.1f, -.44f, .54f, .6f}};

// Paint variants per body (#27). Single-colour bodies (taxis, police,
// ambulances) always read as themselves; everything else picks from a
// palette chosen for its role.
inline int paintChoices(int kind) {
    switch (kind) {
    case TAXI:
    case PATROL:
    case MOTORCOP:
    case AMBULANCE:
        return 1;
    case VAN:
    case TRUCK:
        return 3;
    case SPORTBIKE:
    case CRUISER:
        return 1;
    default:
        return 4;
    }
}

inline unsigned paintAt(int kind, int variant) {
    static constexpr unsigned racing[] = {0xec261a, 0x1b70fe, 0xf2c21a, 0x22232b};
    static constexpr unsigned convertibles[] = {0xf5f1e6, 0xd8322a, 0x2f78c4, 0xe9b93a};
    static constexpr unsigned sedans[] = {0xab3744, 0x8a8f8f, 0x5a6b5a, 0xb0a48c};
    static constexpr unsigned towncars[] = {0x24416c, 0x111318, 0x9aa2a8, 0x5c2a2e};
    static constexpr unsigned wagons[] = {0x17766b, 0x6a7b4f, 0x9c6b45, 0x4a566b};
    static constexpr unsigned vans[] = {0xeae1c9, 0x9ea3a5, 0x6b4a33};
    static constexpr unsigned trucks[] = {0xd8d6cf, 0xa63b2f, 0x2f4f7a};
    static constexpr unsigned pickups[] = {0xd9d4c6, 0x8b8474, 0x6d7378, 0x8c4b3f};
    int v = variant < 0 ? 0 : variant;
    switch (kind) {
    case TAXI: return 0xffaf16;
    case PATROL: return 0x162a44;
    case MOTORCOP: return 0x162a44;
    case AMBULANCE: return 0xeae1c9;
    case COUPE: return racing[v % 4];
    case CONVERTIBLE: return convertibles[v % 4];
    case SEDAN: return sedans[v % 4];
    case TOWNCAR: return towncars[v % 4];
    case WAGON: return wagons[v % 4];
    case VAN: return vans[v % 3];
    case TRUCK: return trucks[v % 3];
    case PICKUP: return pickups[v % 4];
    default: return silhouettes[shellIndex(kind)].paint;
    }
}

inline const Silhouette& silhouetteOf(int kind) {
    return silhouettes[shellIndex(kind)];
}

// Keep vehicle parts in local coordinates on the GPU. An instance is just
// four vec3s, including the moving hub or suspension transform. All three
// render passes reuse the same compact placement buffers.
struct VehiclePart : Mesh {
    GLuint placement = 0;
    vector<Basis> poses;
    static inline vector<VehiclePart*> batches;
    void queue() {
        if (poses.empty()) batches.push_back(this);
        poses.push_back(base);
    }
    void prepare();
    static void drawAll();
    static void finish() {
        for (auto* part : batches) part->poses.clear();
        batches.clear();
    }
};

// Resting dents share immutable snapshots with replay. Reuse the skinned
// local mesh until the cage or light/detail variant changes. The fixed
// pool keeps a long crash replay from retaining every intermediate shape.
struct BentPanel {
    const VehiclePart* shell = nullptr;
    std::shared_ptr<const Offsets> dent;
    VehiclePart panel;
    uint64_t age = 0;
};

void queueBent(const VehiclePart& source, const std::shared_ptr<const Offsets>& dent);

template <class BuildMesh> void instance(VehiclePart& source, BuildMesh build, const Chassis* rig = nullptr) {
    if (!source.vao) {
        Basis frame = base;
        Mesh* dst = out;
        base = {};
        out = &source;
        build();
        base = frame;
        out = dst;
        // Only car shells need their original vertices for later cage deformation.
        source.upload(false, rig != nullptr);
    }
    if (rig && rig->dent)
        queueBent(source, rig->dent);
    else
        source.queue();
}

void car(V p, V dir, int kind, const Chassis& rig, float time, bool chase = false, bool braking = false,
         float distance = 0, float door = 0, bool swat = false, int paint = 0);
