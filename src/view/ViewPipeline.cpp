#include "view/ViewPipeline.h"
#include "math/MathUtil.h"
#include <cmath>

void ViewPipeline::build(const Camera& cam, int screenW, int screenH) {
    // --- view matrix ---
    if (cam.model == CameraModel::UVN)
        view = MathUtil::viewFromUVN(cam.position, cam.target, cam.worldUp);
    else
        view = MathUtil::viewFromYawPitch(cam.position, cam.yaw, cam.pitch);

    // --- projection matrix ---
    float aspect = (screenH > 0) ? static_cast<float>(screenW) / screenH : 1.f;
    if (cam.orthographic) {
        float h = cam.orthoSize;
        float w = h * aspect;
        proj = MathUtil::orthoLH(w * 2.f, h * 2.f, cam.nearZ, cam.farZ);
    } else {
        proj = MathUtil::perspectiveLH(MathUtil::toRad(cam.fovY), aspect, cam.nearZ, cam.farZ);
    }

    // --- derived quantities for the mesh pipeline ---
    nearZ      = cam.nearZ;
    farZ       = cam.farZ;
    vpW        = static_cast<float>(screenW);
    vpH        = static_cast<float>(screenH);
    viewplaneW = 2.f;
    viewplaneH = 2.f / aspect;
    if (cam.orthographic) {
        viewDist  = 1.f;   // ortho: treat focal lengths as 1 (no perspective divide)
        viewDistH = 1.f;
    } else {
        viewDist  = 0.5f * viewplaneW / tanf(MathUtil::toRad(cam.fovY) * 0.5f);
        viewDistH = viewDist / aspect;
    }
}

bool ViewPipeline::worldToScreen(const Vec3& world, int screenW, int screenH, Vec2& outScreen) const {
    // Step 1: world -> view space
    Vec3 vp = view.transformPoint(world);

    // Step 2: view -> clip space (homogeneous, no divide yet)
    float cx, cy, cz, cw;
    proj.transformH(vp, cx, cy, cz, cw);

    // cw == z_view in LH projection; <= 0 means behind the camera.
    if (cw <= 0.f) return false;

    // Step 3: perspective divide -> NDC  (x,y in [-1,1])
    float invW = 1.f / cw;
    float ndcX =  cx * invW;
    float ndcY =  cy * invW;

    // Step 4: NDC -> screen pixels; alpha/beta maps NDC +/-1 to pixel range.
    //   alpha*(1+ndcX) maps ndcX in [-1,1] -> [0, screenW-1]
    //   beta*(1-ndcY)  maps ndcY in [-1,1] -> [0, screenH-1]  (Y flipped)
    float alpha = 0.5f * static_cast<float>(screenW) - 0.5f;
    float beta  = 0.5f * static_cast<float>(screenH) - 0.5f;
    outScreen.x = alpha + alpha * ndcX;
    outScreen.y = beta  - beta  * ndcY;

    return true;
}
