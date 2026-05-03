#pragma once
#include "math/Vec3.h"
#include <vector>

// Per-frame working buffer for a single Mesh instance.
// Each stage of MeshPipeline reads from and writes to this struct.
struct MeshFrame {
    std::vector<Vec3> worldVerts;   // Stage 1:  local  -> world
    std::vector<Vec3> cameraVerts;  // Stage 2:  world  -> camera
    std::vector<Vec3> viewPlaneVerts;  // Stage 5a: camera -> view-plane coords (ViewPlaneThenScreen only)
    std::vector<Vec3> screenVerts;  // Stage 5b: perspective / NDC -> screen pixels (x,y), z = cam-z

    std::vector<bool> triVisible;   // per-triangle: false = backfaced or behind near plane
    bool culled = false;            // true = entire object frustum-culled, skip drawing
};
