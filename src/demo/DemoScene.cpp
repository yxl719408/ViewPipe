#include "demo/DemoScene.h"
#include "raster/Raster2D.h"
#include "raster/Raster3D.h"
#include "view/MeshPipeline.h"
#include "lighting/LightingStage.h"
#include "lighting/Light.h"
#include "math/MathUtil.h"
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <cfloat>

// ============================================================
//  Procedural geometry builders
// ============================================================

static void computeRadius(Mesh& m) {
    float maxR = 0.f;
    for (auto& v : m.vertices)
        maxR = std::max(maxR, sqrtf(v.x*v.x + v.y*v.y + v.z*v.z));
    m.max_radius = m.avg_radius = maxR;
}

// Flat XZ-plane, Y=0, centered at origin.
// uvScale: UV tiling multiplier for tex slot 0.
static Mesh makePlane(float w, float h, int subdiv, float uvScale) {
    Mesh m;
    snprintf(m.name, sizeof(m.name), "plane");
    float hw = w * 0.5f, hh = h * 0.5f;
    float dx = w / subdiv, dz = h / subdiv;

    for (int iz = 0; iz <= subdiv; iz++)
        for (int ix = 0; ix <= subdiv; ix++) {
            m.vertices.push_back({ -hw + ix*dx, 0.f, -hh + iz*dz, 1.f });
            m.vertexNormals.push_back({ 0.f, 1.f, 0.f });
        }
    m.num_vertices = (subdiv+1)*(subdiv+1);

    for (int iz = 0; iz < subdiv; iz++) {
        for (int ix = 0; ix < subdiv; ix++) {
            int v0 = iz*(subdiv+1)+ix, v1=v0+1, v2=v0+(subdiv+1)+1, v3=v0+(subdiv+1);
            // UV set 0 (tiled for base texture)
            float u0 = ix * uvScale / subdiv, u1x = (ix+1) * uvScale / subdiv;
            float vv0 = iz * uvScale / subdiv, vv1 = (iz+1) * uvScale / subdiv;
            // UV set 1 (full [0,1] for lightmap)
            float lu0 = (float)ix/subdiv, lu1 = (float)(ix+1)/subdiv;
            float lv0 = (float)iz/subdiv, lv1 = (float)(iz+1)/subdiv;

            Triangle t1, t2;
            // Tri 1: v0,v3,v2 — normal points +Y in left-handed system
            t1.v0=v0; t1.v1=v3; t1.v2=v2;
            t1.tu[0]=u0;  t1.tv[0]=vv0; t1.tu[1]=u0;  t1.tv[1]=vv1; t1.tu[2]=u1x; t1.tv[2]=vv1;
            t1.tu2[0]=lu0;t1.tv2[0]=lv0;t1.tu2[1]=lu0;t1.tv2[1]=lv1;t1.tu2[2]=lu1;t1.tv2[2]=lv1;
            t1.color=0xFFFFFFFF; t1.attr|=TRI_ATTR_2SIDED;
            // Tri 2: v0,v2,v1
            t2.v0=v0; t2.v1=v2; t2.v2=v1;
            t2.tu[0]=u0;  t2.tv[0]=vv0; t2.tu[1]=u1x; t2.tv[1]=vv1; t2.tu[2]=u1x; t2.tv[2]=vv0;
            t2.tu2[0]=lu0;t2.tv2[0]=lv0;t2.tu2[1]=lu1;t2.tv2[1]=lv1;t2.tu2[2]=lu1;t2.tv2[2]=lv0;
            t2.color=0xFFFFFFFF; t2.attr|=TRI_ATTR_2SIDED;

            m.triangles.push_back(t1);
            m.triangles.push_back(t2);
        }
    }
    m.num_polys = (int)m.triangles.size();
    computeRadius(m);
    return m;
}

