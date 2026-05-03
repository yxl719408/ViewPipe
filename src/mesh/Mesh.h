#pragma once
#include <vector>
#include <cstdint>
#include "../math/Vec4.h"

struct Triangle
{
    int v0 = 0;
    int v1 = 0;
    int v2 = 0;

    uint32_t color = 0xffffffff;
    uint32_t attr = 0;
};

struct Mesh
{
    char name[64];
    int num_vertices = 0;
    int num_polys    = 0;
    std::vector<Vec4> vertices;
    std::vector<Triangle> triangles;

    float avg_radius = 0.f;
    float max_radius = 0.f;

    void reset()
    {
        num_vertices = 0;
        num_polys = 0;
        avg_radius = 0.0f;
        max_radius = 0.0f;
        vertices.clear();
        triangles.clear();
    }
};


// bit manipulation macros
#define SET_BIT(word,bit_flag)   ((word)=((word) | (bit_flag)))
#define RESET_BIT(word,bit_flag) ((word)=((word) & (~bit_flag)))


enum TriangleAttr : uint32_t
{
    TRI_ATTR_2SIDED = 0x0001,
    TRI_ATTR_TRANSPARENT = 0x0002,
    TRI_ATTR_8BITCOLOR = 0x0004,
    TRI_ATTR_RGB16 = 0x0008,
    TRI_ATTR_RGB24 = 0x0010,

    TRI_ATTR_SHADE_PURE = 0x0020,
    TRI_ATTR_SHADE_CONSTANT = TRI_ATTR_SHADE_PURE,

    TRI_ATTR_SHADE_FLAT = 0x0040,
    TRI_ATTR_SHADE_GOURAUD = 0x0080,

    TRI_ATTR_SHADE_PHONG = 0x0100,
    TRI_ATTR_SHADE_FASTPHONG = TRI_ATTR_SHADE_PHONG,

    TRI_ATTR_SHADE_TEXTURE = 0x0200,
};

