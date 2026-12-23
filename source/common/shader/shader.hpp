#pragma once

#include <glad/gl.h>
#include <nlohmann/json.hpp>

// Loads and compiles one shader stage from a file.
// shader_type: either GL_VERTEX_SHADER or GL_FRAGMENT_SHADER.
// Prints the compiler log and returns 0 on failure.
GLuint load_shader(const char* file_path, GLenum shader_type);

// Loads a program from a vertex and a fragment shader file.
// Prints the compiler/linker log and returns 0 on failure.
GLuint load_program(const char* vs_path, const char* fs_path);

// A linked shader program (vertex + fragment shader).
// create() once before the game loop, destroy() once at the end.
// Usage: glUseProgram(shader.program), then send uniforms with
// glUniform*(shader.get_uniform_location("name"), ...).
struct Shader {
    GLuint program = 0; // 0 = not created, or failed to compile/link

    void create(const char* vs_path, const char* fs_path) {
        program = load_program(vs_path, fs_path);
    }

    // Creates the program from a scene-file entry: { "vs": "shaders/x.vert", "fs": "shaders/x.frag" }
    // (paths relative to the assets folder)
    void deserialize(const nlohmann::json& data);

    void destroy() {
        if(program) glDeleteProgram(program);
        program = 0;
    }

    // Where a uniform lives in the program, or -1 if the name is wrong
    // or the shader never uses it (glUniform* ignores -1).
    GLint get_uniform_location(const char* name) const {
        return glGetUniformLocation(program, name);
    }
};
