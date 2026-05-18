// src/mesh/OBJLoader.cpp
#include "OBJLoader.h"
#include "TextureLoader.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>

// Extract the directory portion of a file path (including trailing slash).
static void getDir(const char* path, char* dir, int dirSize) {
    dir[0] = '\0';
    const char* a = strrchr(path, '/');
    const char* b = strrchr(path, '\\');
    const char* sep = (a > b) ? a : b;
    if (!sep) return;
    int len = (int)(sep - path) + 1;
    if (len >= dirSize) len = dirSize - 1;
    memcpy(dir, path, len);
    dir[len] = '\0';
}

struct MatInfo {
    char     name[64]    = {};
    uint32_t color       = 0xFFFFFFFF;
    char     texFile[256]= {};
    int      texId       = -1;
};

static void parseMTL(const char* path, const char* dir,
                     std::vector<MatInfo>& mats, Mesh& mesh)
{
    FILE* fp = nullptr;
    if (fopen_s(&fp, path, "r") != 0 || !fp) return;

    MatInfo* cur = nullptr;
    char line[512];
    while (fgets(line, (int)sizeof(line), fp)) {
        const char* p = line;
        while (*p == ' ' || *p == '\t') p++;

        if (strncmp(p, "newmtl", 6) == 0 && (p[6] == ' ' || p[6] == '\t')) {
            mats.emplace_back();
            cur = &mats.back();
            sscanf_s(p + 7, "%63s", cur->name, (unsigned)sizeof(cur->name));

        } else if (cur && p[0] == 'K' && p[1] == 'd' && (p[2] == ' ' || p[2] == '\t')) {
            float r = 1.f, g = 1.f, b = 1.f;
            sscanf_s(p + 3, "%f %f %f", &r, &g, &b);
            auto cl = [](float x) { return x < 0.f ? 0.f : x > 1.f ? 1.f : x; };
            cur->color = 0xFF000000u
                | ((uint32_t)(cl(r) * 255.f) << 16)
                | ((uint32_t)(cl(g) * 255.f) <<  8)
                |  (uint32_t)(cl(b) * 255.f);

        } else if (cur && strncmp(p, "map_Kd", 6) == 0 && (p[6] == ' ' || p[6] == '\t')) {
            const char* s = p + 7;
            while (*s == ' ' || *s == '\t') s++;
            int len = (int)strlen(s);
            while (len > 0 && (s[len-1]=='\n'||s[len-1]=='\r'||s[len-1]==' '||s[len-1]=='\t'))
                len--;
            if (len > 0 && len < (int)sizeof(cur->texFile)) {
                memcpy(cur->texFile, s, len);
                cur->texFile[len] = '\0';
            }
        }
    }
    fclose(fp);

    // Load each texture that was referenced
    for (MatInfo& m : mats) {
        if (!m.texFile[0]) continue;
        char tp[512];
        snprintf(tp, sizeof(tp), "%s%s", dir, m.texFile);
        Texture tex;
        if (LoadBMP(tex, tp)) {
            m.texId = (int)mesh.textures.size();
            mesh.textures.push_back(tex);
        }
    }
}

