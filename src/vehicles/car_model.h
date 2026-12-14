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
                                  {0xf3f1ea, 1.04f, 2.08f, -2.18f, 1.42f, -2.12f, .87f, .858f}};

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
         float distance = 0, float door = 0, bool swat = false);