// Cube (8 shared vertices, correct per-face winding for left-handed +Z-forward).
static Mesh makeCube(float halfSize) {
    Mesh m;
    snprintf(m.name, sizeof(m.name), "cube");
    float h = halfSize;

    // 8 corner vertices
    m.vertices = {
        {-h,-h,-h,1},{h,-h,-h,1},{h,h,-h,1},{-h,h,-h,1},  // 0-3 back
        {-h,-h, h,1},{h,-h, h,1},{h,h, h,1},{-h,h, h,1},  // 4-7 front
    };
    // Vertex normals: averaged from 3 touching face normals → unit-diagonal directions
    static const float k = 0.57735f;  // 1/sqrt(3)
    m.vertexNormals = {
        {-k,-k,-k},{k,-k,-k},{k,k,-k},{-k,k,-k},
        {-k,-k, k},{k,-k, k},{k,k, k},{-k,k, k},
    };
    m.num_vertices = 8;

    auto addFace = [&](int a,int b,int c,int d, uint32_t col){
        Triangle t1, t2;
        t1.v0=a; t1.v1=b; t1.v2=c; t1.color=col;
        t1.tu[0]=0.f; t1.tv[0]=0.f; t1.tu[1]=1.f; t1.tv[1]=0.f; t1.tu[2]=1.f; t1.tv[2]=1.f;
        t2.v0=a; t2.v1=c; t2.v2=d; t2.color=col;
        t2.tu[0]=0.f; t2.tv[0]=0.f; t2.tu[1]=1.f; t2.tv[1]=1.f; t2.tu[2]=0.f; t2.tv[2]=1.f;
        m.triangles.push_back(t1);
        m.triangles.push_back(t2);
    };
    addFace(4,5,6,7, 0xFFFFFFFF); // front  (+Z)
    addFace(1,0,3,2, 0xFFFFFFFF); // back   (-Z)
    addFace(5,1,2,6, 0xFFFFFFFF); // right  (+X)
    addFace(0,4,7,3, 0xFFFFFFFF); // left   (-X)
    addFace(3,7,6,2, 0xFFFFFFFF); // top    (+Y)
    addFace(0,1,5,4, 0xFFFFFFFF); // bottom (-Y)
    m.num_polys = (int)m.triangles.size();
    computeRadius(m);
    return m;
}

// UV sphere. Vertex normals = normalized position.
static Mesh makeSphere(float radius, int latSegs, int lonSegs) {
    Mesh m;
    snprintf(m.name, sizeof(m.name), "sphere");
    const float pi = MathUtil::kPI;

    // North pole
    m.vertices.push_back({0,radius,0,1});
    m.vertexNormals.push_back({0,1,0});

    for (int lat = 1; lat < latSegs; lat++) {
        float theta = (float)lat / latSegs * pi;
        float sinT = sinf(theta), cosT = cosf(theta);
        for (int lon = 0; lon < lonSegs; lon++) {
            float phi = (float)lon / lonSegs * 2.f * pi;
            float x = sinT * sinf(phi), y = cosT, z = sinT * cosf(phi);
            m.vertices.push_back({x*radius, y*radius, z*radius, 1.f});
            m.vertexNormals.push_back({x, y, z});
        }
    }

    // South pole
    m.vertices.push_back({0,-radius,0,1});
    m.vertexNormals.push_back({0,-1,0});
    m.num_vertices = (int)m.vertices.size();

    uint32_t col = 0xFF44DDFF;  // cyan-tinted transparent sphere

    auto addTri = [&](int a, int b, int c) {
        Triangle t; t.v0=a; t.v1=b; t.v2=c; t.color=col;
        t.attr |= TRI_ATTR_2SIDED;
        m.triangles.push_back(t);
    };

    // North cap
    for (int lon = 0; lon < lonSegs; lon++)
        addTri(0, 1+lon, 1+(lon+1)%lonSegs);

    // Middle quads
    for (int lat = 1; lat < latSegs-1; lat++) {
        int r0 = 1+(lat-1)*lonSegs, r1 = 1+lat*lonSegs;
        for (int lon = 0; lon < lonSegs; lon++) {
            int a=r0+lon, b=r0+(lon+1)%lonSegs, c=r1+(lon+1)%lonSegs, d=r1+lon;
            addTri(a,c,d);
            addTri(a,b,c);
        }
    }

    // South cap
    int south = m.num_vertices - 1;
    int lastR  = 1 + (latSegs-2)*lonSegs;
    for (int lon = 0; lon < lonSegs; lon++)
        addTri(south, lastR+(lon+1)%lonSegs, lastR+lon);

    m.num_polys = (int)m.triangles.size();
    m.max_radius = m.avg_radius = radius;
    return m;
}

