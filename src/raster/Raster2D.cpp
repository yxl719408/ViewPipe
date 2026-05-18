#include "raster/Raster2D.h"
#include <cstdlib>
#include <algorithm>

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

// ---------------------------------------------------------------------------
// Filled triangle with perspective-correct depth test.
//
// Algorithm:
//   1. Sort vertices by y: v0(top) <= v1(mid) <= v2(bottom).
//   2. Convert z to 1/z at each vertex (linear in screen space).
//   3. For each scanline y:
//        - Left boundary: always along the long edge v0->v2.
//        - Right boundary: v0->v1 while y < v1.y, then v1->v2.
//        (swap left/right if v1 falls to the left of v0->v2)
//   4. Per pixel: interpolate 1/z, test depth buffer, write pixel.
//
// Fill convention: top-left (ceil for start, ceil-1 for end), so shared
// edges between adjacent triangles are not double-drawn.
// ---------------------------------------------------------------------------
void drawTriangleFilled(RasterBuffer& buf,
    float sx0, float sy0, float sz0,
    float sx1, float sy1, float sz1,
    float sx2, float sy2, float sz2,
    uint32_t color)
{
    if (!buf.zbuf) return;

    // Sort by y ascending
    if (sy0 > sy1) { std::swap(sx0,sx1); std::swap(sy0,sy1); std::swap(sz0,sz1); }
    if (sy1 > sy2) { std::swap(sx1,sx2); std::swap(sy1,sy2); std::swap(sz1,sz2); }
    if (sy0 > sy1) { std::swap(sx0,sx1); std::swap(sy0,sy1); std::swap(sz0,sz1); }

    float dyTotal = sy2 - sy0;
    if (dyTotal < 1e-4f) return;   // degenerate (horizontal line or point)

    // 1/z is linear in screen space (perspective-correct depth)
    float invZ0 = (sz0 > 0.f) ? 1.f / sz0 : 0.f;
    float invZ1 = (sz1 > 0.f) ? 1.f / sz1 : 0.f;
    float invZ2 = (sz2 > 0.f) ? 1.f / sz2 : 0.f;

    int yStart = std::max((int)ceilf(sy0),          0);
    int yEnd   = std::min((int)ceilf(sy2) - 1, buf.height - 1);

    for (int y = yStart; y <= yEnd; y++) {
        float fy = (float)y;

        // Long edge v0->v2 (always present)
        float t02  = (fy - sy0) / dyTotal;
        float xA   = sx0 + (sx2 - sx0) * t02;
        float izA  = invZ0 + (invZ2 - invZ0) * t02;

        // Short edge: upper half v0->v1, lower half v1->v2
        float xB, izB;
        float dy01 = sy1 - sy0;
        float dy12 = sy2 - sy1;
        if (fy < sy1 || dy12 < 1e-4f) {
            float t = (dy01 > 1e-4f) ? (fy - sy0) / dy01 : 0.f;
            xB  = sx0 + (sx1 - sx0) * t;
            izB = invZ0 + (invZ1 - invZ0) * t;
        } else {
            float t = (dy12 > 1e-4f) ? (fy - sy1) / dy12 : 0.f;
            xB  = sx1 + (sx2 - sx1) * t;
            izB = invZ1 + (invZ2 - invZ1) * t;
        }

        // Ensure left <= right
        if (xA > xB) { std::swap(xA, xB); std::swap(izA, izB); }

        int xStart = std::max((int)ceilf(xA),         0);
        int xEnd   = std::min((int)ceilf(xB) - 1, buf.width - 1);
        if (xStart > xEnd) continue;

        // Per-scanline 1/z step (no division in inner loop)
        float dxSpan = xB - xA;
        float dIz    = (dxSpan > 1e-4f) ? (izB - izA) / dxSpan : 0.f;
        float iz     = izA + dIz * ((float)xStart - xA);

        uint32_t* row = buf.pixels + y * buf.width;
        float*    zr  = buf.zbuf   + y * buf.width;

        for (int x = xStart; x <= xEnd; x++) {
            if (iz > zr[x]) {
                zr[x]  = iz;
                row[x] = color;
            }
            iz += dIz;
        }
    }
}

