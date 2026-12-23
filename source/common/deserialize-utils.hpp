#pragma once

// Small helpers for reading scene-file JSON into glm types and OpenGL enums.
// Every reader takes a fallback that is returned when the key is missing,
// so a scene file only needs to list the values it changes.

#include <stdio.h>
#include <string>
#include <unordered_map>

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

// Turns a file path from a scene file into a full path.
// Paths in scene files are relative to the assets folder ("textures/wall.png"),
// so the game finds them from any working directory. Absolute paths are kept as they are.
inline std::string asset_path(const std::string& path) {
    bool absolute = !path.empty() && (path[0] == '/' || path[0] == '\\' || (path.size() > 1 && path[1] == ':'));
    if(absolute) return path;
    return std::string(ASSETS_DIR) + path;
}

// Reads an array of numbers, e.g. "tint": [1, 0.5, 0, 1]
inline glm::vec2 read_vec2(const nlohmann::json& data, const char* key, glm::vec2 fallback) {
    if(!data.contains(key)) return fallback;
    const nlohmann::json& value = data[key];
    return glm::vec2(value[0].get<float>(), value[1].get<float>());
}

inline glm::vec3 read_vec3(const nlohmann::json& data, const char* key, glm::vec3 fallback) {
    if(!data.contains(key)) return fallback;
    const nlohmann::json& value = data[key];
    return glm::vec3(value[0].get<float>(), value[1].get<float>(), value[2].get<float>());
}

inline glm::vec4 read_vec4(const nlohmann::json& data, const char* key, glm::vec4 fallback) {
    if(!data.contains(key)) return fallback;
    const nlohmann::json& value = data[key];
    return glm::vec4(value[0].get<float>(), value[1].get<float>(), value[2].get<float>(), value[3].get<float>());
}

// Reads an OpenGL enum written by its C name, e.g. "culledFace": "GL_BACK".
// Unknown names print a warning and give the fallback, so a typo can't crash the game.
inline GLenum read_gl_enum(const nlohmann::json& data, const char* key, GLenum fallback) {
    static const std::unordered_map<std::string, GLenum> gl_enums = {
        // faces (culling) and winding order
        {"GL_FRONT", GL_FRONT}, {"GL_BACK", GL_BACK}, {"GL_FRONT_AND_BACK", GL_FRONT_AND_BACK},
        {"GL_CW", GL_CW}, {"GL_CCW", GL_CCW},
        // depth test functions
        {"GL_NEVER", GL_NEVER}, {"GL_LESS", GL_LESS}, {"GL_EQUAL", GL_EQUAL}, {"GL_LEQUAL", GL_LEQUAL},
        {"GL_GREATER", GL_GREATER}, {"GL_NOTEQUAL", GL_NOTEQUAL}, {"GL_GEQUAL", GL_GEQUAL}, {"GL_ALWAYS", GL_ALWAYS},
        // blend equations
        {"GL_FUNC_ADD", GL_FUNC_ADD}, {"GL_FUNC_SUBTRACT", GL_FUNC_SUBTRACT},
        {"GL_FUNC_REVERSE_SUBTRACT", GL_FUNC_REVERSE_SUBTRACT}, {"GL_MIN", GL_MIN}, {"GL_MAX", GL_MAX},
        // blend factors
        {"GL_ZERO", GL_ZERO}, {"GL_ONE", GL_ONE},
        {"GL_SRC_COLOR", GL_SRC_COLOR}, {"GL_ONE_MINUS_SRC_COLOR", GL_ONE_MINUS_SRC_COLOR},
        {"GL_DST_COLOR", GL_DST_COLOR}, {"GL_ONE_MINUS_DST_COLOR", GL_ONE_MINUS_DST_COLOR},
        {"GL_SRC_ALPHA", GL_SRC_ALPHA}, {"GL_ONE_MINUS_SRC_ALPHA", GL_ONE_MINUS_SRC_ALPHA},
        {"GL_DST_ALPHA", GL_DST_ALPHA}, {"GL_ONE_MINUS_DST_ALPHA", GL_ONE_MINUS_DST_ALPHA},
        {"GL_CONSTANT_COLOR", GL_CONSTANT_COLOR}, {"GL_ONE_MINUS_CONSTANT_COLOR", GL_ONE_MINUS_CONSTANT_COLOR},
        {"GL_CONSTANT_ALPHA", GL_CONSTANT_ALPHA}, {"GL_ONE_MINUS_CONSTANT_ALPHA", GL_ONE_MINUS_CONSTANT_ALPHA},
        {"GL_SRC_ALPHA_SATURATE", GL_SRC_ALPHA_SATURATE},
        // texture filters (samplers)
        {"GL_NEAREST", GL_NEAREST}, {"GL_LINEAR", GL_LINEAR},
        {"GL_NEAREST_MIPMAP_NEAREST", GL_NEAREST_MIPMAP_NEAREST}, {"GL_LINEAR_MIPMAP_NEAREST", GL_LINEAR_MIPMAP_NEAREST},
        {"GL_NEAREST_MIPMAP_LINEAR", GL_NEAREST_MIPMAP_LINEAR}, {"GL_LINEAR_MIPMAP_LINEAR", GL_LINEAR_MIPMAP_LINEAR},
        // texture wrapping (samplers)
        {"GL_REPEAT", GL_REPEAT}, {"GL_MIRRORED_REPEAT", GL_MIRRORED_REPEAT},
        {"GL_CLAMP_TO_EDGE", GL_CLAMP_TO_EDGE}, {"GL_CLAMP_TO_BORDER", GL_CLAMP_TO_BORDER},
    };
    if(!data.contains(key)) return fallback;
    std::string name = data[key].get<std::string>();
    auto found = gl_enums.find(name);
    if(found == gl_enums.end()) {
        printf("Unknown OpenGL enum \"%s\" for \"%s\", using the default\n", name.c_str(), key);
        return fallback;
    }
    return found->second;
}