// Square-base pyramid.
static Mesh makePyramid(float base, float height) {
    Mesh m;
    snprintf(m.name, sizeof(m.name), "pyramid");
    float h = base * 0.5f;
    // Apex + 4 base corners
    m.vertices = {
        { 0,height, 0, 1},  // 0 apex
        {-h, 0,-h, 1},      // 1 base corners
        { h, 0,-h, 1},
        { h, 0, h, 1},
        {-h, 0, h, 1},
    };
    // Smooth vertex normals (apex = (0,1,0), base = inward blend)
    m.vertexNormals = {
        {0,1,0},
        {-0.577f,0.577f,-0.577f},
        { 0.577f,0.577f,-0.577f},
        { 0.577f,0.577f, 0.577f},
        {-0.577f,0.577f, 0.577f},
    };
    m.num_vertices = 5;

    uint32_t col = 0xFFFFAA44;
    auto addTri = [&](int a, int b, int c) {
        Triangle t; t.v0=a; t.v1=b; t.v2=c; t.color=col;
        m.triangles.push_back(t);
    };
    addTri(0,2,1); addTri(0,3,2); addTri(0,4,3); addTri(0,1,4);
    // Base (two tris, pointing down)
    Triangle b1, b2;
    b1.v0=1; b1.v1=3; b1.v2=2; b1.color=col; b1.attr|=TRI_ATTR_2SIDED;
    b2.v0=1; b2.v1=4; b2.v2=3; b2.color=col; b2.attr|=TRI_ATTR_2SIDED;
    m.triangles.push_back(b1);
    m.triangles.push_back(b2);
    m.num_polys = (int)m.triangles.size();
    computeRadius(m);
    return m;
}

// ============================================================
//  Procedural texture builders
// ============================================================

static Texture makeCheckerboard(int w, int h, int cellSize) {
    Texture t; t.w=w; t.h=h; t.pixels.resize((size_t)w*h);
    for (int y=0;y<h;y++) for (int x=0;x<w;x++) {
        bool e = (((x/cellSize)+(y/cellSize))&1)==0;
        t.pixels[y*w+x] = e ? 0xFFDDDDDD : 0xFF555555;
    }
    return t;
}

static Texture makeLightmap(int w, int h) {
    Texture t; t.w=w; t.h=h; t.pixels.resize((size_t)w*h);
    for (int y=0;y<h;y++) for (int x=0;x<w;x++) {
        float dx = (float)x/(w-1)*2.f-1.f;
        float dy = (float)y/(h-1)*2.f-1.f;
        float d  = sqrtf(dx*dx+dy*dy);
        float v  = std::max(0.f, 1.f - d * 1.1f);
        v = v * v;  // quadratic falloff
        uint8_t lum = (uint8_t)(v * 255);
        t.pixels[y*w+x] = 0xFF000000u | ((uint32_t)lum<<16) | ((uint32_t)lum<<8) | lum;
    }
    return t;
}

