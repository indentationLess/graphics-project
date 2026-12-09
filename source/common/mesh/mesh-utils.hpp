#pragma once

#include "mesh.hpp"

// Loads a Wavefront .obj file into a new Mesh.
// Faces are split into triangles, identical vertices are shared through the index buffer,
// and faces without normals get a flat face normal. Materials (.mtl) are ignored.
// On failure it prints the reason and returns an empty Mesh (count == 0).
// Indices are uint16_t (like every lab mesh), so a model can have at most 65536 unique vertices.
Mesh load_obj(const char* file_path);
