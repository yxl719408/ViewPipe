#pragma once
#include "RasterBuffer.h"
#include "mesh/Texture.h"

namespace Raster2D {

// Bresenham line between integer screen coordinates.
void drawLine(RasterBuffer& buf, int x0, int y0, int x1, int y1, uint32_t color);

// Three edges of a triangle.
void drawTriangleWire(RasterBuffer& buf,
    int x0, int y0, int x1, int y1, int x2, int y2, uint32_t color);

// Filled triangle with per-pixel depth test, single solid color.
// sz is camera-space z (> 0). Depth buffer stores 1/z.
void drawTriangleFilled(RasterBuffer& buf,
    float sx0, float sy0, float sz0,
    float sx1, float sy1, float sz1,
    float sx2, float sy2, float sz2,
    uint32_t color);

// Gouraud-shaded triangle: linearly interpolates the three vertex colors (ARGB)
// across the scanlines alongside the depth test.
// c0/c1/c2 are the per-vertex lit colors produced by LightingStage::computeGouraudLighting.
void drawTriangleGouraud(RasterBuffer& buf,
    float sx0, float sy0, float sz0, uint32_t c0,
    float sx1, float sy1, float sz1, uint32_t c1,
    float sx2, float sy2, float sz2, uint32_t c2);

// Textured + Gouraud-lit triangle.
// Perspective-correct UV: interpolates u/z and v/z linearly, recovers u=(u/z)/(1/z) per pixel.
// Texel color is multiplied by the interpolated Gouraud lit color (channel-wise, [0,255]).
// c0/c1/c2 are per-vertex lit ARGB colors (same source as drawTriangleGouraud).
void drawTriangleTextured(RasterBuffer& buf,
    float sx0, float sy0, float sz0, float u0, float v0, uint32_t c0,
    float sx1, float sy1, float sz1, float u1, float v1, uint32_t c1,
    float sx2, float sy2, float sz2, float u2, float v2, uint32_t c2,
    const Texture& tex);

// Multi-textured + Gouraud-lit triangle (two perspective-correct UV sets).
// blendMode: 0=Modulate(tex0*tex1), 1=Add(tex0+tex1), 2=Lerp(mix by blendFactor).
// Ref: T3DIICHAP09 multi-texture scanline concept.
void drawTriangleMultiTextured(RasterBuffer& buf,
    float sx0, float sy0, float sz0,
    float u0, float v0, float s0, float t0, uint32_t c0,
    float sx1, float sy1, float sz1,
    float u1, float v1, float s1, float t1, uint32_t c1,
    float sx2, float sy2, float sz2,
    float u2, float v2, float s2, float t2, uint32_t c2,
    const Texture& tex0, const Texture& tex1,
    uint8_t blendMode, float blendFactor);

// Alpha-blended triangle: tests depth but does NOT write z-buffer (transparent pass).
// dst = objAlpha * src + (1 - objAlpha) * dst  per pixel.
// When tex == nullptr uses interpolated Gouraud color; otherwise modulates texture.
// Ref: T3DIICHAP08 software alpha-blend pixel write.
void drawTriangleAlphaBlend(RasterBuffer& buf,
    float sx0, float sy0, float sz0, float u0, float v0, uint32_t c0,
    float sx1, float sy1, float sz1, float u1, float v1, uint32_t c1,
    float sx2, float sy2, float sz2, float u2, float v2, uint32_t c2,
    const Texture* tex, float objAlpha);

// Filled screen-space rectangle, no depth test (HUD / overlay use).
void drawRect(RasterBuffer& buf, int x, int y, int w, int h, uint32_t color);

} // namespace Raster2D