// ============================================================
//  AABB ray intersection (slab method)
// ============================================================
static bool rayAABB(Vec3 ro, Vec3 rd, Vec3 mn, Vec3 mx, float& tOut) {
    float tMin = -FLT_MAX, tMax = FLT_MAX;
    float* rdArr = &rd.x;
    float* roArr = &ro.x;
    float* mnArr = &mn.x;
    float* mxArr = &mx.x;
    for (int a = 0; a < 3; a++) {
        if (fabsf(rdArr[a]) < 1e-8f) {
            if (roArr[a] < mnArr[a] || roArr[a] > mxArr[a]) return false;
        } else {
            float invD = 1.f / rdArr[a];
            float t0   = (mnArr[a] - roArr[a]) * invD;
            float t1   = (mxArr[a] - roArr[a]) * invD;
            if (t0 > t1) std::swap(t0, t1);
            tMin = std::max(tMin, t0);
            tMax = std::min(tMax, t1);
            if (tMin > tMax) return false;
        }
    }
    tOut = tMin;
    return tMax > 0.f;
}

// ============================================================
//  DemoScene::init
// ============================================================
void DemoScene::init() {
    // Camera controller defaults
    camCtrl.resetView();

    // Apply camera state initially
    camera.fovY  = 60.f;
    camera.nearZ = 0.5f;
    camera.farZ  = 2000.f;
    camCtrl.applyToCamera(camera);

    // World positions & initial rotations
    worldPos[0]  = { 0, 0, 0 };    worldRotY[0] = 0.f;  objectAlpha[0] = 1.f;
    worldPos[1]  = { 0, 4.5f, 12 };worldRotY[1] = 0.f;  objectAlpha[1] = 1.f;
    worldPos[2]  = {18, 5,    8 }; worldRotY[2] = 0.f;  objectAlpha[2] = 0.5f;
    worldPos[3]  = {-14,0,   10 }; worldRotY[3] = 0.f;  objectAlpha[3] = 1.f;

    // Build meshes
    meshes[0] = makePlane(80.f, 80.f, 8, 8.f);   // ground, 8x UV tiling
    meshes[1] = makeCube(4.5f);
    meshes[2] = makeSphere(4.f, 14, 18);
    meshes[3] = makePyramid(7.f, 10.f);

    // Textures
    Texture checker  = makeCheckerboard(128,128,16);
    Texture lightmap = makeLightmap(128,128);
    Texture cubeChk  = makeCheckerboard(64,64,8);

    // Assign textures to meshes
    // Ground (mesh 0): two texture slots
    meshes[0].textures.push_back(checker);   // texId  = 0
    meshes[0].textures.push_back(lightmap);  // texId2 = 1
    for (auto& tri : meshes[0].triangles) {
        tri.texId     = 0;
        tri.texId2    = 1;
        tri.blendMode = 0;  // Modulate
    }

    // Cube (mesh 1): single checker texture
    meshes[1].textures.push_back(cubeChk);  // texId = 0
    for (auto& tri : meshes[1].triangles)
        tri.texId = 0;

    // Sphere (mesh 2): no texture, cyan Gouraud color already set
    // Pyramid (mesh 3): no texture

    // Lights
    gLights[0].active   = true;
    gLights[0].type     = LightType::Ambient;
    gLights[0].cAmbient = { 0.25f, 0.25f, 0.25f };

    gLights[1].active    = true;
    gLights[1].type      = LightType::Directional;
    gLights[1].cDiffuse  = { 1.f, 0.95f, 0.85f };
    gLights[1].dir       = Vec3{-1.f,-1.5f,1.f}.normalized();

    buildWorldMats();
}

// ============================================================
//  DemoScene::tick
// ============================================================
void DemoScene::tick(float dt) {
    elapsedSec += dt;

    // Animate pyramid (mesh 3) local Y rotation
    worldRotY[3] += dt * 0.8f;

    camCtrl.tick(dt);
    camCtrl.applyToCamera(camera);

    buildWorldMats();
}

void DemoScene::buildWorldMats() {
    for (int i = 0; i < kMeshCount; i++)
        worldMats[i] = MathUtil::translate(worldPos[i]) * MathUtil::rotateY(worldRotY[i]);
}

