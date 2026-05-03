#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "raster/RasterBuffer.h"

// Presents a RasterBuffer to a Win32 window DC using StretchDIBits.
// No DIBSection is maintained; the CPU buffer is blitted directly each frame.
namespace Win32Gdi {

// Call on WM_SIZE to resize the CPU pixel buffer.
inline bool resize(int w, int h, RasterBuffer& buf) {
    return buf.alloc(w, h);
}

// Blit buf.pixels -> window DC. buf must be valid (width/height > 0, pixels != nullptr).
void present(HDC dc, const RasterBuffer& buf);

} // namespace Win32Gdi
