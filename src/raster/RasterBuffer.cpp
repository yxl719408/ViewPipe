#include "raster/RasterBuffer.h"
#include <cstdlib>
#include <cstring>

bool RasterBuffer::alloc(int w, int h) {
    release();
    if (w <= 0 || h <= 0) return false;
    size_t n = static_cast<size_t>(w) * h;
    pixels = static_cast<uint32_t*>(malloc(n * sizeof(uint32_t)));
    zbuf   = static_cast<float*>   (malloc(n * sizeof(float)));
    if (!pixels || !zbuf) { release(); return false; }
    width  = w;
    height = h;
    clear();
    return true;
}

void RasterBuffer::release() {
    ::free(pixels); pixels = nullptr;
    ::free(zbuf);   zbuf   = nullptr;
    width  = 0;
    height = 0;
}

void RasterBuffer::clear(uint32_t color) {
    int n = width * height;
    for (int i = 0; i < n; i++) pixels[i] = color;
    // 0.0f is all-zero bits in IEEE 754; memset is fastest way to fill with 0.0f
    memset(zbuf, 0, static_cast<size_t>(n) * sizeof(float));
}
