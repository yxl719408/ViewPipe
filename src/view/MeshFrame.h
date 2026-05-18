#pragma once
#include "math/Vec3.h"
#include <cstdint>
#include <vector>

// Per-frame working buffer for a single Mesh instance.
// Each stage of MeshPipeline reads from and writes to this struct.
struct MeshFrame {
    std::vector<Vec3> worldVerts;      // Stage 1:  local  -> world
    std::vector<Vec3> cameraVerts;     // Stage 2:  world  -> camera
    std::vector<Vec3> viewPlaneVerts;  // Stage 5a: camera -> view-plane coords (ViewPlaneThenScreen only)
    std::vector<Vec3> screenVerts;     // Stage 5b: perspective / NDC -> screen pixels (x,y), z = cam-z

    // Per-triangle face normals in world space (unit vectors).
    // Computed at the end of localToWorld, reused by LightingStage.
    std::vector<Vec3> faceNormals;

    // Per-vertex normals in world space (unit vectors), one per mesh vertex.
    // Copied from Mesh::vertexNormals in localToWorld (translation doesn't affect normals).
    std::vector<Vec3> worldVertNormals;

    // Per-triangle lit color (ARGB). Written by LightingStage::computeFlatLighting,
    // read by drawFlat. Indexed by triangle index.
    std::vector<uint32_t> litColors;

    // Per-triangle, per-vertex lit colors for Gouraud shading (ARGB).
    // Layout: [3*i+0], [3*i+1], [3*i+2] are the three vertex colors of triangle i.
    // Written by LightingStage::computeGouraudLighting, read by drawGouraud.
    std::vector<uint32_t> vertLitColors;

    std::vector<bool> triVisible;   // per-triangle: false = backfaced or behind near plane
    bool culled = false;            // true = entire object frustum-culled, skip drawing
};
