#pragma once
#include "lighting/Light.h"
#include "mesh/Mesh.h"
#include "view/MeshFrame.h"

// Flat (per-polygon) lighting stage.
// Runs in world space, after localToWorld and before worldToCamera.
// Writes one lit ARGB color per triangle into frame.litColors[].
// Only processes triangles that are still marked visible in frame.triVisible[].
namespace LightingStage {

// Flat (per-polygon) lighting. Writes one color per triangle into frame.litColors[].
void computeFlatLighting(const Mesh& mesh, MeshFrame& frame,
                         const Light* lights, int numLights);

// Gouraud (per-vertex) lighting. Writes three colors per triangle into frame.vertLitColors[]
// using layout [3*i+0/1/2]. Requires frame.worldVertNormals to be populated (done by localToWorld).
void computeGouraudLighting(const Mesh& mesh, MeshFrame& frame,
                            const Light* lights, int numLights);

} // namespace LightingStage
