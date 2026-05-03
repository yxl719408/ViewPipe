#pragma once
#include "Camera.h"
#include "math/Vec2.h"
#include "math/Vec3.h"
#include "math/Vec4.h"
#include "math/Mat4.h"

#include <cstdint>
#include <vector>

// Selects which camera->screen projection path MeshPipeline::projectToScreen uses.
//
//  ViewPlaneThenScreen -- two-step direct formula:
//      Stage 5a  cameraToViewPlane : xp = viewDistH*x/z,  yp = viewDistH*y*aspect/z
//      Stage 5b  viewPlaneToScreen : sx = alpha*(1+xp),    sy = beta*(1-yp)
//
//  ModernClipNDC -- projection-matrix, single step:
//      proj.transformH -> clip coords -> /w -> NDC -> screen
//      (identical result for vertices inside the frustum)
//
enum class ProjectionMode {
    ViewPlaneThenScreen,
    ModernClipNDC
};

struct ViewPipeline {
    Mat4  view;   // world -> camera (view) space
    Mat4  proj;   // view space -> clip space

    // Derived quantities computed in build(), used by the mesh pipeline stages.
    float viewDist;     // vertical focal length: 1/tan(fovY/2), calibrated to Y
    float viewDistH;    // horizontal focal length: viewDist / aspect  (focal length along the wider screen axis)
    float viewplaneW;   // normalized view plane width  (always 2.0)
    float viewplaneH;   // normalized view plane height (2.0 / aspectRatio)
    float vpW, vpH;     // screen viewport pixel dimensions (float)
    float nearZ;
    float farZ;

    ProjectionMode projMode = ProjectionMode::ViewPlaneThenScreen;

    // Call once per frame before any draw calls.
    void build(const Camera& cam, int screenW, int screenH);

    // Project world point to screen pixel via the full projection matrix.
    // Returns false if the point is behind the camera (clip.w <= 0).
    // outScreen: (0,0) = top-left pixel, x grows right, y grows down.
    bool worldToScreen(const Vec3& world, int screenW, int screenH, Vec2& outScreen) const;
};
