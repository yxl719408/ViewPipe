#pragma once
#include "math/Vec3.h"

// Left-handed coordinate convention.
// Camera space: +X right, +Y up, +Z forward.

enum class CameraModel { Euler, UVN };

struct Camera {
    // --- common ---
    Vec3  position = { 0.f, 3.f, -6.f };
    float fovY     = 60.f;   // degrees
    float nearZ    = 0.1f;
    float farZ     = 500.f;

    CameraModel model = CameraModel::Euler;

    // --- Euler model ---
    float yaw   = 0.f;    // radians, positive turns right
    float pitch = 0.3f;   // radians, positive looks down

    // --- UVN model ---
    Vec3 target  = { 0.f, 0.f, 0.f };
    Vec3 worldUp = { 0.f, 1.f, 0.f };

    // --- Orthographic ---
    bool  orthographic = false;
    float orthoSize    = 50.f;  // half-height of ortho viewport in world units
};
