#include "texture-utils.hpp"

#include <stdio.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include "../deserialize-utils.hpp"

void Texture2D::deserialize(const nlohmann::json& data) {
    if(!data.is_string()) {
        printf("A texture entry must be the path of an image file\n");
        return;
    }
    std::string path = asset_path(data.get<std::string>());
    *this = load_texture(path.c_str());
}

Texture2D load_texture(const char* file_path, bool generate_mipmap) {
    Texture2D texture;

    // Image files store the top row first, but OpenGL treats the first row as the bottom (v = 0)
    stbi_set_flip_vertically_on_load(true);
    int width, height, channels;
    // Ask for 4 channels (RGBA) whatever the file has, so every texture has the same format
    unsigned char* pixels = stbi_load(file_path, &width, &height, &channels, 4);
    if(!pixels) {
        printf("Failed to load image \"%s\": %s\n", file_path, stbi_failure_reason());
        return texture;
    }

    // RGBA rows are always a multiple of 4 bytes, which is OpenGL's default row alignment
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    texture.create(width, height, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    if(generate_mipmap) texture.generate_mipmap();
    stbi_image_free(pixels);
    return texture;
}
