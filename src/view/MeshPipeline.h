#pragma once
#include "MeshFrame.h"
#include "ViewPipeline.h"
#include "math/Mat4.h"
#include "math/Vec3.h"
#include "mesh/Mesh.h"
#include "raster/RasterBuffer.h"

// Step-by-step 3D rendering pipeline operating on a single Mesh instance.
// Call the stages in order each frame; each stage reads from and writes to MeshFrame.
//
// Typical call sequence:
//   localToWorld -> worldToCamera -> frustumCull (early-out)
//   -> backfaceCull -> projectToScreen -> drawWireframe
//
// projectToScreen dispatches to the appropriate Stage 5 path based on vp.projMode:
//   ViewPlaneThenScreen : cameraToViewPlane  then  viewPlaneToScreen
//   ModernClipNDC       : cameraToScreenNDC  (single step via projection matrix)
namespace MeshPipeline {

// Stage 1a: transform local vertices to world space by simple translation.
// Also resets frame (resizes buffers, sets all triangles visible, culled=false).
void localToWorld(const Mesh& mesh, const Vec3& worldPos, MeshFrame& frame);

// Stage 1b: transform local vertices via a full TRS world matrix (rotation + scale + translate).
// Vertex normals are transformed with the rotation part of worldMat (no translate).
void localToWorldMat(const Mesh& mesh, const Mat4& worldMat, MeshFrame& frame);

// Stage 2: transform world vertices to camera space using the view matrix.
// Reads frame.worldVerts, writes frame.cameraVerts.
void worldToCamera(MeshFrame& frame, const Mat4& view);

// Stage 3: bounding-sphere frustum cull (object level).
// Transforms worldPos to camera space, tests sphere against near/far/side planes.
// Sets frame.culled = true and returns true when the object is invisible.
// Similar-triangle test:
//   xLimit = (viewplaneW/2) * z / viewDistH       viewDistH = horizontal focal length
//   yLimit = (viewplaneH/2) * z / viewDistH   = (1/aspect) * z / viewDistH = z / viewDist
bool frustumCull(MeshFrame& frame, const Vec3& worldPos, const Mat4& view,
                 float maxRadius, float nearZ, float farZ,
                 float viewDistH, float viewplaneW, float viewplaneH);

// Stage 4: per-triangle backface culling (in world space).
// Reads frame.worldVerts, updates frame.triVisible[].
// When respectTwoSided is true, TRI_ATTR_2SIDED triangles are always left visible.
void backfaceCull(const Mesh& mesh, MeshFrame& frame, const Vec3& camPos,
                  bool respectTwoSided = true);

// Stage 5a [ViewPlaneThenScreen]: camera -> view-plane coords.
// Direct focal-length projection:
//   xp = viewDistH * x / z
//   yp = viewDistH * y * aspect / z
// Writes frame.viewPlaneVerts. Also marks triangles with any vertex behind nearZ invisible.
void cameraToViewPlane(const Mesh& mesh, MeshFrame& frame, const ViewPipeline& vp);

// Stage 5b [ViewPlaneThenScreen]: view-plane coords -> screen pixels.
// Reads frame.viewPlaneVerts, writes frame.screenVerts.
//   sx = alpha + alpha*xp,  sy = beta - beta*yp    (alpha = vpW/2 - 0.5,  beta = vpH/2 - 0.5)
void viewPlaneToScreen(MeshFrame& frame, const ViewPipeline& vp);

// Stage 5 [ModernClipNDC]: camera -> screen via projection matrix in one step.
// proj.transformH -> clip -> /w -> NDC -> screen.
// Writes frame.screenVerts. Also marks triangles with any vertex behind nearZ invisible.
void cameraToScreenNDC(const Mesh& mesh, MeshFrame& frame, const ViewPipeline& vp);

// Stage 5 dispatcher: calls the path selected by vp.projMode.
//   ViewPlaneThenScreen -> cameraToViewPlane + viewPlaneToScreen
//   ModernClipNDC       -> cameraToScreenNDC
void projectToScreen(const Mesh& mesh, MeshFrame& frame, const ViewPipeline& vp);

// Stage 6a: draw visible triangles as wireframe using each Triangle's color field.
void drawWireframe(RasterBuffer& buf, const Mesh& mesh, const MeshFrame& frame);

// Stage 6b: draw visible triangles as filled, solid-shaded polygons with depth test.
// Uses frame.litColors[i] when available; falls back to Triangle::color otherwise.
void drawFlat(RasterBuffer& buf, const Mesh& mesh, const MeshFrame& frame);

// Stage 6c: Gouraud-shaded draw. Reads per-vertex colors from frame.vertLitColors[]
// and linearly interpolates them across each triangle with depth testing.
void drawGouraud(RasterBuffer& buf, const Mesh& mesh, const MeshFrame& frame);

// Stage 6d: textured + Gouraud-lit draw.
// For each triangle: if Triangle::texId2 is valid, calls drawTriangleMultiTextured;
// else if Triangle::texId is valid, calls drawTriangleTextured with perspective-correct UV;
// else falls back to plain Gouraud shading.
void drawTextured(RasterBuffer& buf, const Mesh& mesh, const MeshFrame& frame);

// Stage 6e: alpha-blended pass (transparent objects).
// Sorts visible triangles back-to-front by camera-space centroid Z (painter's algorithm),
// then renders each with drawTriangleAlphaBlend (no z-write).
void drawAlphaPass(RasterBuffer& buf, const Mesh& mesh, const MeshFrame& frame, float objAlpha);

// Stage 6f: wireframe selection highlight drawn on top of solid geometry.
void drawSelectionHighlight(RasterBuffer& buf, const Mesh& mesh, const MeshFrame& frame,
                            uint32_t color = 0xFFFFAA00);

} // namespace MeshPipeline
