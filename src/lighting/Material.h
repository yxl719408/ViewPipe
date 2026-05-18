#pragma once
#include "math/Vec3.h"

struct Material
{
    Vec3  color = { 1.f, 1.f, 1.f };   // base diffuse color, RGB in [0, 1]
    float ka    = 0.2f;                 // ambient  coefficient
    float kd    = 0.8f;                 // diffuse  coefficient
    float ks    = 0.0f;                 // specular coefficient (reserved)
    float power = 1.f;                  // specular power       (reserved)
};

static constexpr int kMaxMaterials = 256;
extern Material gMaterials[kMaxMaterials];
