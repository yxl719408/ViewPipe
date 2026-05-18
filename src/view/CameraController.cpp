#include "view/CameraController.h"
#include "math/MathUtil.h"
#include <cmath>
#include <algorithm>

// ---- private helpers -------------------------------------------------------

Vec3 CameraController::fwdVec() const {
    float cy = cosf(camYaw), sy = sinf(camYaw);
    float cp = cosf(camPitch), sp = sinf(camPitch);
    return { sy * cp, -sp, cy * cp };
}

Vec3 CameraController::rightVec() const {
    Vec3 fwd = fwdVec();
    Vec3 wUp = { 0.f, 1.f, 0.f };
    return wUp.cross(fwd).normalized();
}

// ---- public ----------------------------------------------------------------

void CameraController::applyToCamera(Camera& cam) const {
    cam.model         = CameraModel::Euler;
    cam.yaw           = camYaw;
    cam.pitch         = camPitch;
    cam.orthographic  = orthographic;
    // Orbit: position = focus - fwd * radius
    cam.position = orbitFocus + fwdVec() * (-orbitRadius);
}

void CameraController::onMouseDown(int btn, int mx, int my) {
    if (btn == 0) lmbDown = true;
    if (btn == 1) mmbDown = true;
    if (btn == 2) rmbDown = true;
    lastX = mx; lastY = my; hasMouse = true;
}

void CameraController::onMouseUp(int btn, int /*mx*/, int /*my*/) {
    if (btn == 0) lmbDown = false;
    if (btn == 1) mmbDown = false;
    if (btn == 2) rmbDown = false;
}

void CameraController::onMouseMove(int mx, int my) {
    if (!hasMouse) { lastX = mx; lastY = my; hasMouse = true; return; }
    int dx = mx - lastX;
    int dy = my - lastY;
    lastX = mx; lastY = my;
    if (dx == 0 && dy == 0) return;

    bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;

    if (alt && lmbDown) {
        // Orbit rotation
        camYaw   += dx * orbitSensX;
        camPitch += dy * orbitSensY;
        camPitch = std::clamp(camPitch, -1.48f, 1.48f);
    } else if (mmbDown) {
        // Pan: translate orbitFocus in view-plane
        Vec3 right  = rightVec();
        Vec3 fwd    = fwdVec();
        // View-up: orthogonalize worldUp against forward to get screen-vertical axis.
        // Avoids depending on the cross-product operand order between fwd and right.
        Vec3 wUp    = { 0.f, 1.f, 0.f };
        float  d    = wUp.dot(fwd);
        Vec3   up   = (wUp - fwd * d).normalized();
        float scale = orbitRadius * 0.001f;
        // "grab" pan: scene follows cursor (negative dx = move focus opposite to mouse)
        orbitFocus = orbitFocus + right * (-dx * scale) + up * (dy * scale);
    } else if (!alt && rmbDown) {
        // Fly: rotate look direction
        camYaw   += dx * orbitSensX;
        camPitch += dy * orbitSensY;
        camPitch = std::clamp(camPitch, -1.48f, 1.48f);
    }
}

void CameraController::onWheel(float delta) {
    if (delta > 0.f)
        orbitRadius /= zoomFactor;
    else
        orbitRadius *= zoomFactor;
    orbitRadius = std::clamp(orbitRadius, 0.5f, 5000.f);
}

void CameraController::onKeyDown(WPARAM vk) {
    if (vk == 'P') orthographic = false;
    if (vk == 'O') orthographic = true;
    if (vk == VK_HOME) resetView();
    if (vk == 'H') showHelp = !showHelp;
}

void CameraController::tick(float dt) {
    if (!rmbDown) return;

    Vec3 fwd   = fwdVec();
    Vec3 right = rightVec();
    Vec3 move  = {};
    float spd  = flySpeed * dt;

    if (GetAsyncKeyState('W') & 0x8000) move = move + fwd   *  spd;
    if (GetAsyncKeyState('S') & 0x8000) move = move + fwd   * -spd;
    if (GetAsyncKeyState('A') & 0x8000) move = move + right * -spd;
    if (GetAsyncKeyState('D') & 0x8000) move = move + right *  spd;
    if (GetAsyncKeyState('E') & 0x8000) move.y += spd;
    if (GetAsyncKeyState('Q') & 0x8000) move.y -= spd;

    // Translate both camera and focus together so the orbit offset is preserved
    Vec3 camPos = orbitFocus + fwdVec() * (-orbitRadius);
    camPos       = camPos + move;
    orbitFocus   = camPos + fwdVec() * orbitRadius;
}

void CameraController::focusOn(Vec3 target, float distance) {
    orbitFocus = target;
    if (distance > 0.f) orbitRadius = distance;
}

void CameraController::resetView() {
    orbitFocus  = { 0.f, 5.f, 0.f };
    orbitRadius = 80.f;
    camYaw      = 0.5f;
    camPitch    = 0.4f;
    orthographic = false;
}
