#pragma once
#include "Mat4.h"
#include "Vec3.h"
#include <cmath>

// Coordinate convention (left-handed):
//   World/View space: +X right, +Y up, +Z forward (into screen).
//   Camera looks along +Z in view space; yaw rotates around Y, pitch around X.
//   NDC: x,y in [-1, 1], z in [0, 1] (near=0, far=1).
//   Screen: (0,0) top-left, Y increases downward.

namespace MathUtil {

static const float kPI = 3.14159265358979323846f;
inline float toRad(float deg) { return deg * kPI / 180.f; }

// Left-handed view matrix built from camera position + euler angles.
// yaw  (Y-axis rotation): 0 = looking along +Z, positive = turn right.
// pitch (X-axis rotation): 0 = level,            positive = look down.
inline Mat4 viewFromYawPitch(Vec3 pos, float yaw, float pitch) {
    float cy = cosf(yaw),   sy = sinf(yaw);
    float cp = cosf(pitch), sp = sinf(pitch);

    // Forward vector in world space (camera looks +Z when yaw=pitch=0).
    Vec3 fwd   = { sy*cp, -sp, cy*cp };
    Vec3 wUp   = { 0.f, 1.f, 0.f };
    Vec3 right = wUp.cross(fwd).normalized();
    Vec3 up    = fwd.cross(right);

    // View rows are the basis vectors with translation as -dot(basis, pos).
    Mat4 r;
    r.m[0][0]=right.x; r.m[0][1]=right.y; r.m[0][2]=right.z; r.m[0][3]=-right.dot(pos);
    r.m[1][0]=up.x;    r.m[1][1]=up.y;    r.m[1][2]=up.z;    r.m[1][3]=-up.dot(pos);
    r.m[2][0]=fwd.x;   r.m[2][1]=fwd.y;   r.m[2][2]=fwd.z;   r.m[2][3]=-fwd.dot(pos);
    r.m[3][3]=1.f;
    return r;
}

// Left-handed perspective projection matrix.
// Acts on column vector [x, y, z, 1]^T in camera (view) space.
//
// Matrix (only non-zero entries shown):
//
//   [xScale  0       0           0       ]     xScale = 1 / (tan(fovY/2) * aspect)
//   [0       yScale  0           0       ]     yScale = 1 / tan(fovY/2)
//   [0       0       f/(f-n)    -nf/(f-n)]
//   [0       0       1           0       ]     <- copies z_view into w_clip
//
// Clip-space output for input (x, y, z, 1):
//   cx =  xScale * x
//   cy =  yScale * y
//   cz =  f/(f-n)*z  -  nf/(f-n)  =  f*(z - n) / (f - n)
//   cw =  z                                    (perspective-divide denominator)
//
// cz range derivation:
//   z = n  ->  cz = f*(n-n)/(f-n) = 0
//   z = f  ->  cz = f*(f-n)/(f-n) = f
//   so  cz in [0, f],  not [n, f]
//
// NDC after dividing by cw (= z):
//   ndcX = cx/cw = xScale*x/z       in [-1, 1] inside frustum
//   ndcY = cy/cw = yScale*y/z       in [-1, 1] inside frustum
//   ndcZ = cz/cw = f*(z-n)/((f-n)*z)   0 at z=n, 1 at z=f
//
// Note: xScale = viewDistH and yScale = viewDist (see ViewPipeline::build),
// so ndcX and ndcY are algebraically identical to the xp/yp from cameraToViewPlane.
inline Mat4 perspectiveLH(float fovY_rad, float aspect, float nearZ, float farZ) {
    float yScale = 1.f / tanf(fovY_rad * 0.5f);
    float xScale = yScale / aspect;
    float range  = farZ - nearZ;

    Mat4 r;
    r.m[0][0] = xScale;
    r.m[1][1] = yScale;
    r.m[2][2] = farZ / range;
    r.m[2][3] = -(nearZ * farZ) / range;
    r.m[3][2] = 1.f;   // w_clip = z_view
    return r;
}

// UVN look-at view matrix (left-handed, +Z forward).
// n = normalize(target - pos)  (forward)
// u = normalize(worldUp x n)   (right)
// v = n x u                    (corrected up)
inline Mat4 viewFromUVN(Vec3 pos, Vec3 target, Vec3 worldUp = {0.f, 1.f, 0.f}) {
    Vec3 n = (target - pos).normalized();
    Vec3 u = worldUp.cross(n).normalized();
    Vec3 v = n.cross(u);
    Mat4 r;
    r.m[0][0]=u.x; r.m[0][1]=u.y; r.m[0][2]=u.z; r.m[0][3]=-u.dot(pos);
    r.m[1][0]=v.x; r.m[1][1]=v.y; r.m[1][2]=v.z; r.m[1][3]=-v.dot(pos);
    r.m[2][0]=n.x; r.m[2][1]=n.y; r.m[2][2]=n.z; r.m[2][3]=-n.dot(pos);
    r.m[3][3]=1.f;
    return r;
}

// Orthographic projection (left-handed, NDC z in [0,1]).
inline Mat4 orthoLH(float width, float height, float nearZ, float farZ) {
    float range = farZ - nearZ;
    Mat4 r;
    r.m[0][0] = 2.f / width;
    r.m[1][1] = 2.f / height;
    r.m[2][2] = 1.f / range;
    r.m[2][3] = -nearZ / range;
    r.m[3][3] = 1.f;
    return r;
}

// Rotation around world Y axis (left-handed).
inline Mat4 rotateY(float a) {
    float c = cosf(a), s = sinf(a);
    Mat4 r = Mat4::identity();
    r.m[0][0] =  c; r.m[0][2] = s;
    r.m[2][0] = -s; r.m[2][2] = c;
    return r;
}

// Rotation around world X axis (left-handed).
inline Mat4 rotateX(float a) {
    float c = cosf(a), s = sinf(a);
    Mat4 r = Mat4::identity();
    r.m[1][1] =  c; r.m[1][2] = -s;
    r.m[2][1] =  s; r.m[2][2] =  c;
    return r;
}

// Translation matrix.
inline Mat4 translate(Vec3 pos) {
    Mat4 r = Mat4::identity();
    r.m[0][3] = pos.x; r.m[1][3] = pos.y; r.m[2][3] = pos.z;
    return r;
}

// Uniform scale matrix.
inline Mat4 scaleMat(float s) {
    Mat4 r = Mat4::identity();
    r.m[0][0] = r.m[1][1] = r.m[2][2] = s;
    return r;
}

} // namespace MathUtil
