#pragma once
#include "Mesh.h"

// Loads a Wavefront OBJ file into mesh.
// Supports: v (vertices), f (triangles and quads), o (object name).
// Texture-coord and normal indices in face lines are ignored.
// All faces receive defaultColor (ARGB, default = opaque white).
// Returns 1 on success, 0 on failure.
int LoadMeshOBJ(Mesh& mesh, const char* filename, uint32_t defaultColor = 0xFFFFFFFF);
