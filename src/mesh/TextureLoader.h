#pragma once
#include "Texture.h"

// Loads an uncompressed 24-bit or 32-bit BMP file into a Texture.
// Returns true on success. Supports bottom-up and top-down scanlines.
bool LoadBMP(Texture& tex, const char* filename);

// Writes a Texture to an uncompressed 24-bit BMP file (bottom-up scanlines).
// Returns true on success.
bool WriteBMP(const Texture& tex, const char* filename);
