#include "view/MeshPipeline.h"
#include "view/ViewPipeline.h"
#include "raster/Raster2D.h"
#include <algorithm>

namespace MeshPipeline {

// ---------------------------------------------------------------------------
// Stage 1: local -> world
// Also computes per-triangle face normals in world space (used by LightingStage)
// and initialises litColors to the base triangle color as a safe default.
// ---------------------------------------------------------------------------
void localToWorld(const Mesh& mesh, const Vec3& worldPos, MeshFrame& frame) {
    frame.culled = false;
    frame.worldVerts.resize(mesh.num_vertices);
    frame.triVisible.assign(mesh.num_polys, true);
    frame.faceNormals.resize(mesh.num_polys);
    frame.litColors.resize(mesh.num_polys);
    frame.worldVertNormals.resize(mesh.num_vertices);
    frame.vertLitColors.resize(mesh.num_polys * 3);

    for (int i = 0; i < mesh.num_vertices; i++) {
        const Vec4& v = mesh.vertices[i];
        frame.worldVerts[i] = { v.x + worldPos.x, v.y + worldPos.y, v.z + worldPos.z };
        // Translation doesn't affect direction vectors; copy normals directly.
        frame.worldVertNormals[i] = mesh.vertexNormals[i];
    }

    // Face normals and default lit colors
    for (int i = 0; i < mesh.num_polys; i++) {
        const Triangle& tri = mesh.triangles[i];
        const Vec3& p0 = frame.worldVerts[tri.v0];
        const Vec3& p1 = frame.worldVerts[tri.v1];
        const Vec3& p2 = frame.worldVerts[tri.v2];

        Vec3 u = p1 - p0;
        Vec3 v = p2 - p0;
        frame.faceNormals[i] = u.cross(v).normalized();

        // Default: unlit base color. LightingStage overwrites these.
        frame.litColors[i]         = tri.color;
        frame.vertLitColors[3*i+0] = tri.color;
        frame.vertLitColors[3*i+1] = tri.color;
        frame.vertLitColors[3*i+2] = tri.color;
    }
}

// ---------------------------------------------------------------------------
// Stage 1b: local -> world via full TRS matrix
// ---------------------------------------------------------------------------
void localToWorldMat(const Mesh& mesh, const Mat4& worldMat, MeshFrame& frame) {
    frame.culled = false;
    frame.worldVerts.resize(mesh.num_vertices);
    frame.triVisible.assign(mesh.num_polys, true);
    frame.faceNormals.resize(mesh.num_polys);
    frame.litColors.resize(mesh.num_polys);
    frame.worldVertNormals.resize(mesh.num_vertices);
    frame.vertLitColors.resize(mesh.num_polys * 3);

    for (int i = 0; i < mesh.num_vertices; i++) {
        const Vec4& v = mesh.vertices[i];
        frame.worldVerts[i]       = worldMat.transformPoint({ v.x, v.y, v.z });
        frame.worldVertNormals[i] = worldMat.transformDir(mesh.vertexNormals[i]).normalized();
    }

    for (int i = 0; i < mesh.num_polys; i++) {
        const Triangle& tri = mesh.triangles[i];
        Vec3 u = frame.worldVerts[tri.v1] - frame.worldVerts[tri.v0];
        Vec3 v = frame.worldVerts[tri.v2] - frame.worldVerts[tri.v0];
        frame.faceNormals[i]      = u.cross(v).normalized();
        frame.litColors[i]        = tri.color;
        frame.vertLitColors[3*i+0] = tri.color;
        frame.vertLitColors[3*i+1] = tri.color;
        frame.vertLitColors[3*i+2] = tri.color;
    }
}

// ---------------------------------------------------------------------------
// Stage 2: world -> camera
// ---------------------------------------------------------------------------
void worldToCamera(MeshFrame& frame, const Mat4& view) {
    int n = (int)frame.worldVerts.size();
    frame.cameraVerts.resize(n);
    for (int i = 0; i < n; i++)
        frame.cameraVerts[i] = view.transformPoint(frame.worldVerts[i]);
}

// ---------------------------------------------------------------------------
// Stage 3: frustum cull (bounding sphere, object level)
// ---------------------------------------------------------------------------
bool frustumCull(MeshFrame& frame, const Vec3& worldPos, const Mat4& view,
                 float maxRadius, float nearZ, float farZ,
                 float viewDistH, float viewplaneW, float viewplaneH)
{
    // Transform object origin to camera space
    Vec3 sc = view.transformPoint(worldPos);

    // --- Z planes ---
    if (sc.z - maxRadius > farZ || sc.z + maxRadius < nearZ) {
        frame.culled = true;
        return true;
    }

    // Similar-triangle test: both axes use viewDistH (horizontal focal length).
    //   xLimit = viewplaneW/2 * z / viewDistH  = z * tan(fovX/2)
    //   yLimit = viewplaneH/2 * z / viewDistH  = z * tan(fovY/2)   (viewplaneH = viewplaneW/aspect)

    // --- X planes ---
    float xLimit = 0.5f * viewplaneW * sc.z / viewDistH;
    if (sc.x - maxRadius > xLimit || sc.x + maxRadius < -xLimit) {
        frame.culled = true;
        return true;
    }

    // --- Y planes ---
    float yLimit = 0.5f * viewplaneH * sc.z / viewDistH;
    if (sc.y - maxRadius > yLimit || sc.y + maxRadius < -yLimit) {
        frame.culled = true;
        return true;
    }

    return false;
}

// ---------------------------------------------------------------------------
// Stage 4: backface cull (world space)
// ---------------------------------------------------------------------------
void backfaceCull(const Mesh& mesh, MeshFrame& frame, const Vec3& camPos,
                  bool respectTwoSided) {
    for (int i = 0; i < mesh.num_polys; i++) {
        if (!frame.triVisible[i]) continue;

        const Triangle& tri = mesh.triangles[i];

        // The mesh format may mark faces double-sided for solid rendering,
        // but debug wireframe previews are often more readable if we still
        // cull them. Keep this as a caller-controlled policy.
        if (respectTwoSided && (tri.attr & TRI_ATTR_2SIDED)) continue;

        const Vec3& p0 = frame.worldVerts[tri.v0];
        const Vec3& p1 = frame.worldVerts[tri.v1];
        const Vec3& p2 = frame.worldVerts[tri.v2];

        // Face normal via cross product (CW winding -> outward normal)
        Vec3 u = p1 - p0;
        Vec3 v = p2 - p0;
        Vec3 n = u.cross(v);

        // Eye vector from polygon vertex toward camera
        Vec3 eye = camPos - p0;

        // Dot > 0 -> normal faces camera -> visible; <= 0 -> backface
        if (n.dot(eye) <= 0.f)
            frame.triVisible[i] = false;
    }
}

// ---------------------------------------------------------------------------
// Stage 5a [ViewPlaneThenScreen]: camera -> view-plane coords
// ---------------------------------------------------------------------------
void cameraToViewPlane(const Mesh& mesh, MeshFrame& frame, const ViewPipeline& vp) {
    int nv = (int)frame.cameraVerts.size();
    frame.viewPlaneVerts.resize(nv);

    // Same horizontal focal length for both axes; aspect correction on y only.
    float aspect = vp.vpW / vp.vpH;

    for (int i = 0; i < nv; i++) {
        float z = frame.cameraVerts[i].z;
        if (z < vp.nearZ) {
            frame.viewPlaneVerts[i] = {};
            continue;
        }
        float invZ = 1.f / z;
        frame.viewPlaneVerts[i] = {
            vp.viewDistH * frame.cameraVerts[i].x * invZ,
            vp.viewDistH * frame.cameraVerts[i].y * aspect * invZ,
            z
        };
    }

    for (int i = 0; i < mesh.num_polys; i++) {
        if (!frame.triVisible[i]) continue;
        const Triangle& tri = mesh.triangles[i];
        if (frame.cameraVerts[tri.v0].z < vp.nearZ ||
            frame.cameraVerts[tri.v1].z < vp.nearZ ||
            frame.cameraVerts[tri.v2].z < vp.nearZ)
            frame.triVisible[i] = false;
    }
}

// ---------------------------------------------------------------------------
// Stage 5b [ViewPlaneThenScreen]: view-plane coords -> screen pixels
// ---------------------------------------------------------------------------
void viewPlaneToScreen(MeshFrame& frame, const ViewPipeline& vp) {
    int nv = (int)frame.viewPlaneVerts.size();
    frame.screenVerts.resize(nv);

    // alpha/beta map xp/yp in [-1,1] to pixel range [0, vpW-1] / [0, vpH-1].
    // The -0.5 keeps the extreme pixel (at xp = +/-1) within the valid range.
    float alpha = 0.5f * vp.vpW - 0.5f;
    float beta  = 0.5f * vp.vpH - 0.5f;

    for (int i = 0; i < nv; i++) {
        frame.screenVerts[i] = {
            alpha + alpha * frame.viewPlaneVerts[i].x,   // alpha*(1+xp)
            beta  - beta  * frame.viewPlaneVerts[i].y,   // beta*(1-yp), Y inverted
            frame.viewPlaneVerts[i].z
        };
    }
}

// ---------------------------------------------------------------------------
// Stage 5 [ModernClipNDC]: camera -> screen via projection matrix
//
// Full chain for one vertex (x, y, z) in camera space:
//
// 1. Matrix multiply  proj * [x, y, z, 1]^T  (see perspectiveLH for derivation):
//      cx = xScale * x
//      cy = yScale * y
//      cz = f*(z-n)/(f-n)         (not used below; kept for completeness)
//      cw = z                     (guard: cw <= 0 -> behind camera, skip)
//
// 2. Perspective divide -> NDC:
//      ndcX = cx/cw = xScale*x/z = x / (tan(fovY/2)*aspect*z)
//      ndcY = cy/cw = yScale*y/z = y / (tan(fovY/2)*z)
//
//    Equivalence to ViewPlaneThenScreen (xp, yp):
//      xp = viewDistH * x/z,   viewDistH = 1/(tan(fovY/2)*aspect) = xScale
//      yp = viewDistH * aspect * y/z      = yScale * y/z
//      => ndcX == xp,  ndcY == yp  (algebraically identical)
//
// 3. NDC -> screen pixels  (alpha = vpW/2 - 0.5,  beta = vpH/2 - 0.5):
//      sx = alpha*(1 + ndcX)   ndcX=-1 -> sx=0,      ndcX=+1 -> sx=vpW-1
//      sy = beta *(1 - ndcY)   ndcY=+1 -> sy=0,      ndcY=-1 -> sy=vpH-1  (Y flipped)
// ---------------------------------------------------------------------------
void cameraToScreenNDC(const Mesh& mesh, MeshFrame& frame, const ViewPipeline& vp) {
    int nv = (int)frame.cameraVerts.size();
    frame.screenVerts.resize(nv);

    float alpha = 0.5f * vp.vpW - 0.5f;
    float beta  = 0.5f * vp.vpH - 0.5f;

    for (int i = 0; i < nv; i++) {
        float cx, cy, cz, cw;
        vp.proj.transformH(frame.cameraVerts[i], cx, cy, cz, cw);
        if (cw <= 0.f) {
            frame.screenVerts[i] = {};
            continue;
        }
        float invW = 1.f / cw;
        frame.screenVerts[i] = {
            alpha + alpha * (cx * invW),   // alpha*(1+ndcX)
            beta  - beta  * (cy * invW),   // beta*(1-ndcY)
            frame.cameraVerts[i].z
        };
    }

    for (int i = 0; i < mesh.num_polys; i++) {
        if (!frame.triVisible[i]) continue;
        const Triangle& tri = mesh.triangles[i];
        if (frame.cameraVerts[tri.v0].z < vp.nearZ ||
            frame.cameraVerts[tri.v1].z < vp.nearZ ||
            frame.cameraVerts[tri.v2].z < vp.nearZ)
            frame.triVisible[i] = false;
    }
}

// ---------------------------------------------------------------------------
// Stage 5 dispatcher
// ---------------------------------------------------------------------------
void projectToScreen(const Mesh& mesh, MeshFrame& frame, const ViewPipeline& vp) {
    if (vp.projMode == ProjectionMode::ViewPlaneThenScreen) {
        cameraToViewPlane(mesh, frame, vp);
        viewPlaneToScreen(frame, vp);
    } else {
        cameraToScreenNDC(mesh, frame, vp);
    }
}

// ---------------------------------------------------------------------------
// Stage 6a: wireframe draw
// ---------------------------------------------------------------------------
void drawWireframe(RasterBuffer& buf, const Mesh& mesh, const MeshFrame& frame) {
    if (frame.culled) return;

    for (int i = 0; i < mesh.num_polys; i++) {
        if (!frame.triVisible[i]) continue;

        const Triangle& tri = mesh.triangles[i];
        const Vec3& s0 = frame.screenVerts[tri.v0];
        const Vec3& s1 = frame.screenVerts[tri.v1];
        const Vec3& s2 = frame.screenVerts[tri.v2];

        Raster2D::drawTriangleWire(buf,
            static_cast<int>(s0.x), static_cast<int>(s0.y),
            static_cast<int>(s1.x), static_cast<int>(s1.y),
            static_cast<int>(s2.x), static_cast<int>(s2.y),
            tri.color);
    }
}

// ---------------------------------------------------------------------------
// Stage 6c: Gouraud-shaded draw
// ---------------------------------------------------------------------------
void drawGouraud(RasterBuffer& buf, const Mesh& mesh, const MeshFrame& frame) {
    if (frame.culled) return;
    bool hasLit = ((int)frame.vertLitColors.size() == mesh.num_polys * 3);

    for (int i = 0; i < mesh.num_polys; i++) {
        if (!frame.triVisible[i]) continue;

        const Triangle& tri = mesh.triangles[i];
        const Vec3& s0 = frame.screenVerts[tri.v0];
        const Vec3& s1 = frame.screenVerts[tri.v1];
        const Vec3& s2 = frame.screenVerts[tri.v2];

        uint32_t c0 = hasLit ? frame.vertLitColors[3*i+0] : tri.color;
        uint32_t c1 = hasLit ? frame.vertLitColors[3*i+1] : tri.color;
        uint32_t c2 = hasLit ? frame.vertLitColors[3*i+2] : tri.color;

        Raster2D::drawTriangleGouraud(buf,
            s0.x, s0.y, s0.z, c0,
            s1.x, s1.y, s1.z, c1,
            s2.x, s2.y, s2.z, c2);
    }
}

// ---------------------------------------------------------------------------
// Stage 6b: flat-shaded filled draw
// ---------------------------------------------------------------------------
void drawFlat(RasterBuffer& buf, const Mesh& mesh, const MeshFrame& frame) {
    if (frame.culled) return;
    bool hasLit = ((int)frame.litColors.size() == mesh.num_polys);

    for (int i = 0; i < mesh.num_polys; i++) {
        if (!frame.triVisible[i]) continue;

        const Triangle& tri = mesh.triangles[i];
        const Vec3& s0 = frame.screenVerts[tri.v0];
        const Vec3& s1 = frame.screenVerts[tri.v1];
        const Vec3& s2 = frame.screenVerts[tri.v2];

        uint32_t color = hasLit ? frame.litColors[i] : tri.color;

        Raster2D::drawTriangleFilled(buf,
            s0.x, s0.y, s0.z,
            s1.x, s1.y, s1.z,
            s2.x, s2.y, s2.z,
            color);
    }
}

// ---------------------------------------------------------------------------
// Stage 6d: textured + Gouraud-lit draw
// Priority: texId2 valid → multi-texture; texId valid → single texture; else Gouraud.
// ---------------------------------------------------------------------------
void drawTextured(RasterBuffer& buf, const Mesh& mesh, const MeshFrame& frame) {
    if (frame.culled) return;
    bool hasLit = ((int)frame.vertLitColors.size() == mesh.num_polys * 3);

    for (int i = 0; i < mesh.num_polys; i++) {
        if (!frame.triVisible[i]) continue;

        const Triangle& tri = mesh.triangles[i];
        const Vec3& s0 = frame.screenVerts[tri.v0];
        const Vec3& s1 = frame.screenVerts[tri.v1];
        const Vec3& s2 = frame.screenVerts[tri.v2];

        uint32_t c0 = hasLit ? frame.vertLitColors[3*i+0] : tri.color;
        uint32_t c1 = hasLit ? frame.vertLitColors[3*i+1] : tri.color;
        uint32_t c2 = hasLit ? frame.vertLitColors[3*i+2] : tri.color;

        bool hasTex0 = (tri.texId  >= 0 && tri.texId  < (int)mesh.textures.size() && mesh.textures[tri.texId ].valid());
        bool hasTex1 = (tri.texId2 >= 0 && tri.texId2 < (int)mesh.textures.size() && mesh.textures[tri.texId2].valid());

        if (hasTex0 && hasTex1) {
            Raster2D::drawTriangleMultiTextured(buf,
                s0.x, s0.y, s0.z, tri.tu[0], tri.tv[0], tri.tu2[0], tri.tv2[0], c0,
                s1.x, s1.y, s1.z, tri.tu[1], tri.tv[1], tri.tu2[1], tri.tv2[1], c1,
                s2.x, s2.y, s2.z, tri.tu[2], tri.tv[2], tri.tu2[2], tri.tv2[2], c2,
                mesh.textures[tri.texId], mesh.textures[tri.texId2],
                tri.blendMode, tri.blendFactor);
        } else if (hasTex0) {
            Raster2D::drawTriangleTextured(buf,
                s0.x, s0.y, s0.z, tri.tu[0], tri.tv[0], c0,
                s1.x, s1.y, s1.z, tri.tu[1], tri.tv[1], c1,
                s2.x, s2.y, s2.z, tri.tu[2], tri.tv[2], c2,
                mesh.textures[tri.texId]);
        } else {
            Raster2D::drawTriangleGouraud(buf,
                s0.x, s0.y, s0.z, c0,
                s1.x, s1.y, s1.z, c1,
                s2.x, s2.y, s2.z, c2);
        }
    }
}

// ---------------------------------------------------------------------------
// Stage 6e: alpha-blended pass (painter's algorithm, no z-write)
// ---------------------------------------------------------------------------
void drawAlphaPass(RasterBuffer& buf, const Mesh& mesh, const MeshFrame& frame, float objAlpha) {
    if (frame.culled || objAlpha <= 0.f) return;
    bool hasLit = ((int)frame.vertLitColors.size() == mesh.num_polys * 3);

    // Collect visible triangle indices
    std::vector<int> vis;
    vis.reserve(mesh.num_polys);
    for (int i = 0; i < mesh.num_polys; i++)
        if (frame.triVisible[i]) vis.push_back(i);

    // Sort back-to-front by centroid camera Z (largest z = farthest)
    std::sort(vis.begin(), vis.end(), [&](int a, int b) {
        const Triangle& ta = mesh.triangles[a];
        const Triangle& tb = mesh.triangles[b];
        float za = (frame.cameraVerts[ta.v0].z + frame.cameraVerts[ta.v1].z + frame.cameraVerts[ta.v2].z);
        float zb = (frame.cameraVerts[tb.v0].z + frame.cameraVerts[tb.v1].z + frame.cameraVerts[tb.v2].z);
        return za > zb;  // descending (farthest first)
    });

    for (int i : vis) {
        const Triangle& tri = mesh.triangles[i];
        const Vec3& s0 = frame.screenVerts[tri.v0];
        const Vec3& s1 = frame.screenVerts[tri.v1];
        const Vec3& s2 = frame.screenVerts[tri.v2];

        uint32_t c0 = hasLit ? frame.vertLitColors[3*i+0] : tri.color;
        uint32_t c1 = hasLit ? frame.vertLitColors[3*i+1] : tri.color;
        uint32_t c2 = hasLit ? frame.vertLitColors[3*i+2] : tri.color;

        const Texture* tex = nullptr;
        if (tri.texId >= 0 && tri.texId < (int)mesh.textures.size() && mesh.textures[tri.texId].valid())
            tex = &mesh.textures[tri.texId];

        Raster2D::drawTriangleAlphaBlend(buf,
            s0.x, s0.y, s0.z, tri.tu[0], tri.tv[0], c0,
            s1.x, s1.y, s1.z, tri.tu[1], tri.tv[1], c1,
            s2.x, s2.y, s2.z, tri.tu[2], tri.tv[2], c2,
            tex, objAlpha * tri.alpha);
    }
}

// ---------------------------------------------------------------------------
// Stage 6f: wireframe selection highlight
// ---------------------------------------------------------------------------
void drawSelectionHighlight(RasterBuffer& buf, const Mesh& mesh, const MeshFrame& frame,
                            uint32_t color) {
    if (frame.culled) return;
    for (int i = 0; i < mesh.num_polys; i++) {
        if (!frame.triVisible[i]) continue;
        const Triangle& tri = mesh.triangles[i];
        const Vec3& s0 = frame.screenVerts[tri.v0];
        const Vec3& s1 = frame.screenVerts[tri.v1];
        const Vec3& s2 = frame.screenVerts[tri.v2];
        Raster2D::drawTriangleWire(buf,
            (int)s0.x, (int)s0.y, (int)s1.x, (int)s1.y, (int)s2.x, (int)s2.y, color);
    }
}

} // namespace MeshPipeline
