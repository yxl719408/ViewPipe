#include "raster/RasterBuffer.h"
#include <cstdlib>

bool RasterBuffer::alloc(int w, int h) {
    release();
    if (w <= 0 || h <= 0) return false;
    pixels = static_cast<uint32_t*>(malloc(static_cast<size_t>(w) * h * sizeof(uint32_t)));
    if (!pixels) return false;
    width = w;
    height = h;
    clear();
    return true;
}

void RasterBuffer::release() {
    ::free(pixels);
    pixels = nullptr;
    width  = 0;
    height = 0;
}

void RasterBuffer::clear(uint32_t color) {
    int n = width * height;
    for (int i = 0; i < n; i++) pixels[i] = color;
}
