#include "shader.hpp"

#include <stdio.h>
#include <stdlib.h>

#include "../deserialize-utils.hpp"

void Shader::deserialize(const nlohmann::json& data) {
    if(!data.is_object() || !data.contains("vs") || !data.contains("fs")) {
        printf("A shader needs \"vs\" and \"fs\" paths\n");
        return;
    }
    std::string vs_path = asset_path(data["vs"].get<std::string>());
    std::string fs_path = asset_path(data["fs"].get<std::string>());
    create(vs_path.c_str(), fs_path.c_str());
}

GLuint load_shader(const char* file_path, GLenum shader_type) {
    // Read the whole file into a C string
    FILE* file = fopen(file_path, "rb");
    if(!file) {
        printf("Failed to open file: %s\n", file_path);
        return 0;
    }
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);
    char* file_content = (char*)malloc(file_size + 1);
    fread(file_content, file_size, 1, file);
    file_content[file_size] = '\0';
    fclose(file);

    // Hand the GLSL text to OpenGL and compile it
    GLuint shader = glCreateShader(shader_type);
    glShaderSource(shader, 1, &file_content, NULL);
    glCompileShader(shader);
    free(file_content);

    // Errors only show up at run time, so always print the info log
    int success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if(!success) {
        int log_length;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &log_length);
        GLchar* info_log = (GLchar*)malloc(log_length);
        glGetShaderInfoLog(shader, log_length, NULL, info_log);
        printf("Shader \"%s\" compilation failed: %s\n", file_path, info_log);
        free(info_log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint load_program(const char* vs_path, const char* fs_path) {
    GLuint vertex_shader = load_shader(vs_path, GL_VERTEX_SHADER);
    if(!vertex_shader) return 0;

    GLuint fragment_shader = load_shader(fs_path, GL_FRAGMENT_SHADER);
    if(!fragment_shader) {
        glDeleteShader(vertex_shader);
        return 0;
    }

    GLuint program = glCreateProgram();
    glAttachShader(program, vertex_shader);
    glAttachShader(program, fragment_shader);
    glLinkProgram(program);
    // The program keeps the compiled code, so the shader objects are not needed anymore
    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);

    int success;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if(!success) {
        int log_length;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &log_length);
        char* log = (char*)malloc(log_length);
        glGetProgramInfoLog(program, log_length, NULL, log);
        printf("Linking %s & %s failed: %s\n", vs_path, fs_path, log);
        free(log);
        glDeleteProgram(program);
        return 0;
    }
    return program;
}
