#pragma once
#include "RasterBuffer.h"
#include "view/ViewPipeline.h"
#include "math/Vec3.h"

// 3D draw calls: each projects vertices through ViewPipeline then calls Raster2D.
// Lines that cross the near plane are simply skipped (no clipping yet).
namespace Raster3D {

void drawLine(RasterBuffer& buf, const ViewPipeline& vp,
    const Vec3& a, const Vec3& b, uint32_t color);

// X=Red, Y=Green, Z=Blue axes from world origin.
void drawAxis(RasterBuffer& buf, const ViewPipeline& vp, float length = 2.f);

// Flat grid on the XZ plane centered at origin.
// halfCells: grid extends +/-halfCells*cellSize in X and Z.
void drawGrid(RasterBuffer& buf, const ViewPipeline& vp,
    int halfCells = 10, float cellSize = 1.f, uint32_t color = 0xFF303030);

void drawTriangleWire(RasterBuffer& buf, const ViewPipeline& vp,
    const Vec3& a, const Vec3& b, const Vec3& c, uint32_t color);

// TODO: drawAABB(min, max, color)
// TODO: drawRay(origin, dir, length, color)

} // namespace Raster3D
