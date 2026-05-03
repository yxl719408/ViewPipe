#pragma once
#include "RasterBuffer.h"

namespace Raster2D {

// Bresenham line between integer screen coordinates.
void drawLine(RasterBuffer& buf, int x0, int y0, int x1, int y1, uint32_t color);

// Three edges of a triangle.
void drawTriangleWire(RasterBuffer& buf,
    int x0, int y0, int x1, int y1, int x2, int y2, uint32_t color);

// TODO: drawTriangleFilled (scanline fill, z-buffer)

} // namespace Raster2D
