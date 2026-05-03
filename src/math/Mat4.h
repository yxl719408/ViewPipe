#pragma once
#include "Vec3.h"
#include <cstring>
#include <cmath>

// Row-major 4x4 matrix: m[row][col].
struct Mat4 {
    float m[4][4];

    Mat4() { memset(m, 0, sizeof(m)); }

    static Mat4 identity() {
        Mat4 r;
        r.m[0][0] = r.m[1][1] = r.m[2][2] = r.m[3][3] = 1.f;
        return r;
    }

    Mat4 operator*(const Mat4& b) const {
        Mat4 r;
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++)
                for (int k = 0; k < 4; k++)
                    r.m[i][j] += m[i][k] * b.m[k][j];
        return r;
    }

    // Transform point (implicit w=1), perspective divide applied.
    Vec3 transformPoint(const Vec3& v) const {
        float x = m[0][0]*v.x + m[0][1]*v.y + m[0][2]*v.z + m[0][3];
        float y = m[1][0]*v.x + m[1][1]*v.y + m[1][2]*v.z + m[1][3];
        float z = m[2][0]*v.x + m[2][1]*v.y + m[2][2]*v.z + m[2][3];
        float w = m[3][0]*v.x + m[3][1]*v.y + m[3][2]*v.z + m[3][3];
        if (fabsf(w) > 1e-9f) { float inv = 1.f/w; x*=inv; y*=inv; z*=inv; }
        return {x, y, z};
    }

    // Transform direction (implicit w=0), no translation.
    Vec3 transformDir(const Vec3& v) const {
        return { m[0][0]*v.x + m[0][1]*v.y + m[0][2]*v.z,
                 m[1][0]*v.x + m[1][1]*v.y + m[1][2]*v.z,
                 m[2][0]*v.x + m[2][1]*v.y + m[2][2]*v.z };
    }

    // Transform with full homogeneous output (no divide). Used for projection.
    void transformH(const Vec3& v, float& ox, float& oy, float& oz, float& ow) const {
        ox = m[0][0]*v.x + m[0][1]*v.y + m[0][2]*v.z + m[0][3];
        oy = m[1][0]*v.x + m[1][1]*v.y + m[1][2]*v.z + m[1][3];
        oz = m[2][0]*v.x + m[2][1]*v.y + m[2][2]*v.z + m[2][3];
        ow = m[3][0]*v.x + m[3][1]*v.y + m[3][2]*v.z + m[3][3];
    }
};
