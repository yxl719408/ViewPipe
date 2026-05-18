#pragma once
#include <vector>
#include <cstdint>
#include <cmath>

// CPU-side ARGB texture. (0,0) is top-left; V=0 maps to the top row.
// OBJ UV convention has V=0 at bottom, so sample() flips V automatically.
struct Texture {
    int w = 0, h = 0;
    std::vector<uint32_t> pixels;  // ARGB, row-major, top-down

    bool valid() const { return w > 0 && h > 0 && !pixels.empty(); }

    // Nearest-neighbour sample. UV wraps via frac(), V is flipped for OBJ convention.
    inline uint32_t sample(float u, float v) const {
        u = u - floorf(u);                 // wrap to [0,1)
        v = v - floorf(v);
        int tx = static_cast<int>(u * w);  if (tx >= w) tx = w - 1;
        int ty = static_cast<int>((1.f - v) * h); if (ty >= h) ty = h - 1;
        return pixels[ty * w + tx];
    }
};