// ---------------------------------------------------------------------------
// Gouraud-shaded triangle
//
// Same scanline structure as drawTriangleFilled.
// Three extra attributes R, G, B (float, [0,255]) are interpolated linearly
// in screen space alongside 1/z, then packed to ARGB per pixel.
// ---------------------------------------------------------------------------
void drawTriangleGouraud(RasterBuffer& buf,
    float sx0, float sy0, float sz0, uint32_t c0,
    float sx1, float sy1, float sz1, uint32_t c1,
    float sx2, float sy2, float sz2, uint32_t c2)
{
    if (!buf.zbuf) return;

    // Sort by y ascending (carry color alongside each vertex)
    auto swapVert = [&](float& x0, float& y0, float& z0, uint32_t& col0,
                        float& x1, float& y1, float& z1, uint32_t& col1) {
        std::swap(x0,x1); std::swap(y0,y1); std::swap(z0,z1); std::swap(col0,col1);
    };
    if (sy0 > sy1) swapVert(sx0,sy0,sz0,c0, sx1,sy1,sz1,c1);
    if (sy1 > sy2) swapVert(sx1,sy1,sz1,c1, sx2,sy2,sz2,c2);
    if (sy0 > sy1) swapVert(sx0,sy0,sz0,c0, sx1,sy1,sz1,c1);

    float dyTotal = sy2 - sy0;
    if (dyTotal < 1e-4f) return;

    // Unpack colors to float channels [0, 255]
    auto R = [](uint32_t c) { return (float)((c >> 16) & 0xFF); };
    auto G = [](uint32_t c) { return (float)((c >>  8) & 0xFF); };
    auto B = [](uint32_t c) { return (float)( c        & 0xFF); };

    float r0 = R(c0), g0 = G(c0), b0 = B(c0);
    float r1 = R(c1), g1 = G(c1), b1 = B(c1);
    float r2 = R(c2), g2 = G(c2), b2 = B(c2);

    float iz0 = (sz0 > 0.f) ? 1.f/sz0 : 0.f;
    float iz1 = (sz1 > 0.f) ? 1.f/sz1 : 0.f;
    float iz2 = (sz2 > 0.f) ? 1.f/sz2 : 0.f;

    int yStart = std::max((int)ceilf(sy0),          0);
    int yEnd   = std::min((int)ceilf(sy2) - 1, buf.height - 1);

    for (int y = yStart; y <= yEnd; y++) {
        float fy  = (float)y;
        float t02 = (fy - sy0) / dyTotal;

        // Long edge v0->v2
        float xA  = sx0 + (sx2 - sx0) * t02;
        float izA = iz0 + (iz2 - iz0) * t02;
        float rA  = r0  + (r2  - r0)  * t02;
        float gA  = g0  + (g2  - g0)  * t02;
        float bA  = b0  + (b2  - b0)  * t02;

        // Short edge
        float xB, izB, rB, gB, bB;
        float dy01 = sy1 - sy0, dy12 = sy2 - sy1;
        if (fy < sy1 || dy12 < 1e-4f) {
            float t = (dy01 > 1e-4f) ? (fy - sy0) / dy01 : 0.f;
            xB = sx0+(sx1-sx0)*t; izB=iz0+(iz1-iz0)*t;
            rB=r0+(r1-r0)*t; gB=g0+(g1-g0)*t; bB=b0+(b1-b0)*t;
        } else {
            float t = (dy12 > 1e-4f) ? (fy - sy1) / dy12 : 0.f;
            xB = sx1+(sx2-sx1)*t; izB=iz1+(iz2-iz1)*t;
            rB=r1+(r2-r1)*t; gB=g1+(g2-g1)*t; bB=b1+(b2-b1)*t;
        }

        if (xA > xB) {
            std::swap(xA,xB); std::swap(izA,izB);
            std::swap(rA,rB); std::swap(gA,gB); std::swap(bA,bB);
        }

        int xStart = std::max((int)ceilf(xA),         0);
        int xEnd   = std::min((int)ceilf(xB) - 1, buf.width - 1);
        if (xStart > xEnd) continue;

        float dxSpan = xB - xA;
        float dIz = 0.f, dR = 0.f, dG = 0.f, dB = 0.f;
        if (dxSpan > 1e-4f) {
            float inv = 1.f / dxSpan;
            dIz = (izB - izA) * inv;
            dR  = (rB  - rA)  * inv;
            dG  = (gB  - gA)  * inv;
            dB  = (bB  - bA)  * inv;
        }

        float offset = (float)xStart - xA;
        float iz = izA + dIz * offset;
        float rc = rA  + dR  * offset;
        float gc = gA  + dG  * offset;
        float bc = bA  + dB  * offset;

        uint32_t* row = buf.pixels + y * buf.width;
        float*    zr  = buf.zbuf   + y * buf.width;

        for (int x = xStart; x <= xEnd; x++) {
            if (iz > zr[x]) {
                zr[x] = iz;
                uint8_t ri = rc < 0.f ? 0 : rc > 255.f ? 255 : (uint8_t)rc;
                uint8_t gi = gc < 0.f ? 0 : gc > 255.f ? 255 : (uint8_t)gc;
                uint8_t bi = bc < 0.f ? 0 : bc > 255.f ? 255 : (uint8_t)bc;
                row[x] = 0xFF000000u | ((uint32_t)ri << 16) | ((uint32_t)gi << 8) | bi;
            }
            iz += dIz; rc += dR; gc += dG; bc += dB;
        }
    }
}

