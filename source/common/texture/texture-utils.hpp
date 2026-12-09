#pragma once

#include "texture2d.hpp"

// Loads an image file (PNG, JPG, BMP, TGA...) into a new RGBA texture.
// The image is flipped vertically so UV (0,0) is its bottom-left corner, as OpenGL expects.
// On failure it prints the reason and returns an empty Texture2D (texture == 0).
Texture2D load_texture(const char* file_path, bool generate_mipmap = true);
