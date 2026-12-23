#pragma once

#include "mesh.hpp"

// Loads a Wavefront .obj file into a new Mesh.
// Faces are split into triangles, identical vertices are shared through the index buffer,
// and faces without normals get a flat face normal. Materials (.mtl) are ignored.
// On failure it prints the reason and returns an empty Mesh (count == 0).
// Indices are uint16_t (like every lab mesh), so a model can have at most 65536 unique vertices.
Mesh load_obj(const char* file_path);

// Creates the box between two corners given in world space. The mesh itself is centered on its
// origin, so its entity must be placed at (min + max) / 2.
// The texture keeps the same size on every face and every box: it repeats every texture_size
// world units, counted from the world's origin, so it continues from one box to the next.
Mesh create_box(glm::vec3 min, glm::vec3 max, glm::vec2 texture_size);