// ---------------------------------------------------------------------------
// Textured + Gouraud-lit triangle (perspective-correct UV)
//
// Interpolates per scanline:
//   iz   = 1/z         (depth, linear in screen space)
//   uz   = u/z         (perspective-correct U numerator)
//   vz   = v/z         (perspective-correct V numerator)
//   r,g,b              (Gouraud lighting factor, float [0,255])
//
// Per pixel:
//   u = uz/iz,  v = vz/iz  (perspective divide; Texture::sample flips V for OBJ)
//   texel = tex.sample(u, v)
//   output = texel * (r/255, g/255, b/255)    (modulate texture by lighting)
// ---------------------------------------------------------------------------
void drawTriangleTextured(RasterBuffer& buf,
    float sx0, float sy0, float sz0, float u0, float v0, uint32_t c0,
    float sx1, float sy1, float sz1, float u1, float v1, uint32_t c1,
    float sx2, float sy2, float sz2, float u2, float v2, uint32_t c2,
    const Texture& tex)
{
    if (!buf.zbuf || !tex.valid()) return;

    auto swapVert = [](float& xa, float& ya, float& za, float& ua, float& va, uint32_t& ca,
                       float& xb, float& yb, float& zb, float& ub, float& vb, uint32_t& cb) {
        std::swap(xa, xb); std::swap(ya, yb); std::swap(za, zb);
        std::swap(ua, ub); std::swap(va, vb); std::swap(ca, cb);
    };
    if (sy0 > sy1) swapVert(sx0,sy0,sz0,u0,v0,c0, sx1,sy1,sz1,u1,v1,c1);
    if (sy1 > sy2) swapVert(sx1,sy1,sz1,u1,v1,c1, sx2,sy2,sz2,u2,v2,c2);
    if (sy0 > sy1) swapVert(sx0,sy0,sz0,u0,v0,c0, sx1,sy1,sz1,u1,v1,c1);

    float dyTotal = sy2 - sy0;
    if (dyTotal < 1e-4f) return;

    float iz0 = (sz0 > 0.f) ? 1.f / sz0 : 0.f;
    float iz1 = (sz1 > 0.f) ? 1.f / sz1 : 0.f;
    float iz2 = (sz2 > 0.f) ? 1.f / sz2 : 0.f;

    // Premultiply UV by 1/z for perspective-correct interpolation
    float uz0 = u0 * iz0, vz0 = v0 * iz0;
    float uz1 = u1 * iz1, vz1 = v1 * iz1;
    float uz2 = u2 * iz2, vz2 = v2 * iz2;

    auto R = [](uint32_t c) { return (float)((c >> 16) & 0xFF); };
    auto G = [](uint32_t c) { return (float)((c >>  8) & 0xFF); };
    auto B = [](uint32_t c) { return (float)( c        & 0xFF); };

    float r0=R(c0), g0=G(c0), b0=B(c0);
    float r1=R(c1), g1=G(c1), b1=B(c1);
    float r2=R(c2), g2=G(c2), b2=B(c2);

    int yStart = std::max((int)ceilf(sy0),          0);
    int yEnd   = std::min((int)ceilf(sy2) - 1, buf.height - 1);

    for (int y = yStart; y <= yEnd; y++) {
        float fy  = (float)y;
        float t02 = (fy - sy0) / dyTotal;

        // Long edge v0->v2
        float xA  = sx0 + (sx2 - sx0) * t02;
        float izA = iz0 + (iz2 - iz0) * t02;
        float uzA = uz0 + (uz2 - uz0) * t02;
        float vzA = vz0 + (vz2 - vz0) * t02;
        float rA  = r0  + (r2  - r0 ) * t02;
        float gA  = g0  + (g2  - g0 ) * t02;
        float bA  = b0  + (b2  - b0 ) * t02;

        // Short edge
        float xB, izB, uzB, vzB, rB, gB, bB;
        float dy01 = sy1 - sy0, dy12 = sy2 - sy1;
        if (fy < sy1 || dy12 < 1e-4f) {
            float t = (dy01 > 1e-4f) ? (fy - sy0) / dy01 : 0.f;
            xB=sx0+(sx1-sx0)*t; izB=iz0+(iz1-iz0)*t;
            uzB=uz0+(uz1-uz0)*t; vzB=vz0+(vz1-vz0)*t;
            rB=r0+(r1-r0)*t; gB=g0+(g1-g0)*t; bB=b0+(b1-b0)*t;
        } else {
            float t = (dy12 > 1e-4f) ? (fy - sy1) / dy12 : 0.f;
            xB=sx1+(sx2-sx1)*t; izB=iz1+(iz2-iz1)*t;
            uzB=uz1+(uz2-uz1)*t; vzB=vz1+(vz2-vz1)*t;
            rB=r1+(r2-r1)*t; gB=g1+(g2-g1)*t; bB=b1+(b2-b1)*t;
        }

        if (xA > xB) {
            std::swap(xA,xB); std::swap(izA,izB);
            std::swap(uzA,uzB); std::swap(vzA,vzB);
            std::swap(rA,rB); std::swap(gA,gB); std::swap(bA,bB);
        }

        int xStart = std::max((int)ceilf(xA),         0);
        int xEnd   = std::min((int)ceilf(xB) - 1, buf.width - 1);
        if (xStart > xEnd) continue;

        float dxSpan = xB - xA;
        float dIz=0.f, dUz=0.f, dVz=0.f, dR=0.f, dG=0.f, dB=0.f;
        if (dxSpan > 1e-4f) {
            float inv = 1.f / dxSpan;
            dIz=(izB-izA)*inv; dUz=(uzB-uzA)*inv; dVz=(vzB-vzA)*inv;
            dR=(rB-rA)*inv;    dG=(gB-gA)*inv;    dB=(bB-bA)*inv;
        }

        float offset = (float)xStart - xA;
        float iz = izA + dIz*offset;
        float uz = uzA + dUz*offset;
        float vz = vzA + dVz*offset;
        float rc = rA  + dR *offset;
        float gc = gA  + dG *offset;
        float bc = bA  + dB *offset;

        uint32_t* row = buf.pixels + y * buf.width;
        float*    zr  = buf.zbuf   + y * buf.width;

        for (int x = xStart; x <= xEnd; x++) {
            if (iz > zr[x]) {
                zr[x] = iz;
                // Perspective-correct UV recovery
                float invIz = (iz > 1e-9f) ? 1.f / iz : 0.f;
                uint32_t texel = tex.sample(uz * invIz, vz * invIz);
                // Modulate texel by Gouraud lighting factor
                float tr = (float)((texel >> 16) & 0xFF);
                float tg = (float)((texel >>  8) & 0xFF);
                float tb = (float)( texel         & 0xFF);
                uint8_t ri = (uint8_t)(tr * rc * (1.f / 255.f) < 255.f ? tr * rc * (1.f / 255.f) : 255.f);
                uint8_t gi = (uint8_t)(tg * gc * (1.f / 255.f) < 255.f ? tg * gc * (1.f / 255.f) : 255.f);
                uint8_t bi = (uint8_t)(tb * bc * (1.f / 255.f) < 255.f ? tb * bc * (1.f / 255.f) : 255.f);
                row[x] = 0xFF000000u | ((uint32_t)ri<<16) | ((uint32_t)gi<<8) | bi;
            }
            iz+=dIz; uz+=dUz; vz+=dVz; rc+=dR; gc+=dG; bc+=dB;
        }
    }
}