// ============================================================
//  runPipeline: stages 1-5 for one object
// ============================================================
void DemoScene::runPipeline(int idx) {
    MeshPipeline::localToWorldMat(meshes[idx], worldMats[idx], frames[idx]);
    LightingStage::computeGouraudLighting(meshes[idx], frames[idx], gLights, kMaxLights);
    MeshPipeline::worldToCamera(frames[idx], pipeline.view);
    if (MeshPipeline::frustumCull(frames[idx], worldPos[idx], pipeline.view,
            meshes[idx].max_radius, pipeline.nearZ, pipeline.farZ,
            pipeline.viewDistH, pipeline.viewplaneW, pipeline.viewplaneH))
        return;
    MeshPipeline::backfaceCull(meshes[idx], frames[idx], camera.position,
                               /*respectTwoSided=*/true);
    MeshPipeline::projectToScreen(meshes[idx], frames[idx], pipeline);
}

// ============================================================
//  DemoScene::render
// ============================================================
void DemoScene::render(RasterBuffer& buf, int w, int h) {
    screenW = w; screenH = h;
    buf.clear(0xFF111111);
    pipeline.build(camera, w, h);

    // Reference grid & world axes
    Raster3D::drawGrid(buf, pipeline, 8, 10.f, 0xFF222222);
    Raster3D::drawAxis(buf, pipeline, 15.f);

    // ---- Opaque pass (mesh 0: ground, 1: cube, 3: pyramid) ----
    for (int i : {0, 1, 3}) {
        if (meshes[i].num_vertices == 0) continue;
        runPipeline(i);
        if (!frames[i].culled) {
            MeshPipeline::drawTextured(buf, meshes[i], frames[i]);
            if (i == selectedIdx)
                MeshPipeline::drawSelectionHighlight(buf, meshes[i], frames[i], 0xFFFFAA00);
        }
    }

    // ---- Transparent pass (mesh 2: sphere) ----
    if (meshes[2].num_vertices > 0) {
        runPipeline(2);
        if (!frames[2].culled)
            MeshPipeline::drawAlphaPass(buf, meshes[2], frames[2], objectAlpha[2]);
    }

    // ---- Gizmo ----
    gizmoValid = false;
    if (selectedIdx >= 0)
        drawGizmo(buf);
}

// ============================================================
//  Gizmo drawing
// ============================================================
void DemoScene::drawGizmo(RasterBuffer& buf) {
    Vec3 ctr = worldPos[selectedIdx];
    float gizmoLen = camCtrl.orbitRadius * 0.15f;
    gizmoLen = std::clamp(gizmoLen, 2.f, 40.f);

    Vec3 tips[3] = {
        ctr + Vec3{gizmoLen, 0, 0},
        ctr + Vec3{0, gizmoLen, 0},
        ctr + Vec3{0, 0, gizmoLen},
    };
    uint32_t colors[3] = { 0xFFFF3333, 0xFF33FF33, 0xFF3399FF };

    gizmoValid = true;
    for (int a = 0; a < 3; a++) {
        Raster3D::drawLine(buf, pipeline, ctr, tips[a], colors[a]);

        // Project tip to screen for picking
        Vec2 sp;
        if (pipeline.worldToScreen(tips[a], screenW, screenH, sp))
            gizmoScreen[a] = sp;
        else
            gizmoScreen[a] = { -9999.f, -9999.f };
    }

    // Draw a small dot at origin
    Vec2 ctrSc;
    if (pipeline.worldToScreen(ctr, screenW, screenH, ctrSc)) {
        int cx = (int)ctrSc.x, cy = (int)ctrSc.y;
        Raster2D::drawRect(buf, cx-3, cy-3, 6, 6, 0xFFFFFFFF);
    }
}

