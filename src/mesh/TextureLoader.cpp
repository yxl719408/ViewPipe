#include "mesh/TextureLoader.h"
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>

bool LoadBMP(Texture& tex, const char* filename) {
    FILE* fp = nullptr;
    if (fopen_s(&fp, filename, "rb") != 0 || !fp) return false;

    // BITMAPFILEHEADER: 14 bytes
    uint8_t fhdr[14];
    if (fread(fhdr, 1, 14, fp) != 14 || fhdr[0] != 'B' || fhdr[1] != 'M') {
        fclose(fp); return false;
    }
    uint32_t dataOffset = (uint32_t)fhdr[10]
        | ((uint32_t)fhdr[11] << 8)
        | ((uint32_t)fhdr[12] << 16)
        | ((uint32_t)fhdr[13] << 24);

    // BITMAPINFOHEADER: 40 bytes
    uint8_t ihdr[40];
    if (fread(ihdr, 1, 40, fp) != 40) { fclose(fp); return false; }

    int32_t w = (int32_t)((uint32_t)ihdr[4]
        | ((uint32_t)ihdr[5] << 8)
        | ((uint32_t)ihdr[6] << 16)
        | ((uint32_t)ihdr[7] << 24));
    int32_t h = (int32_t)((uint32_t)ihdr[8]
        | ((uint32_t)ihdr[9] << 8)
        | ((uint32_t)ihdr[10] << 16)
        | ((uint32_t)ihdr[11] << 24));
    uint16_t bitCount    = (uint16_t)(ihdr[14] | (ihdr[15] << 8));
    uint32_t compression = (uint32_t)(ihdr[16] | ((uint32_t)ihdr[17]<<8)
                            | ((uint32_t)ihdr[18]<<16) | ((uint32_t)ihdr[19]<<24));

    if (w <= 0 || h == 0 || compression != 0) { fclose(fp); return false; }
    if (bitCount != 24 && bitCount != 32)      { fclose(fp); return false; }

    bool topDown = (h < 0);
    int  height  = topDown ? -h : h;
    int  bpp     = bitCount / 8;
    int  stride  = ((w * bpp + 3) & ~3);   // row stride, padded to 4 bytes

    tex.w = w;
    tex.h = height;
    tex.pixels.resize((size_t)w * height);

    fseek(fp, (long)dataOffset, SEEK_SET);

    std::vector<uint8_t> row((size_t)stride);
    for (int y = 0; y < height; y++) {
        if (fread(row.data(), 1, (size_t)stride, fp) != (size_t)stride) {
            fclose(fp); return false;
        }
        // BMP bottom-up: row 0 in file = bottom of image; store top-down.
        int destY = topDown ? y : (height - 1 - y);
        uint32_t* dest = tex.pixels.data() + destY * w;
        for (int x = 0; x < w; x++) {
            uint8_t b = row[x * bpp + 0];
            uint8_t g = row[x * bpp + 1];
            uint8_t r = row[x * bpp + 2];
            uint8_t a = (bpp == 4) ? row[x * bpp + 3] : 0xFF;
            dest[x] = ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        }
    }
    fclose(fp);
    return true;
}

bool WriteBMP(const Texture& tex, const char* filename) {
    if (!tex.valid()) return false;

    int w = tex.w, h = tex.h;
    int stride    = ((w * 3 + 3) & ~3);    // 24-bit row, padded to 4 bytes
    int imageSize = stride * h;
    int fileSize  = 14 + 40 + imageSize;

    FILE* fp = nullptr;
    if (fopen_s(&fp, filename, "wb") != 0 || !fp) return false;

    // BITMAPFILEHEADER (14 bytes)
    uint8_t fhdr[14] = {
        'B', 'M',
        (uint8_t)fileSize,       (uint8_t)(fileSize>>8),
        (uint8_t)(fileSize>>16), (uint8_t)(fileSize>>24),
        0, 0, 0, 0,     // reserved
        54, 0, 0, 0     // pixel data offset = 14 + 40
    };
    fwrite(fhdr, 1, 14, fp);

    // BITMAPINFOHEADER (40 bytes)
    uint8_t ihdr[40];
    memset(ihdr, 0, sizeof(ihdr));
    ihdr[0]  = 40;                           // header size
    ihdr[4]  = (uint8_t)w;  ihdr[5]  = (uint8_t)(w>>8);
    ihdr[6]  = (uint8_t)(w>>16); ihdr[7] = (uint8_t)(w>>24);
    ihdr[8]  = (uint8_t)h;  ihdr[9]  = (uint8_t)(h>>8);
    ihdr[10] = (uint8_t)(h>>16); ihdr[11]= (uint8_t)(h>>24);
    ihdr[12] = 1;                            // color planes
    ihdr[14] = 24;                           // bits per pixel
    ihdr[20] = (uint8_t)imageSize; ihdr[21] = (uint8_t)(imageSize>>8);
    ihdr[22] = (uint8_t)(imageSize>>16); ihdr[23] = (uint8_t)(imageSize>>24);
    fwrite(ihdr, 1, 40, fp);

    // Pixel data: bottom-up (file row 0 = visual bottom = our row h-1)
    std::vector<uint8_t> row((size_t)stride, 0);
    for (int y = h - 1; y >= 0; y--) {
        const uint32_t* src = tex.pixels.data() + y * w;
        for (int x = 0; x < w; x++) {
            row[x*3+0] = (uint8_t)( src[x]        & 0xFF);  // B
            row[x*3+1] = (uint8_t)((src[x] >>  8) & 0xFF);  // G
            row[x*3+2] = (uint8_t)((src[x] >> 16) & 0xFF);  // R
        }
        fwrite(row.data(), 1, (size_t)stride, fp);
    }
    fclose(fp);
    return true;
}