// ---------------------------------------------------------------------------
// Multi-textured + Gouraud-lit triangle
//
// Identical scanline structure to drawTriangleTextured, with an additional
// second UV set (sz/tz = s/z, t/z) interpolated in parallel.
// Per pixel, both textures are sampled then combined:
//   Modulate  : out = clamp(tex0 * tex1 / 255)
//   Add       : out = clamp(tex0 + tex1)
//   Lerp      : out = lerp(tex0, tex1, blendFactor)
// Then modulated by Gouraud lighting factor.
// Ref: T3DIICHAP09 – dual-texture perspective scanline.
// ---------------------------------------------------------------------------
void drawTriangleMultiTextured(RasterBuffer& buf,
    float sx0, float sy0, float sz0,
    float u0, float v0, float s0, float t0, uint32_t c0,
    float sx1, float sy1, float sz1,
    float u1, float v1, float s1, float t1, uint32_t c1,
    float sx2, float sy2, float sz2,
    float u2, float v2, float s2, float t2, uint32_t c2,
    const Texture& tex0, const Texture& tex1,
    uint8_t blendMode, float blendFactor)
{
    if (!buf.zbuf || !tex0.valid() || !tex1.valid()) return;

    auto swapAll = [](
        float& xa, float& ya, float& za, float& ua, float& va,
        float& sa, float& ta, uint32_t& ca,
        float& xb, float& yb, float& zb, float& ub, float& vb,
        float& sb, float& tb, uint32_t& cb)
    {
        std::swap(xa,xb); std::swap(ya,yb); std::swap(za,zb);
        std::swap(ua,ub); std::swap(va,vb); std::swap(sa,sb); std::swap(ta,tb);
        std::swap(ca,cb);
    };
    if (sy0 > sy1) swapAll(sx0,sy0,sz0,u0,v0,s0,t0,c0, sx1,sy1,sz1,u1,v1,s1,t1,c1);
    if (sy1 > sy2) swapAll(sx1,sy1,sz1,u1,v1,s1,t1,c1, sx2,sy2,sz2,u2,v2,s2,t2,c2);
    if (sy0 > sy1) swapAll(sx0,sy0,sz0,u0,v0,s0,t0,c0, sx1,sy1,sz1,u1,v1,s1,t1,c1);

    float dyTotal = sy2 - sy0;
    if (dyTotal < 1e-4f) return;

    float iz0 = (sz0 > 0.f) ? 1.f / sz0 : 0.f;
    float iz1 = (sz1 > 0.f) ? 1.f / sz1 : 0.f;
    float iz2 = (sz2 > 0.f) ? 1.f / sz2 : 0.f;

    float uz0=u0*iz0, vz0=v0*iz0, uz1=u1*iz1, vz1=v1*iz1, uz2=u2*iz2, vz2=v2*iz2;
    float sz_0=s0*iz0, tz0=t0*iz0, sz_1=s1*iz1, tz1=t1*iz1, sz_2=s2*iz2, tz2=t2*iz2;

    auto R = [](uint32_t c) { return (float)((c >> 16) & 0xFF); };
    auto G = [](uint32_t c) { return (float)((c >>  8) & 0xFF); };
    auto B = [](uint32_t c) { return (float)( c        & 0xFF); };

    float r0=R(c0), g0=G(c0), b0=B(c0);
    float r1=R(c1), g1=G(c1), b1=B(c1);
    float r2=R(c2), g2=G(c2), b2=B(c2);

    int yStart = std::max((int)ceilf(sy0), 0);
    int yEnd   = std::min((int)ceilf(sy2) - 1, buf.height - 1);

    for (int y = yStart; y <= yEnd; y++) {
        float fy = (float)y;
        float t02 = (fy - sy0) / dyTotal;

        float xA   = sx0 + (sx2 - sx0) * t02;
        float izA  = iz0 + (iz2 - iz0) * t02;
        float uzA  = uz0 + (uz2 - uz0) * t02, vzA = vz0 + (vz2 - vz0) * t02;
        float szA  = sz_0+ (sz_2- sz_0)* t02, tzA = tz0 + (tz2 - tz0) * t02;
        float rA   = r0  + (r2  - r0 ) * t02, gA  = g0 + (g2-g0)*t02, bA = b0+(b2-b0)*t02;

        float xB, izB, uzB, vzB, szB, tzB, rB, gB, bB;
        float dy01 = sy1 - sy0, dy12 = sy2 - sy1;
        if (fy < sy1 || dy12 < 1e-4f) {
            float t = (dy01 > 1e-4f) ? (fy - sy0) / dy01 : 0.f;
            xB=sx0+(sx1-sx0)*t; izB=iz0+(iz1-iz0)*t;
            uzB=uz0+(uz1-uz0)*t; vzB=vz0+(vz1-vz0)*t;
            szB=sz_0+(sz_1-sz_0)*t; tzB=tz0+(tz1-tz0)*t;
            rB=r0+(r1-r0)*t; gB=g0+(g1-g0)*t; bB=b0+(b1-b0)*t;
        } else {
            float t = (dy12 > 1e-4f) ? (fy - sy1) / dy12 : 0.f;
            xB=sx1+(sx2-sx1)*t; izB=iz1+(iz2-iz1)*t;
            uzB=uz1+(uz2-uz1)*t; vzB=vz1+(vz2-vz1)*t;
            szB=sz_1+(sz_2-sz_1)*t; tzB=tz1+(tz2-tz1)*t;
            rB=r1+(r2-r1)*t; gB=g1+(g2-g1)*t; bB=b1+(b2-b1)*t;
        }

        if (xA > xB) {
            std::swap(xA,xB); std::swap(izA,izB);
            std::swap(uzA,uzB); std::swap(vzA,vzB); std::swap(szA,szB); std::swap(tzA,tzB);
            std::swap(rA,rB); std::swap(gA,gB); std::swap(bA,bB);
        }

        int xStart = std::max((int)ceilf(xA), 0);
        int xEnd   = std::min((int)ceilf(xB) - 1, buf.width - 1);
        if (xStart > xEnd) continue;

        float dxSpan = xB - xA;
        float dIz=0.f, dUz=0.f, dVz=0.f, dSz=0.f, dTz=0.f, dR=0.f, dG=0.f, dB=0.f;
        if (dxSpan > 1e-4f) {
            float inv = 1.f / dxSpan;
            dIz=(izB-izA)*inv; dUz=(uzB-uzA)*inv; dVz=(vzB-vzA)*inv;
            dSz=(szB-szA)*inv; dTz=(tzB-tzA)*inv;
            dR=(rB-rA)*inv; dG=(gB-gA)*inv; dB=(bB-bA)*inv;
        }

        float offset = (float)xStart - xA;
        float iz = izA+dIz*offset, uz=uzA+dUz*offset, vz=vzA+dVz*offset;
        float sz_v=szA+dSz*offset, tz_v=tzA+dTz*offset;
        float rc=rA+dR*offset, gc=gA+dG*offset, bc=bA+dB*offset;

        uint32_t* row = buf.pixels + y * buf.width;
        float*    zr  = buf.zbuf   + y * buf.width;

        for (int x = xStart; x <= xEnd; x++) {
            if (iz > zr[x]) {
                zr[x] = iz;
                float invIz = (iz > 1e-9f) ? 1.f / iz : 0.f;
                uint32_t ta = tex0.sample(uz * invIz, vz * invIz);
                uint32_t tb = tex1.sample(sz_v * invIz, tz_v * invIz);

                float r_out, g_out, b_out;
                if (blendMode == 1) {
                    // Add
                    r_out = std::min(255.f, (float)((ta>>16)&0xFF) + (float)((tb>>16)&0xFF));
                    g_out = std::min(255.f, (float)((ta>>8) &0xFF) + (float)((tb>>8) &0xFF));
                    b_out = std::min(255.f, (float)(ta       &0xFF) + (float)(tb       &0xFF));
                } else if (blendMode == 2) {
                    // Lerp
                    float f = blendFactor;
                    r_out = (float)((ta>>16)&0xFF)*(1.f-f) + (float)((tb>>16)&0xFF)*f;
                    g_out = (float)((ta>>8) &0xFF)*(1.f-f) + (float)((tb>>8) &0xFF)*f;
                    b_out = (float)(ta       &0xFF)*(1.f-f) + (float)(tb       &0xFF)*f;
                } else {
                    // Modulate (default)
                    r_out = (float)((ta>>16)&0xFF) * (float)((tb>>16)&0xFF) * (1.f/255.f);
                    g_out = (float)((ta>>8) &0xFF) * (float)((tb>>8) &0xFF) * (1.f/255.f);
                    b_out = (float)(ta       &0xFF) * (float)(tb       &0xFF) * (1.f/255.f);
                }
                // Modulate by Gouraud lighting
                uint8_t ri = (uint8_t)std::min(255.f, r_out * rc * (1.f/255.f));
                uint8_t gi = (uint8_t)std::min(255.f, g_out * gc * (1.f/255.f));
                uint8_t bi = (uint8_t)std::min(255.f, b_out * bc * (1.f/255.f));
                row[x] = 0xFF000000u | ((uint32_t)ri<<16) | ((uint32_t)gi<<8) | bi;
            }
            iz+=dIz; uz+=dUz; vz+=dVz; sz_v+=dSz; tz_v+=dTz; rc+=dR; gc+=dG; bc+=dB;
        }
    }
}

