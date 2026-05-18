#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "Camera.h"
#include "math/Vec3.h"

// Editor-style orbit + fly camera controller.
// Call applyToCamera() each frame, tick(dt) each frame, route Win32 messages to on*().
//
// Controls:
//   Alt + LMB drag : orbit yaw/pitch around orbitFocus
//   Alt + MMB drag : pan orbitFocus in view plane
//   MMB drag       : pan (same, no Alt needed)
//   Scroll wheel   : zoom (adjust orbitRadius)
//   RMB + WASD     : fly (moves both camera and focus point)
//   RMB + E / Q    : fly up / down
//   F              : focus on point (call focusOn)
//   Home           : reset view
//   P / O          : toggle perspective / orthographic
//   H              : toggle help overlay
struct CameraController {
    Vec3  orbitFocus  = { 0.f, 5.f, 0.f };
    float orbitRadius = 80.f;
    float camYaw      = 0.5f;    // radians
    float camPitch    = 0.4f;    // radians (positive = look down)

    float orbitSensX  = 0.007f;
    float orbitSensY  = 0.007f;
    float panSensX    = 0.002f;  // multiplied by orbitRadius
    float panSensY    = 0.002f;
    float zoomFactor  = 1.12f;   // multiplicative per wheel tick
    float flySpeed    = 40.f;    // world units/second

    bool  orthographic = false;
    bool  showHelp     = false;

    bool  lmbDown  = false;
    bool  mmbDown  = false;
    bool  rmbDown  = false;
    int   lastX    = 0;
    int   lastY    = 0;
    bool  hasMouse = false;

    void applyToCamera(Camera& cam) const;

    void onMouseDown(int btn, int mx, int my);
    void onMouseUp  (int btn, int mx, int my);
    void onMouseMove(int mx, int my);
    void onWheel    (float delta);
    void onKeyDown  (WPARAM vk);

    void tick(float dt);
    void focusOn(Vec3 target, float distance = -1.f);
    void resetView();

private:
    Vec3 fwdVec()   const;
    Vec3 rightVec() const;
};
