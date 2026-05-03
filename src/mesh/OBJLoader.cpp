// src/mesh/OBJLoader.cpp
#include "OBJLoader.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>

int LoadMeshOBJ(Mesh& mesh, const char* filename, uint32_t defaultColor) {
    FILE* fp = nullptr;
    if (fopen_s(&fp, filename, "r") != 0 || !fp) return 0;

    mesh.reset();
    mesh.name[0] = '\0';

    char line[512];
    while (fgets(line, (int)sizeof(line), fp)) {
        const char* p = line;
        while (*p == ' ' || *p == '\t') p++;

        if (p[0] == 'o' && (p[1] == ' ' || p[1] == '\t')) {
            sscanf_s(p + 2, "%63s", mesh.name, (unsigned)sizeof(mesh.name));

        } else if (p[0] == 'v' && (p[1] == ' ' || p[1] == '\t')) {
            Vec4 v = { 0.f, 0.f, 0.f, 1.f };
            sscanf_s(p + 2, "%f %f %f", &v.x, &v.y, &v.z);
            mesh.vertices.push_back(v);

        } else if (p[0] == 'f' && (p[1] == ' ' || p[1] == '\t')) {
            // Read up to 4 per-vertex tokens (handles v, v/t, v//n, v/t/n formats).
            char tok[4][64] = {};
            int cnt = sscanf_s(p + 2, "%63s %63s %63s %63s",
                tok[0], (unsigned)64, tok[1], (unsigned)64,
                tok[2], (unsigned)64, tok[3], (unsigned)64);
            if (cnt < 3) continue;

            // atoi stops at '/', so "1/2/3" correctly yields 1.
            int idx[4] = {};
            int nv = (int)mesh.vertices.size();
            for (int i = 0; i < cnt; i++) {
                int vi = atoi(tok[i]);
                idx[i] = (vi > 0) ? vi - 1 : nv + vi;  // positive: 1-based; negative: relative
            }

            Triangle t;
            t.color = defaultColor;
            t.attr  = TRI_ATTR_RGB24;
            t.v0 = idx[0]; t.v1 = idx[1]; t.v2 = idx[2];
            mesh.triangles.push_back(t);

            if (cnt == 4) {
                // Triangulate quad as a fan: (0,2,3)
                t.v0 = idx[0]; t.v1 = idx[2]; t.v2 = idx[3];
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

    return mesh.num_vertices > 0 ? 1 : 0;
}
