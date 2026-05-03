#include "platform/Win32GdiBackBuffer.h"

namespace Win32Gdi {

void present(HDC dc, const RasterBuffer& buf) {
    if (!dc || !buf.pixels || buf.width <= 0 || buf.height <= 0) return;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = buf.width;
    bmi.bmiHeader.biHeight      = -buf.height;  // negative = top-down (row 0 at top)
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    StretchDIBits(dc,
        0, 0, buf.width, buf.height,
        0, 0, buf.width, buf.height,
        buf.pixels, &bmi, DIB_RGB_COLORS, SRCCOPY);
}

} // namespace Win32Gdi
