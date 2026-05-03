#include "raster/Raster3D.h"
#include "raster/Raster2D.h"
#include "math/Vec2.h"

namespace Raster3D {

void drawLine(RasterBuffer& buf, const ViewPipeline& vp,
    const Vec3& a, const Vec3& b, uint32_t color)
{
    Vec2 sa, sb;
    bool va = vp.worldToScreen(a, buf.width, buf.height, sa);
    bool vb = vp.worldToScreen(b, buf.width, buf.height, sb);
    if (!va || !vb) return;   // skip if either endpoint is behind camera
    Raster2D::drawLine(buf,
        static_cast<int>(sa.x), static_cast<int>(sa.y),
        static_cast<int>(sb.x), static_cast<int>(sb.y), color);
}

void drawAxis(RasterBuffer& buf, const ViewPipeline& vp, float length) {
    Vec3 o{};
    drawLine(buf, vp, o, {length, 0.f, 0.f}, 0xFFFF0000); // X = Red
    drawLine(buf, vp, o, {0.f, length, 0.f}, 0xFF00FF00); // Y = Green
    drawLine(buf, vp, o, {0.f, 0.f, length}, 0xFF0000FF); // Z = Blue
}

void drawGrid(RasterBuffer& buf, const ViewPipeline& vp,
    int halfCells, float cellSize, uint32_t color)
{
    float ext = halfCells * cellSize;
    for (int i = -halfCells; i <= halfCells; i++) {
        float t = i * cellSize;
        drawLine(buf, vp, {t, 0.f, -ext}, {t, 0.f,  ext}, color); // Z-parallel lines
        drawLine(buf, vp, {-ext, 0.f, t}, { ext, 0.f, t}, color); // X-parallel lines
    }
}

void drawTriangleWire(RasterBuffer& buf, const ViewPipeline& vp,
    const Vec3& a, const Vec3& b, const Vec3& c, uint32_t color)
{
    drawLine(buf, vp, a, b, color);
    drawLine(buf, vp, b, c, color);
    drawLine(buf, vp, c, a, color);
}

} // namespace Raster3D
