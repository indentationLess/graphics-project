#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "../deserialize-utils.hpp"

// Settings for reading a texture: filtering (nearest/linear, mipmaps) and wrapping.
// A sampler bound to texture unit N is used for whatever texture is bound to unit N.
// create() once, set() the parameters, bind(unit) before drawing, destroy() at the end.
struct Sampler {
    GLuint sampler = 0;

    void create() {
        glGenSamplers(1, &sampler);
    }

    void bind(GLuint texture_unit) const {
        glBindSampler(texture_unit, sampler);
    }

    // Integer/enum parameters, e.g. set(GL_TEXTURE_MAG_FILTER, GL_NEAREST), set(GL_TEXTURE_WRAP_S, GL_REPEAT)
    void set(GLenum parameter, GLint value) const {
        glSamplerParameteri(sampler, parameter, value);
    }

    // Float parameters, e.g. set(GL_TEXTURE_MAX_ANISOTROPY, 16.0f)
    void set(GLenum parameter, GLfloat value) const {
        glSamplerParameterf(sampler, parameter, value);
    }

    // Color parameters, e.g. set(GL_TEXTURE_BORDER_COLOR, glm::vec4(1, 0, 0, 1))
    void set(GLenum parameter, glm::vec4 value) const {
        glSamplerParameterfv(sampler, parameter, &value[0]);
    }

    // Anisotropic filtering keeps textures sharp on surfaces seen at a steep angle (floors, long walls).
    // It is an extension in OpenGL 3.3, so this does nothing if the driver doesn't have it.
    void set_max_anisotropy(GLfloat value) const {
        if(!GLAD_GL_ARB_texture_filter_anisotropic && !GLAD_GL_EXT_texture_filter_anisotropic) return;
        GLfloat max_supported = 1.0f;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &max_supported);
        glSamplerParameterf(sampler, GL_TEXTURE_MAX_ANISOTROPY, glm::clamp(value, 1.0f, max_supported));
    }

    // Creates the sampler from a scene-file entry. Only the listed settings change;
    // the rest keep OpenGL's defaults (MIN_FILTER GL_NEAREST_MIPMAP_LINEAR, MAG_FILTER GL_LINEAR, wrap GL_REPEAT):
    // { "MAG_FILTER": "GL_NEAREST", "MIN_FILTER": "GL_NEAREST_MIPMAP_LINEAR",
    //   "WRAP_S": "GL_REPEAT", "WRAP_T": "GL_CLAMP_TO_EDGE",
    //   "BORDER_COLOR": [0, 0, 0, 1], "MAX_ANISOTROPY": 16 }
    void deserialize(const nlohmann::json& data) {
        create();
        if(!data.is_object()) return;
        if(data.contains("MAG_FILTER")) set(GL_TEXTURE_MAG_FILTER, (GLint)read_gl_enum(data, "MAG_FILTER", GL_LINEAR));
        if(data.contains("MIN_FILTER")) set(GL_TEXTURE_MIN_FILTER, (GLint)read_gl_enum(data, "MIN_FILTER", GL_NEAREST_MIPMAP_LINEAR));
        if(data.contains("WRAP_S")) set(GL_TEXTURE_WRAP_S, (GLint)read_gl_enum(data, "WRAP_S", GL_REPEAT));
        if(data.contains("WRAP_T")) set(GL_TEXTURE_WRAP_T, (GLint)read_gl_enum(data, "WRAP_T", GL_REPEAT));
        if(data.contains("BORDER_COLOR")) set(GL_TEXTURE_BORDER_COLOR, read_vec4(data, "BORDER_COLOR", glm::vec4(0.0f)));
        if(data.contains("MAX_ANISOTROPY")) set_max_anisotropy(data["MAX_ANISOTROPY"].get<float>());
    }

    void destroy() {
        if(sampler) glDeleteSamplers(1, &sampler);
        sampler = 0;
    }
};
