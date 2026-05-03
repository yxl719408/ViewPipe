#include "raster/Raster2D.h"
#include <cstdlib>

namespace Raster2D {

void drawLine(RasterBuffer& buf, int x0, int y0, int x1, int y1, uint32_t color) {
    int dx = abs(x1 - x0);
    int dy = abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    for (;;) {
        buf.putPixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 <  dx) { err += dx; y0 += sy; }
    }
}


void drawTriangleWire(RasterBuffer& buf,
    int x0, int y0, int x1, int y1, int x2, int y2, uint32_t color)
{
    drawLine(buf, x0, y0, x1, y1, color);
    drawLine(buf, x1, y1, x2, y2, color);
    drawLine(buf, x2, y2, x0, y0, color);
}

} // namespace Raster2D
