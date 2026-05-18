#pragma once
#include <vector>
#include <cstdint>
#include "../math/Vec3.h"
#include "../math/Vec4.h"
#include "Texture.h"

struct Triangle
{
    int v0 = 0;
    int v1 = 0;
    int v2 = 0;

    uint32_t color    = 0xffffffff;  // base color (ARGB, set by loader)
    uint32_t litColor = 0xffffffff;  // color after lighting (written by LightingStage)
    uint32_t attr     = 0;
    int      mati     = -1;          // material index into gMaterials[]; -1 = no material

    int   texId = -1;   // index into Mesh::textures; -1 = no texture
    float tu[3] = {};   // per-vertex U coordinates (matches vertex order v0/v1/v2)
    float tv[3] = {};   // per-vertex V coordinates

    // Optional second texture layer for multi-texture blending
    int     texId2      = -1;   // index into Mesh::textures; -1 = no second texture
    float   tu2[3]      = {};
    float   tv2[3]      = {};
    uint8_t blendMode   = 0;    // 0=Modulate, 1=Add, 2=Lerp
    float   blendFactor = 0.5f; // lerp factor (blendMode==2 only)

    float alpha = 1.f;          // per-triangle opacity [0,1] for alpha-blend pass
};

struct Mesh
{
    char name[64];
    int num_vertices = 0;
    int num_polys    = 0;
    std::vector<Vec4>     vertices;
    std::vector<Vec3>     vertexNormals;  // smooth normals, one per vertex (local space)
    std::vector<Triangle> triangles;
    std::vector<Texture>  textures;       // textures loaded from MTL; indexed by Triangle::texId

    float avg_radius = 0.f;
    float max_radius = 0.f;

    void reset()
    {
        num_vertices = 0;
        num_polys = 0;
        avg_radius = 0.0f;
        max_radius = 0.0f;
        vertices.clear();
        vertexNormals.clear();
        triangles.clear();
        textures.clear();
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