// ============================================================
//  Object AABB picking
// ============================================================
int DemoScene::pickObject(int mx, int my) const {
    // Build world-space ray from screen pixel
    float ndcX = (2.f * mx / screenW - 1.f);
    float ndcY = (1.f - 2.f * my / screenH);
    float xScale = pipeline.proj.m[0][0];
    float yScale = pipeline.proj.m[1][1];

    // Ray direction in view space
    Vec3 vDir = { ndcX / xScale, ndcY / yScale, 1.f };
    vDir = vDir.normalized();

    // Transform to world space using view-matrix rows (transpose = inverse for orthonormal)
    const Mat4& V = pipeline.view;
    Vec3 right = { V.m[0][0], V.m[0][1], V.m[0][2] };
    Vec3 up    = { V.m[1][0], V.m[1][1], V.m[1][2] };
    Vec3 fwd   = { V.m[2][0], V.m[2][1], V.m[2][2] };
    Vec3 worldDir = right * vDir.x + up * vDir.y + fwd * vDir.z;
    worldDir = worldDir.normalized();
    Vec3 rayO = camera.position;

    // Test each object's AABB (world space, derived from transformed vertices)
    float bestT = FLT_MAX;
    int   bestI = -1;

    for (int i = 0; i < kMeshCount; i++) {
        if (meshes[i].num_vertices == 0) continue;
        // Compute AABB from worldVerts (updated by runPipeline)
        if (frames[i].worldVerts.empty()) continue;
        Vec3 mn = frames[i].worldVerts[0], mx2 = mn;
        for (auto& v : frames[i].worldVerts) {
            mn.x = std::min(mn.x, v.x); mx2.x = std::max(mx2.x, v.x);
            mn.y = std::min(mn.y, v.y); mx2.y = std::max(mx2.y, v.y);
            mn.z = std::min(mn.z, v.z); mx2.z = std::max(mx2.z, v.z);
        }
        float t;
        if (rayAABB(rayO, worldDir, mn, mx2, t) && t > 0.f && t < bestT) {
            bestT = t; bestI = i;
        }
    }
    return bestI;
}

int DemoScene::pickGizmoAxis(int mx, int my) const {
    if (!gizmoValid || selectedIdx < 0) return -1;
    const float threshold = 12.f;
    for (int a = 0; a < 3; a++) {
        float dx = (float)mx - gizmoScreen[a].x;
        float dy = (float)my - gizmoScreen[a].y;
        if (sqrtf(dx*dx + dy*dy) < threshold) return a;
    }
    return -1;
}

// ============================================================
//  Input handling
// ============================================================
void DemoScene::onMouseDown(int btn, int mx, int my) {
    if (btn == 0) {
        // Check gizmo axis pick first
        int axis = pickGizmoAxis(mx, my);
        if (axis >= 0 && selectedIdx >= 0) {
            dragAxis     = axis;
            dragStartX   = mx; dragStartY = my;
            dragStartPos = worldPos[selectedIdx];
            return;
        }
        // Then object selection (only when Alt is not held)
        bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
        if (!alt) {
            selectedIdx = pickObject(mx, my);
            dragAxis = -1;
        }
    }
    camCtrl.onMouseDown(btn, mx, my);
}

void DemoScene::onMouseUp(int btn, int mx, int my) {
    if (btn == 0) dragAxis = -1;
    camCtrl.onMouseUp(btn, mx, my);
}

void DemoScene::onMouseMove(int mx, int my) {
    // Gizmo drag
    if (dragAxis >= 0 && selectedIdx >= 0) {
        // Project gizmo axis into screen space to get drag direction
        Vec2 ctrSc, tipSc;
        pipeline.worldToScreen(worldPos[selectedIdx], screenW, screenH, ctrSc);
        pipeline.worldToScreen(gizmoScreen[dragAxis].x == -9999.f ?
            worldPos[selectedIdx] : worldPos[selectedIdx], screenW, screenH, tipSc);

        // Use pre-projected tip
        tipSc = gizmoScreen[dragAxis];
        float axDx = tipSc.x - ctrSc.x, axDy = tipSc.y - ctrSc.y;
        float axLen = sqrtf(axDx*axDx + axDy*axDy);
        if (axLen > 1e-3f) {
            axDx /= axLen; axDy /= axLen;
            int dmx = mx - dragStartX, dmy = my - dragStartY;
            float proj = dmx * axDx + dmy * axDy;
            float worldScale = camCtrl.orbitRadius / (float)screenH;
            float delta = proj * worldScale * 2.f;
            Vec3 axisDir[3] = {{1,0,0},{0,1,0},{0,0,1}};
            worldPos[selectedIdx] = dragStartPos + axisDir[dragAxis] * delta;
            buildWorldMats();
        }
        return;
    }
    camCtrl.onMouseMove(mx, my);
}

