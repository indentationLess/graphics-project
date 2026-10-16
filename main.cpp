#include <stdio.h>
#include <stdlib.h>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <vector>

// A vertex has a position and a color (read by the vertex shader as attributes 0 and 1)
struct Vertex {
    float position[3];
    uint8_t color[4];
};

// Holds the OpenGL objects (VBO, EBO, VAO) needed to draw one shape
struct Mesh {
    GLuint vbo = 0, ebo = 0, vao = 0;
    GLsizei count = 0; // The number of indices to draw

    void create(const std::vector<Vertex>& vertices, const std::vector<uint16_t>& indices) {
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);

        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));

        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void*)offsetof(Vertex, color));

        glGenBuffers(1, &ebo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(uint16_t), indices.data(), GL_STATIC_DRAW);

        glBindVertexArray(0);
        count = (GLsizei)indices.size();
    }

    void destroy() {
        if(vao) glDeleteVertexArrays(1, &vao);
        if(vbo) glDeleteBuffers(1, &vbo);
        if(ebo) glDeleteBuffers(1, &ebo);
        vao = vbo = ebo = 0;
        count = 0;
    }

    void draw() const {
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_SHORT, 0);
        glBindVertexArray(0);
    }
};

// Load and compile a shader from a file
// shader_type: either GL_VERTEX_SHADER or GL_FRAGMENT_SHADER
GLuint load_shader(const char* file_path, GLenum shader_type) {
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

    GLuint shader = glCreateShader(shader_type);
    glShaderSource(shader, 1, &file_content, NULL);
    glCompileShader(shader);
    free(file_content);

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

// Load a program from a vertex and a fragment shader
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

#define WINDOW_W 800
#define WINDOW_H 600

int main() {
    //  Startup
    if(!glfwInit()) {
        printf("Failed to initialize GLFW\n");
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    GLFWwindow* window = glfwCreateWindow(WINDOW_W, WINDOW_H, "SWGCG301 Phase 1", NULL, NULL);
    if(!window) {
        printf("Failed to create Window\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    if(!gladLoadGL(glfwGetProcAddress)) {
        printf("Failed to initialize GLAD\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    GLuint program = load_program(SHADER_DIR "main.vert", SHADER_DIR "main.frag");
    if(!program) {
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    GLint offset_location = glGetUniformLocation(program, "offset");

    // One mesh per team member. Pressing key i (1..N) draws shapes[i-1].
    // To add a shape: create a Mesh from its vertices & triangle indices, then push it into this list.
    std::vector<Mesh> shapes;
    Mesh triangle;
    triangle.create({
        { { 0.0f,  0.5f, 0.0f }, {255, 255, 255, 255} },
        { {-0.5f, -0.5f, 0.0f }, {255, 255, 255, 255} },
        { { 0.5f, -0.5f, 0.0f }, {255, 255, 255, 255} },
    }, { 0, 1, 2 });
    shapes.push_back(triangle);

    size_t current_shape = 0;

    //  Game loop
    while(!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        //  Input handling
        // ESC quits the game
        if(glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        // Number keys 1..N switch the drawn shape (GLFW_KEY_1..GLFW_KEY_9 are consecutive)
        for(size_t i = 0; i < shapes.size() && i < 9; i++)
            if(glfwGetKey(window, GLFW_KEY_1 + (int)i) == GLFW_PRESS)
                current_shape = i;

        // Mouse position -> -1..1 coords (y flipped since mouse y goes down)
        // Uses window size not framebuffer size, mouse is in window units (matters on retina)
        double mouse_x, mouse_y;
        glfwGetCursorPos(window, &mouse_x, &mouse_y);
        int window_w, window_h;
        glfwGetWindowSize(window, &window_w, &window_h);
        float x = 2.0f * (float)mouse_x / window_w - 1.0f;
        float y = 1.0f - 2.0f * (float)mouse_y / window_h;

        //  Rendering
        int framebuffer_w, framebuffer_h;
        glfwGetFramebufferSize(window, &framebuffer_w, &framebuffer_h);
        glViewport(0, 0, framebuffer_w, framebuffer_h);

        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(program);
        glUniform2f(offset_location, x, y); // move the shape to the mouse
        shapes[current_shape].draw();

        glfwSwapBuffers(window);
    }

    //  Clean up
    for(Mesh& shape : shapes) shape.destroy();
    glDeleteProgram(program);

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
