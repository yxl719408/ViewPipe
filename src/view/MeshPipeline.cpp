#include "view/MeshPipeline.h"
#include "view/ViewPipeline.h"
#include "raster/Raster2D.h"

namespace MeshPipeline {

// ---------------------------------------------------------------------------
// Stage 1: local -> world
// ---------------------------------------------------------------------------
void localToWorld(const Mesh& mesh, const Vec3& worldPos, MeshFrame& frame) {
    frame.culled = false;
    frame.worldVerts.resize(mesh.num_vertices);
    frame.triVisible.assign(mesh.num_polys, true);

    for (int i = 0; i < mesh.num_vertices; i++) {
        const Vec4& v = mesh.vertices[i];
        frame.worldVerts[i] = { v.x + worldPos.x, v.y + worldPos.y, v.z + worldPos.z };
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
// ---------------------------------------------------------------------------
void cameraToScreenNDC(const Mesh& mesh, MeshFrame& frame, const ViewPipeline& vp) {
    int nv = (int)frame.cameraVerts.size();
    frame.screenVerts.resize(nv);

    // Same alpha/beta formula as viewPlaneToScreen so both paths produce identical pixel coords.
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
// Stage 6: wireframe draw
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

} // namespace MeshPipeline