void DemoScene::onWheel(float delta) {
    camCtrl.onWheel(delta);
}

void DemoScene::onKeyDown(WPARAM vk) {
    bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
    bool rmbHeld = camCtrl.rmbDown;

    if (vk == VK_ESCAPE) { selectedIdx = -1; dragAxis = -1; }

    // Gizmo mode (only when not in fly mode)
    if (!rmbHeld) {
        if (vk == 'W') gizmoMode = 0;
        if (vk == 'E') gizmoMode = 1;
        if (vk == 'R') gizmoMode = 2;
    }

    // Coordinate system toggle
    if (vk == VK_OEM_3 || vk == 'X') localSpace = !localSpace;

    // Alpha adjust: [ / ]
    if (vk == VK_OEM_4 && selectedIdx >= 0)
        objectAlpha[selectedIdx] = std::max(0.f, objectAlpha[selectedIdx] - 0.1f);
    if (vk == VK_OEM_6 && selectedIdx >= 0)
        objectAlpha[selectedIdx] = std::min(1.f, objectAlpha[selectedIdx] + 0.1f);

    // Focus on selected (F key)
    if (vk == 'F' && selectedIdx >= 0)
        camCtrl.focusOn(worldPos[selectedIdx], camCtrl.orbitRadius);

    camCtrl.onKeyDown(vk);
}

void DemoScene::onKeyUp(WPARAM /*vk*/) {}

// ============================================================
//  HUD overlay (GDI text)
// ============================================================
void DemoScene::drawHUD(HDC dc) const {
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(0, 220, 60));

    auto text = [&](int x, int y, const wchar_t* s) {
        TextOutW(dc, x, y, s, lstrlenW(s));
    };

    text(8,  8, camCtrl.orthographic ? L"[P/O] Projection : Ortho" : L"[P/O] Projection : Perspective");

    static const wchar_t* gizmoNames[] = { L"Translate", L"Rotate", L"Scale" };
    wchar_t buf[128];
    swprintf_s(buf, L"[W/E/R] Gizmo    : %s | [X] Space: %s",
        gizmoNames[gizmoMode], localSpace ? L"Local" : L"World");
    text(8, 24, buf);

    if (selectedIdx >= 0) {
        swprintf_s(buf, L"Selected         : mesh %d  alpha=%.1f  [/] adjust",
            selectedIdx, objectAlpha[selectedIdx]);
        text(8, 40, buf);
    } else {
        text(8, 40, L"Click object to select");
    }

    if (camCtrl.showHelp) {
        SetTextColor(dc, RGB(200, 200, 200));
        int y = 70;
        const wchar_t* lines[] = {
            L"--- Controls ---",
            L"  Alt + LMB drag  : Orbit camera",
            L"  MMB drag        : Pan",
            L"  Scroll wheel    : Zoom",
            L"  RMB + WASD/E/Q : Fly mode",
            L"  F               : Focus on selection",
            L"  Home            : Reset view",
            L"  P / O           : Perspective / Ortho",
            L"  W / E / R       : Translate / Rotate / Scale gizmo",
            L"  X               : Toggle world / local space",
            L"  [ / ]           : Decrease / Increase alpha",
            L"  Esc             : Deselect",
            L"  H               : Toggle this help",
        };
        for (auto& l : lines) { text(8, y, l); y += 16; }
    } else {
        SetTextColor(dc, RGB(140, 140, 140));
        text(8, screenH - 20, L"[H] Help");
    }
}
