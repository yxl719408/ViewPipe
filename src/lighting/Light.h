#pragma once
#include "math/Vec3.h"

enum class LightType
{
    Ambient,
    Directional,   // infinite parallel light
    Point,
    Spot1,         // simplified: point light with fixed direction for diffuse term
    Spot2,         // full spotlight: Lambert * (s·dir)^pf / atten
};

struct Light
{
    bool      active   = false;
    LightType type     = LightType::Ambient;

    Vec3  cAmbient  = {};   // RGB in [0, 1]
    Vec3  cDiffuse  = {};
    Vec3  cSpecular = {};

    Vec3  pos = {};         // world-space position  (Point, Spot1, Spot2)
    Vec3  dir = {};         // world-space direction, unit vector (Directional, Spot1, Spot2)

    float kc = 1.f;         // attenuation: constant
    float kl = 0.f;         //              linear
    float kq = 0.f;         //              quadratic
    float spotPf = 1.f;     // spotlight power factor (integer >= 1, Spot2 only)
};

static constexpr int kMaxLights = 8;
extern Light gLights[kMaxLights];
