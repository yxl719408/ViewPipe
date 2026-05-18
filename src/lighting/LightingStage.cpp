#include "lighting/LightingStage.h"
#include "lighting/Material.h"
#include <cmath>
#include <cstdint>

namespace LightingStage {

// Unpack ARGB uint32 -> Vec3 RGB in [0, 1]
static Vec3 unpackColor(uint32_t argb) {
    return {
        ((argb >> 16) & 0xFF) / 255.f,
        ((argb >>  8) & 0xFF) / 255.f,
        ( argb        & 0xFF) / 255.f
    };
}

// Pack Vec3 RGB in [0, 1] -> ARGB uint32 (clamps to valid range)
static uint32_t packColor(Vec3 c) {
    auto sat = [](float v) -> uint8_t {
        if (v <= 0.f) return 0;
        if (v >= 1.f) return 255;
        return static_cast<uint8_t>(v * 255.f + 0.5f);
    };
    return 0xFF000000u
        | (static_cast<uint32_t>(sat(c.x)) << 16)
        | (static_cast<uint32_t>(sat(c.y)) <<  8)
        |  static_cast<uint32_t>(sat(c.z));
}

void computeFlatLighting(const Mesh& mesh, MeshFrame& frame,
                         const Light* lights, int numLights)
{
    for (int i = 0; i < mesh.num_polys; i++) {
        if (!frame.triVisible[i]) continue;

        const Triangle& tri = mesh.triangles[i];
        const Vec3& n = frame.faceNormals[i];   // unit normal, world space

        // Face centroid for distance-based lights
        const Vec3& p0 = frame.worldVerts[tri.v0];
        const Vec3& p1 = frame.worldVerts[tri.v1];
        const Vec3& p2 = frame.worldVerts[tri.v2];
        Vec3 center = (p0 + p1 + p2) * (1.f / 3.f);

        // Base color and material coefficients
        Vec3  base = unpackColor(tri.color);
        float ka   = 0.2f;
        float kd   = 0.8f;
        if (tri.mati >= 0 && tri.mati < kMaxMaterials) {
            const Material& mat = gMaterials[tri.mati];
            base = mat.color;
            ka   = mat.ka;
            kd   = mat.kd;
        }

        Vec3 result = {};

        for (int li = 0; li < numLights; li++) {
            const Light& L = lights[li];
            if (!L.active) continue;

            switch (L.type) {

            case LightType::Ambient:
                // I = cAmbient * base * ka
                result.x += L.cAmbient.x * base.x * ka;
                result.y += L.cAmbient.y * base.y * ka;
                result.z += L.cAmbient.z * base.z * ka;
                break;

            case LightType::Directional: {
                // light.dir: direction the light is shining (unit vector).
                // Surface is lit when n faces toward the source: n · (-dir) > 0.
                float dp = n.dot(-L.dir);
                if (dp > 0.f) {
                    result.x += L.cDiffuse.x * base.x * kd * dp;
                    result.y += L.cDiffuse.y * base.y * kd * dp;
                    result.z += L.cDiffuse.z * base.z * kd * dp;
                }
                break;
            }

            case LightType::Point: {
                Vec3  toLight = L.pos - center;
                float dist    = toLight.length();
                if (dist < 1e-6f) break;
                Vec3  l       = toLight * (1.f / dist);
                float dp      = n.dot(l);
                if (dp > 0.f) {
                    float atten = L.kc + L.kl * dist + L.kq * dist * dist;
                    float scale = kd * dp / atten;
                    result.x += L.cDiffuse.x * base.x * scale;
                    result.y += L.cDiffuse.y * base.y * scale;
                    result.z += L.cDiffuse.z * base.z * scale;
                }
                break;
            }

            case LightType::Spot1: {
                // Simplified spotlight: Lambert uses fixed light.dir,
                // falloff is pure distance attenuation (no cone term).
                float dp = n.dot(-L.dir);
                if (dp > 0.f) {
                    Vec3  toLight = L.pos - center;
                    float dist    = toLight.length();
                    float atten   = L.kc + L.kl * dist + L.kq * dist * dist;
                    float scale   = kd * dp / atten;
                    result.x += L.cDiffuse.x * base.x * scale;
                    result.y += L.cDiffuse.y * base.y * scale;
                    result.z += L.cDiffuse.z * base.z * scale;
                }
                break;
            }

            case LightType::Spot2: {
                // Full spotlight:  I = cDiffuse * base * kd * dp * (s·dir)^pf / atten
                // dp:   Lambert term  (surface vs light shining direction)
                // dpsl: cone term     (how close to spotlight axis the surface point is)
                float dp = n.dot(-L.dir);
                if (dp > 0.f) {
                    Vec3  s    = center - L.pos;   // light position -> surface
                    float dist = s.length();
                    if (dist < 1e-6f) break;
                    float dpsl = s.dot(L.dir) / dist;   // cos(theta) from axis
                    if (dpsl > 0.f) {
                        float atten = L.kc + L.kl * dist + L.kq * dist * dist;
                        float cone  = std::pow(dpsl, L.spotPf);
                        float scale = kd * dp * cone / atten;
                        result.x += L.cDiffuse.x * base.x * scale;
                        result.y += L.cDiffuse.y * base.y * scale;
                        result.z += L.cDiffuse.z * base.z * scale;
                    }
                }
                break;
            }

            } // switch
        } // lights

        frame.litColors[i] = packColor(result);
    }
}

// ---------------------------------------------------------------------------
// Per-vertex (Gouraud) lighting
// Same math as flat, but evaluated at each vertex using its own normal and position.
// ---------------------------------------------------------------------------
static Vec3 lightVertex(const Vec3& pos, const Vec3& n,
                        const Vec3& base, float ka, float kd,
                        const Light* lights, int numLights)
{
    Vec3 result = {};
    for (int li = 0; li < numLights; li++) {
        const Light& L = lights[li];
        if (!L.active) continue;

        switch (L.type) {
        case LightType::Ambient:
            result.x += L.cAmbient.x * base.x * ka;
            result.y += L.cAmbient.y * base.y * ka;
            result.z += L.cAmbient.z * base.z * ka;
            break;
        case LightType::Directional: {
            float dp = n.dot(-L.dir);
            if (dp > 0.f) {
                result.x += L.cDiffuse.x * base.x * kd * dp;
                result.y += L.cDiffuse.y * base.y * kd * dp;
                result.z += L.cDiffuse.z * base.z * kd * dp;
            }
            break;
        }
        case LightType::Point: {
            Vec3  toLight = L.pos - pos;
            float dist    = toLight.length();
            if (dist < 1e-6f) break;
            float dp = n.dot(toLight * (1.f / dist));
            if (dp > 0.f) {
                float atten = L.kc + L.kl * dist + L.kq * dist * dist;
                float scale = kd * dp / atten;
                result.x += L.cDiffuse.x * base.x * scale;
                result.y += L.cDiffuse.y * base.y * scale;
                result.z += L.cDiffuse.z * base.z * scale;
            }
            break;
        }
        case LightType::Spot1: {
            float dp = n.dot(-L.dir);
            if (dp > 0.f) {
                Vec3  toLight = L.pos - pos;
                float dist    = toLight.length();
                float atten   = L.kc + L.kl * dist + L.kq * dist * dist;
                float scale   = kd * dp / atten;
                result.x += L.cDiffuse.x * base.x * scale;
                result.y += L.cDiffuse.y * base.y * scale;
                result.z += L.cDiffuse.z * base.z * scale;
            }
            break;
        }
        case LightType::Spot2: {
            float dp = n.dot(-L.dir);
            if (dp > 0.f) {
                Vec3  s    = pos - L.pos;
                float dist = s.length();
                if (dist < 1e-6f) break;
                float dpsl = s.dot(L.dir) / dist;
                if (dpsl > 0.f) {
                    float atten = L.kc + L.kl * dist + L.kq * dist * dist;
                    float cone  = std::pow(dpsl, L.spotPf);
                    float scale = kd * dp * cone / atten;
                    result.x += L.cDiffuse.x * base.x * scale;
                    result.y += L.cDiffuse.y * base.y * scale;
                    result.z += L.cDiffuse.z * base.z * scale;
                }
            }
            break;
        }
        }
    }
    return result;
}

void computeGouraudLighting(const Mesh& mesh, MeshFrame& frame,
                            const Light* lights, int numLights)
{
    for (int i = 0; i < mesh.num_polys; i++) {
        if (!frame.triVisible[i]) continue;

        const Triangle& tri = mesh.triangles[i];

        Vec3 base = unpackColor(tri.color);
        float ka = 0.2f, kd = 0.8f;
        if (tri.mati >= 0 && tri.mati < kMaxMaterials) {
            const Material& mat = gMaterials[tri.mati];
            base = mat.color;
            ka   = mat.ka;
            kd   = mat.kd;
        }

        for (int v = 0; v < 3; v++) {
            int vi = (v == 0) ? tri.v0 : (v == 1) ? tri.v1 : tri.v2;
            Vec3 lit = lightVertex(frame.worldVerts[vi],
                                   frame.worldVertNormals[vi],
                                   base, ka, kd,
                                   lights, numLights);
            frame.vertLitColors[3*i + v] = packColor(lit);
        }
    }
}

} // namespace LightingStage
