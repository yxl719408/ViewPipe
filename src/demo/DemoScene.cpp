#include "demo/DemoScene.h"
#include "raster/Raster3D.h"
#include "view/MeshPipeline.h"
#include "mesh/OBJLoader.h"
#include <cmath>

void DemoScene::init() {
    // --- UVN camera: look-at style ---
    cameraUVN.model    = CameraModel::UVN;
    cameraUVN.position = { 80.f, 90.f, -130.f };
    cameraUVN.target   = { 30.f,  25.f,   20.f };
    cameraUVN.worldUp  = {  0.f,   1.f,    0.f };
    cameraUVN.fovY     = 60.f;
    cameraUVN.nearZ    = 5.f;
    cameraUVN.farZ     = 2000.f;

    // --- Euler camera: same viewpoint, yaw/pitch derived from UVN direction ---
    // From viewFromYawPitch: fwd = { sin(yaw)*cos(pitch), -sin(pitch), cos(yaw)*cos(pitch) }
    // So: pitch = asin(-dir.y),  yaw = atan2(dir.x, dir.z)
    Vec3 dir = (cameraUVN.target - cameraUVN.position).normalized();
    cameraEuler.model    = CameraModel::Euler;
    cameraEuler.position = cameraUVN.position;
    cameraEuler.pitch    = asinf(-dir.y);
    cameraEuler.yaw      = atan2f(dir.x, dir.z);
    cameraEuler.fovY     = cameraUVN.fovY;
    cameraEuler.nearZ    = cameraUVN.nearZ;
    cameraEuler.farZ     = cameraUVN.farZ;

    LoadMeshOBJ(meshes[0], "data/tower.obj");
    worldPos[0] = { 0.f, 0.f, 0.f };

    LoadMeshOBJ(meshes[1], "data/tank.obj");
    worldPos[1] = { 80.f, 0.f, 30.f };
}

void DemoScene::render(RasterBuffer& buf, int w, int h) {
    buf.clear(0xFF111111);
    Camera& cam = activeCamera();
    pipeline.build(cam, w, h);

    // Reference grid (10 cells × 10 units = 100-unit half-extent) and axes
    // Reference grid: 10 cells * 10 units = 100-unit half-extent, plus axes.
    Raster3D::drawGrid(buf, pipeline, 10, 10.f, 0xFF2A2A2A);
    Raster3D::drawAxis(buf, pipeline, 20.f);

    // Render each mesh through the full pipeline
    for (int i = 0; i < kMeshCount; i++) {
        if (meshes[i].num_vertices == 0) continue;

        // Stage 1: local -> world
        MeshPipeline::localToWorld(meshes[i], worldPos[i], frames[i]);

        // Stage 2: world -> camera
        MeshPipeline::worldToCamera(frames[i], pipeline.view);

        // Stage 3: frustum cull (object level, early exit)
        if (MeshPipeline::frustumCull(
                frames[i], worldPos[i], pipeline.view,
                meshes[i].max_radius,
                pipeline.nearZ, pipeline.farZ,
                pipeline.viewDistH, pipeline.viewplaneW, pipeline.viewplaneH))
            continue;

        // Stage 4: backface cull (per triangle, world space)
        // For wireframe preview: cull double-sided faces too, for cleaner silhouette.
        MeshPipeline::backfaceCull(meshes[i], frames[i], cam.position, false);

        // Stage 5: project to screen (dispatches on pipeline.projMode)
        //   ViewPlaneThenScreen -> cameraToViewPlane + viewPlaneToScreen
        //   ModernClipNDC       -> cameraToScreenNDC
        MeshPipeline::projectToScreen(meshes[i], frames[i], pipeline);

        // Stage 6: draw visible wireframe triangles
        MeshPipeline::drawWireframe(buf, meshes[i], frames[i]);
    }
}