int LoadMeshOBJ(Mesh& mesh, const char* filename, uint32_t defaultColor) {
    FILE* fp = nullptr;
    if (fopen_s(&fp, filename, "r") != 0 || !fp) return 0;

    mesh.reset();
    mesh.name[0] = '\0';

    char dir[256];
    getDir(filename, dir, (int)sizeof(dir));

    struct UV { float u, v; };
    std::vector<UV> uvList;

    std::vector<MatInfo> mats;
    uint32_t currentColor = defaultColor;
    int      currentTexId = -1;

    char line[512];
    while (fgets(line, (int)sizeof(line), fp)) {
        const char* p = line;
        while (*p == ' ' || *p == '\t') p++;

        if (p[0] == 'o' && (p[1] == ' ' || p[1] == '\t')) {
            sscanf_s(p + 2, "%63s", mesh.name, (unsigned)sizeof(mesh.name));

        } else if (p[0] == 'v' && p[1] == 't' && (p[2] == ' ' || p[2] == '\t')) {
            UV uv = {};
            sscanf_s(p + 3, "%f %f", &uv.u, &uv.v);
            uvList.push_back(uv);

        } else if (p[0] == 'v' && (p[1] == ' ' || p[1] == '\t')) {
            Vec4 v = { 0.f, 0.f, 0.f, 1.f };
            sscanf_s(p + 2, "%f %f %f", &v.x, &v.y, &v.z);
            mesh.vertices.push_back(v);

        } else if (strncmp(p, "mtllib", 6) == 0 && (p[6] == ' ' || p[6] == '\t')) {
            char mtlFile[256] = {};
            sscanf_s(p + 7, "%255s", mtlFile, (unsigned)sizeof(mtlFile));
            char mtlPath[512];
            snprintf(mtlPath, sizeof(mtlPath), "%s%s", dir, mtlFile);
            parseMTL(mtlPath, dir, mats, mesh);

        } else if (strncmp(p, "usemtl", 6) == 0 && (p[6] == ' ' || p[6] == '\t')) {
            char matName[64] = {};
            sscanf_s(p + 7, "%63s", matName, (unsigned)sizeof(matName));
            currentColor = defaultColor;
            currentTexId = -1;
            for (const MatInfo& m : mats) {
                if (strcmp(m.name, matName) == 0) {
                    currentColor = m.color;
                    currentTexId = m.texId;
                    break;
                }
            }

        } else if (p[0] == 'f' && (p[1] == ' ' || p[1] == '\t')) {
            char tok[4][64] = {};
            int cnt = sscanf_s(p + 2, "%63s %63s %63s %63s",
                tok[0], (unsigned)64, tok[1], (unsigned)64,
                tok[2], (unsigned)64, tok[3], (unsigned)64);
            if (cnt < 3) continue;

            int nv  = (int)mesh.vertices.size();
            int nuv = (int)uvList.size();
            int idx[4]  = {};
            int tidx[4] = { -1, -1, -1, -1 };

            for (int i = 0; i < cnt; i++) {
                int vi = atoi(tok[i]);
                idx[i] = (vi > 0) ? vi - 1 : nv + vi;

                // Parse UV index: "v/t", "v/t/n", "v//n" — atoi stops at second '/'
                const char* sl = strchr(tok[i], '/');
                if (sl && sl[1] != '/' && sl[1] != '\0') {
                    int ti = atoi(sl + 1);
                    tidx[i] = (ti > 0) ? ti - 1 : (ti < 0 ? nuv + ti : -1);
                }
            }

            auto getU = [&](int ti) -> float {
                return (ti >= 0 && ti < nuv) ? uvList[ti].u : 0.f;
            };
            auto getV = [&](int ti) -> float {
                return (ti >= 0 && ti < nuv) ? uvList[ti].v : 0.f;
            };

            Triangle t;
            t.color = currentColor;
            t.texId = currentTexId;
            t.attr  = TRI_ATTR_RGB24;
            t.v0 = idx[0]; t.v1 = idx[1]; t.v2 = idx[2];
            t.tu[0] = getU(tidx[0]); t.tv[0] = getV(tidx[0]);
            t.tu[1] = getU(tidx[1]); t.tv[1] = getV(tidx[1]);
            t.tu[2] = getU(tidx[2]); t.tv[2] = getV(tidx[2]);
            mesh.triangles.push_back(t);

            if (cnt == 4) {
                // Fan triangulation of quad: (0,2,3)
                t.v0 = idx[0]; t.v1 = idx[2]; t.v2 = idx[3];
                t.tu[0] = getU(tidx[0]); t.tv[0] = getV(tidx[0]);
                t.tu[1] = getU(tidx[2]); t.tv[1] = getV(tidx[2]);
                t.tu[2] = getU(tidx[3]); t.tv[2] = getV(tidx[3]);
                mesh.triangles.push_back(t);
            }
        }
    }
    fclose(fp);

    mesh.num_vertices = (int)mesh.vertices.size();
    mesh.num_polys    = (int)mesh.triangles.size();

    // Bounding sphere radii measured from local origin
    for (const auto& v : mesh.vertices) {
        float d = sqrtf(v.x*v.x + v.y*v.y + v.z*v.z);
        mesh.avg_radius += d;
        if (d > mesh.max_radius) mesh.max_radius = d;
    }
    if (mesh.num_vertices > 0)
        mesh.avg_radius /= (float)mesh.num_vertices;

    // Smooth vertex normals: accumulate area-weighted face normals then normalize.
    mesh.vertexNormals.assign(mesh.num_vertices, {0.f, 0.f, 0.f});
    for (const Triangle& tri : mesh.triangles) {
        const Vec4& a = mesh.vertices[tri.v0];
        const Vec4& b = mesh.vertices[tri.v1];
        const Vec4& c = mesh.vertices[tri.v2];
        Vec3 u = { b.x - a.x, b.y - a.y, b.z - a.z };
        Vec3 v = { c.x - a.x, c.y - a.y, c.z - a.z };
        Vec3 fn = u.cross(v);
        mesh.vertexNormals[tri.v0] = mesh.vertexNormals[tri.v0] + fn;
        mesh.vertexNormals[tri.v1] = mesh.vertexNormals[tri.v1] + fn;
        mesh.vertexNormals[tri.v2] = mesh.vertexNormals[tri.v2] + fn;
    }
    for (auto& n : mesh.vertexNormals) n = n.normalized();

    return mesh.num_vertices > 0 ? 1 : 0;
}
