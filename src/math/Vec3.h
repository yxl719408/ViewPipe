#pragma once
#include <cmath>

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float x, float y, float z) : x(x), y(y), z(z) {}

    Vec3 operator+(const Vec3& r) const { return {x+r.x, y+r.y, z+r.z}; }
    Vec3 operator-(const Vec3& r) const { return {x-r.x, y-r.y, z-r.z}; }
    Vec3 operator*(float s)       const { return {x*s, y*s, z*s};        }
    Vec3 operator-()              const { return {-x, -y, -z};           }

    float dot(const Vec3& r)   const { return x*r.x + y*r.y + z*r.z; }
    Vec3  cross(const Vec3& r) const {
        return { y*r.z - z*r.y,
                 z*r.x - x*r.z,
                 x*r.y - y*r.x };
    }
    float length()     const { return sqrtf(x*x + y*y + z*z); }
    Vec3  normalized() const {
        float l = length();
        return (l > 1e-6f) ? (*this) * (1.f / l) : Vec3{};
    }
};
