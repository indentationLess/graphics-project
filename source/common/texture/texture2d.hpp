#pragma once

#include <glad/gl.h>
#include <nlohmann/json.hpp>

// An image stored on the GPU (one OpenGL 2D texture).
// How it is filtered and wrapped is NOT stored here: that is the Sampler's job,
// so the same texture can be read in different ways.
// create() once, bind() before drawing, destroy() at the end.
struct Texture2D {
    GLuint texture = 0; // 0 = not created, or failed to load
    int width = 0, height = 0;

    // Allocates the image and uploads `pixels` into it.
    // pixels may be NULL to only allocate the memory (e.g. a framebuffer target later).
    // internal_format: how the GPU stores it (e.g. GL_RGBA8).
    // format + type: how `pixels` is laid out in C++ (e.g. GL_RGBA + GL_UNSIGNED_BYTE).
    void create(int width, int height, GLenum internal_format, GLenum format, GLenum type, const void* pixels) {
        this->width = width;
        this->height = height;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, internal_format, width, height, 0, format, type, pixels);
    }

    // Loads the texture from a scene-file entry: the path of an image file, relative to the
    // assets folder, e.g. "textures/wall.png". Defined in texture-utils.cpp next to the image loader.
    void deserialize(const nlohmann::json& data);

    // Builds the smaller copies (mipmaps) used by the *_MIPMAP_* minification filters
    void generate_mipmap() const {
        glBindTexture(GL_TEXTURE_2D, texture);
        glGenerateMipmap(GL_TEXTURE_2D);
    }

    // Binds the texture to the active texture unit (choose it first with glActiveTexture)
    void bind() const {
        glBindTexture(GL_TEXTURE_2D, texture);
    }

    void destroy() {
        if(texture) glDeleteTextures(1, &texture);
        texture = 0;
        width = height = 0;
    }
};
