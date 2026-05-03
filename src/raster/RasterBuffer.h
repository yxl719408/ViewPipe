#pragma once
#include <cstdint>

// CPU-side 32-bit pixel buffer. Format: 0xAARRGGBB (ARGB).
// Compatible with GDI StretchDIBits + BI_RGB when biHeight is negative (top-down).
// (0,0) is top-left; x grows right, y grows down.
struct RasterBuffer {
    int       width  = 0;
    int       height = 0;
    uint32_t* pixels = nullptr;   // heap-allocated, owned

    ~RasterBuffer() { release(); }

    // (Re)allocates to the given dimensions. Clears to black.
    bool alloc(int w, int h);

    // Frees pixel memory.
    void release();

    // Fills entire buffer with a solid color (default: opaque black).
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
