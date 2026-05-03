#pragma once
#include "view/Camera.h"
#include "view/ViewPipeline.h"
#include "view/MeshFrame.h"
#include "mesh/Mesh.h"
#include "raster/RasterBuffer.h"
#include "math/Vec3.h"

struct DemoScene {
    Camera       cameraUVN;    // look-at camera  (press C to toggle)
    Camera       cameraEuler;  // yaw/pitch camera (press C to toggle)
    int          activeCamIdx = 0;   // 0 = UVN, 1 = Euler
    ViewPipeline pipeline;

    static constexpr int kMeshCount = 2;
    Mesh      meshes[kMeshCount];
    Vec3      worldPos[kMeshCount];
    MeshFrame frames[kMeshCount];

    Camera& activeCamera() {
        return activeCamIdx == 0 ? cameraUVN : cameraEuler;
    }

    // Load PLG assets and configure both cameras. Call once before the render loop.
    void init();

    // Render one frame into buf (already allocated to w x h pixels).
    void render(RasterBuffer& buf, int w, int h);
};
