#pragma once
#include <cstdint>

// CPU-side 32-bit pixel buffer + floating-point depth buffer.
// Pixel format: 0xAARRGGBB (ARGB).
// Depth buffer stores 1/z (camera-space): 1/z is linear in screen space,
// so it can be interpolated across scanlines without perspective correction.
// Larger 1/z = closer to camera. Initialized to 0.0f (= 1/infinity, far away).
//
// Compatible with GDI StretchDIBits + BI_RGB when biHeight is negative (top-down).
// (0,0) is top-left; x grows right, y grows down.
struct RasterBuffer {
    int       width  = 0;
    int       height = 0;
    uint32_t* pixels = nullptr;   // heap-allocated, owned
    float*    zbuf   = nullptr;   // same footprint as pixels; stores 1/z per pixel

    ~RasterBuffer() { release(); }

    // (Re)allocates pixel and depth buffers to the given dimensions.
    bool alloc(int w, int h);

    // Frees both buffers.
    void release();

    // Fills pixel buffer with color and resets depth buffer to 0.0f (far).
    void clear(uint32_t color = 0xFF000000);

    // Writes a single pixel with bounds check. Inline for hot-path use.
    inline void putPixel(int x, int y, uint32_t color) {
        if (static_cast<unsigned>(x) < static_cast<unsigned>(width) &&
            static_cast<unsigned>(y) < static_cast<unsigned>(height))
        {
            pixels[y * width + x] = color;
        }
    }
};