// ---------------------------------------------------------------------------
// Alpha-blended triangle
//
// Scanline structure identical to drawTriangleTextured, except:
//   - z-buffer is tested but NOT written (transparent pass)
//   - pixel color is alpha-blended with existing framebuffer content
//
// dst = alpha * src + (1 - alpha) * dst   per channel
// Ref: T3DIICHAP08 – software alpha blend in scanline fill.
// ---------------------------------------------------------------------------
void drawTriangleAlphaBlend(RasterBuffer& buf,
    float sx0, float sy0, float sz0, float u0, float v0, uint32_t c0,
    float sx1, float sy1, float sz1, float u1, float v1, uint32_t c1,
    float sx2, float sy2, float sz2, float u2, float v2, uint32_t c2,
    const Texture* tex, float objAlpha)
{
    if (!buf.zbuf) return;
    if (objAlpha <= 0.f) return;

    auto swapVert = [](float& xa, float& ya, float& za, float& ua, float& va, uint32_t& ca,
                       float& xb, float& yb, float& zb, float& ub, float& vb, uint32_t& cb) {
        std::swap(xa,xb); std::swap(ya,yb); std::swap(za,zb);
        std::swap(ua,ub); std::swap(va,vb); std::swap(ca,cb);
    };
    if (sy0 > sy1) swapVert(sx0,sy0,sz0,u0,v0,c0, sx1,sy1,sz1,u1,v1,c1);
    if (sy1 > sy2) swapVert(sx1,sy1,sz1,u1,v1,c1, sx2,sy2,sz2,u2,v2,c2);
    if (sy0 > sy1) swapVert(sx0,sy0,sz0,u0,v0,c0, sx1,sy1,sz1,u1,v1,c1);

    float dyTotal = sy2 - sy0;
    if (dyTotal < 1e-4f) return;

    float iz0 = (sz0 > 0.f) ? 1.f / sz0 : 0.f;
    float iz1 = (sz1 > 0.f) ? 1.f / sz1 : 0.f;
    float iz2 = (sz2 > 0.f) ? 1.f / sz2 : 0.f;

    float uz0 = u0*iz0, vz0 = v0*iz0;
    float uz1 = u1*iz1, vz1 = v1*iz1;
    float uz2 = u2*iz2, vz2 = v2*iz2;

    auto R = [](uint32_t c) { return (float)((c >> 16) & 0xFF); };
    auto G = [](uint32_t c) { return (float)((c >>  8) & 0xFF); };
    auto B = [](uint32_t c) { return (float)( c        & 0xFF); };
    float r0=R(c0), g0=G(c0), b0=B(c0);
    float r1=R(c1), g1=G(c1), b1=B(c1);
    float r2=R(c2), g2=G(c2), b2=B(c2);

    int yStart = std::max((int)ceilf(sy0), 0);
    int yEnd   = std::min((int)ceilf(sy2) - 1, buf.height - 1);

    for (int y = yStart; y <= yEnd; y++) {
        float fy  = (float)y;
        float t02 = (fy - sy0) / dyTotal;

        float xA  = sx0 + (sx2 - sx0) * t02;
        float izA = iz0 + (iz2 - iz0) * t02;
        float uzA = uz0 + (uz2 - uz0) * t02, vzA = vz0 + (vz2 - vz0) * t02;
        float rA  = r0  + (r2 - r0) * t02,   gA  = g0 + (g2-g0)*t02, bA = b0+(b2-b0)*t02;

        float xB, izB, uzB, vzB, rB, gB, bB;
        float dy01 = sy1 - sy0, dy12 = sy2 - sy1;
        if (fy < sy1 || dy12 < 1e-4f) {
            float t = (dy01 > 1e-4f) ? (fy - sy0) / dy01 : 0.f;
            xB=sx0+(sx1-sx0)*t; izB=iz0+(iz1-iz0)*t;
            uzB=uz0+(uz1-uz0)*t; vzB=vz0+(vz1-vz0)*t;
            rB=r0+(r1-r0)*t; gB=g0+(g1-g0)*t; bB=b0+(b1-b0)*t;
        } else {
            float t = (dy12 > 1e-4f) ? (fy - sy1) / dy12 : 0.f;
            xB=sx1+(sx2-sx1)*t; izB=iz1+(iz2-iz1)*t;
            uzB=uz1+(uz2-uz1)*t; vzB=vz1+(vz2-vz1)*t;
            rB=r1+(r2-r1)*t; gB=g1+(g2-g1)*t; bB=b1+(b2-b1)*t;
        }

        if (xA > xB) {
            std::swap(xA,xB); std::swap(izA,izB);
            std::swap(uzA,uzB); std::swap(vzA,vzB);
            std::swap(rA,rB); std::swap(gA,gB); std::swap(bA,bB);
        }

        int xStart = std::max((int)ceilf(xA), 0);
        int xEnd   = std::min((int)ceilf(xB) - 1, buf.width - 1);
        if (xStart > xEnd) continue;

        float dxSpan = xB - xA;
        float dIz=0.f,dUz=0.f,dVz=0.f,dR=0.f,dG=0.f,dBv=0.f;
        if (dxSpan > 1e-4f) {
            float inv = 1.f / dxSpan;
            dIz=(izB-izA)*inv; dUz=(uzB-uzA)*inv; dVz=(vzB-vzA)*inv;
            dR=(rB-rA)*inv; dG=(gB-gA)*inv; dBv=(bB-bA)*inv;
        }
        float offset = (float)xStart - xA;
        float iz=izA+dIz*offset, uz=uzA+dUz*offset, vz=vzA+dVz*offset;
        float rc=rA+dR*offset, gc=gA+dG*offset, bc=bA+dBv*offset;

        uint32_t* row = buf.pixels + y * buf.width;
        float*    zr  = buf.zbuf   + y * buf.width;

        for (int x = xStart; x <= xEnd; x++) {
            if (iz > zr[x]) {   // in front of opaque geometry — draw, but NO z-write
                float invIz = (iz > 1e-9f) ? 1.f / iz : 0.f;
                float srcR, srcG, srcB;
                if (tex) {
                    uint32_t texel = tex->sample(uz * invIz, vz * invIz);
                    srcR = (float)((texel>>16)&0xFF) * rc * (1.f/255.f);
                    srcG = (float)((texel>>8) &0xFF) * gc * (1.f/255.f);
                    srcB = (float)(texel       &0xFF) * bc * (1.f/255.f);
                } else {
                    srcR = rc; srcG = gc; srcB = bc;
                }
                // Alpha blend: dst = objAlpha * src + (1 - objAlpha) * dst
                uint32_t dst = row[x];
                float dstR = (float)((dst>>16)&0xFF);
                float dstG = (float)((dst>>8) &0xFF);
                float dstB = (float)( dst      &0xFF);
                float a = objAlpha;
                float outR = a * srcR + (1.f - a) * dstR;
                float outG = a * srcG + (1.f - a) * dstG;
                float outB = a * srcB + (1.f - a) * dstB;
                uint8_t ri = (uint8_t)std::min(255.f, outR);
                uint8_t gi = (uint8_t)std::min(255.f, outG);
                uint8_t bi = (uint8_t)std::min(255.f, outB);
                row[x] = 0xFF000000u | ((uint32_t)ri<<16) | ((uint32_t)gi<<8) | bi;
                // deliberately skip: zr[x] = iz
            }
            iz+=dIz; uz+=dUz; vz+=dVz; rc+=dR; gc+=dG; bc+=dBv;
        }
    }
}

// ---------------------------------------------------------------------------
// Screen-space filled rectangle (no depth test, for HUD overlays)
// ---------------------------------------------------------------------------
void drawRect(RasterBuffer& buf, int x, int y, int w, int h, uint32_t color) {
    int x0 = std::max(x, 0), x1 = std::min(x + w - 1, buf.width  - 1);
    int y0 = std::max(y, 0), y1 = std::min(y + h - 1, buf.height - 1);
    for (int ry = y0; ry <= y1; ry++) {
        uint32_t* row = buf.pixels + ry * buf.width;
        for (int rx = x0; rx <= x1; rx++)
            row[rx] = color;
    }
}

} // namespace Raster2D
