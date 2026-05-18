#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "view/Camera.h"
#include "view/ViewPipeline.h"
#include "view/MeshFrame.h"
#include "view/CameraController.h"
#include "mesh/Mesh.h"
#include "math/Mat4.h"
#include "math/Vec2.h"
#include "raster/RasterBuffer.h"

// ---------------------------------------------------------------------------
// Demo scene: 4 procedural objects showcasing all new rendering features.
//
//  0 – Ground plane  : dual-texture (checker base x lightmap, Modulate blend)
//  1 – Cube          : opaque, single checker texture, selectable / translatable
//  2 – Sphere        : semi-transparent (alpha=0.5), Gouraud, painter-sort pass
//  3 – Pyramid       : opaque, animated Y-rotation, local-coord gizmo demo
// ---------------------------------------------------------------------------
struct DemoScene {
    static constexpr int kMeshCount = 4;

    Camera           camera;
    CameraController camCtrl;
    ViewPipeline     pipeline;

    Mesh      meshes[kMeshCount];
    Vec3      worldPos[kMeshCount];
    float     worldRotY[kMeshCount];  // per-object Y-axis rotation (radians)
    float     objectAlpha[kMeshCount];
    Mat4      worldMats[kMeshCount];  // rebuilt each frame from pos + rotY
    MeshFrame frames[kMeshCount];

    // Selection state
    int  selectedIdx = -1;  // -1 = none selected
    int  gizmoMode   = 0;   // 0=Translate, 1=Rotate, 2=Scale
    bool localSpace  = false;

    // Gizmo drag state
    int   dragAxis     = -1;  // 0=X, 1=Y, 2=Z, -1=none
    int   dragStartX   = 0, dragStartY = 0;
    Vec3  dragStartPos = {};
    Vec2  gizmoScreen[3];  // projected axis-tip screen positions (updated each frame)
    bool  gizmoValid   = false;

    float elapsedSec = 0.f;  // cumulative time (for animation)
    int   screenW    = 0;
    int   screenH    = 0;

    void init();
    void tick(float dt);
    void render(RasterBuffer& buf, int w, int h);

    // Win32 input routing
    void onMouseDown(int btn, int mx, int my);
    void onMouseUp  (int btn, int mx, int my);
    void onMouseMove(int mx, int my);
    void onWheel    (float delta);
    void onKeyDown  (WPARAM vk);
    void onKeyUp    (WPARAM vk);

    // GDI text HUD (call after Win32Gdi::present)
    void drawHUD(HDC dc) const;

private:
    void buildWorldMats();
    void runPipeline(int idx);       // pipeline stages 1-5 for one object
    int  pickObject(int mx, int my) const;
    int  pickGizmoAxis(int mx, int my) const;
    void drawGizmo(RasterBuffer& buf);
};
