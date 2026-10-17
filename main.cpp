#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <vector>

// A vertex has a position and a color (read by the vertex shader as attributes 0 and 1)
struct Color {
    uint8_t r, g, b, a;
};

struct Vertex {
    float position[3];
    Color color;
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

// adds a filled circle (or oval) to the vertices and indices
// its just a center point + points around the edge, and a triangle from the center to each pair of edge points
// x radius is multiplied by 0.75 (600/800) so circles don't look stretched in the window
// lowkey inefficient, but i guess we could've actually drawn it by drawing ellipses using a lambda function but what i am doing is already overkill ngl.
void add_circle(std::vector<Vertex>& vertices, std::vector<uint16_t>& indices, float cx, float cy, float rx, float ry, Color color) {
    int segments = 40;
    int center = vertices.size();
    vertices.push_back({ {cx, cy, 0.0f}, color });
    for(int i = 0; i < segments; i++) {
        float angle = 2.0f * 3.14159f * i / segments;
        vertices.push_back({ {cx + rx * 0.75f * cosf(angle), cy + ry * sinf(angle), 0.0f}, color });
    }
    for(int i = 0; i < segments; i++) {
        indices.push_back(center);
        indices.push_back(center + 1 + i);
        indices.push_back(center + 1 + (i + 1) % segments);
    }
}

// adds a filled 5 pointed star to the vertices and indices
// same idea as add_circle: a center point + 10 edge points that alternate between the outer tips and the inner corners
// x is multiplied by 0.75 (600/800) too so the star doesn't look stretched in the window
void add_star(std::vector<Vertex>& vertices, std::vector<uint16_t>& indices, float cx, float cy, float outer_r, float inner_r, Color color) {
    int points = 10; // 5 tips + 5 inner corners
    int center = vertices.size();
    vertices.push_back({ {cx, cy, 0.0f}, color });
    for(int i = 0; i < points; i++) {
        float angle = 3.14159f / 2.0f + 2.0f * 3.14159f * i / points; // start at the top so a tip points up
        float r = (i % 2 == 0) ? outer_r : inner_r;
        vertices.push_back({ {cx + r * 0.75f * cosf(angle), cy + r * sinf(angle), 0.0f}, color });
    }
    for(int i = 0; i < points; i++) {
        indices.push_back(center);
        indices.push_back(center + 1 + i);
        indices.push_back(center + 1 + (i + 1) % points);
    }
}

void add_clipped_circle(std::vector<Vertex>& vertices, std::vector<uint16_t>& indices, float cx, float cy, float r, float clip_r, Color color) {
    int segments = 40;
    int center = vertices.size();
    vertices.push_back({ {cx * 0.75f, cy, 0.0f}, color });
    for(int i = 0; i < segments; i++) {
        float angle = 2.0f * 3.14159f * i / segments;
        float x = cx + r * cosf(angle), y = cy + r * sinf(angle);
        float d = sqrtf(x * x + y * y); 
        if(d > clip_r) {
            x = x / d * clip_r;
            y = y / d * clip_r;
        }
        vertices.push_back({ {x * 0.75f, y, 0.0f}, color });
    }
    for(int i = 0; i < segments; i++) {
        indices.push_back(center);
        indices.push_back(center + 1 + i);
        indices.push_back(center + 1 + (i + 1) % segments);
    }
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

    std::vector<Mesh> shapes;

    // Graduation bear, Omar
    std::vector<Vertex> bear_vertices;
    std::vector<uint16_t> bear_indices;

    Color black = {20, 20, 20, 255};
    Color brown = {150, 85, 45, 255};
    Color tan = {240, 195, 160, 255};
    Color white = {255, 255, 255, 255};
    Color pink = {230, 40, 140, 255};
    Color blue = {60, 170, 230, 255};
    Color yellow = {250, 220, 40, 255};

    // left ear
    add_circle(bear_vertices, bear_indices, -0.36f, 0.33f, 0.15f, 0.15f, black);
    add_circle(bear_vertices, bear_indices, -0.36f, 0.33f, 0.135f, 0.135f, brown);
    add_circle(bear_vertices, bear_indices, -0.36f, 0.33f, 0.08f, 0.08f, tan);
    // right ear
    add_circle(bear_vertices, bear_indices, 0.36f, 0.33f, 0.15f, 0.15f, black);
    add_circle(bear_vertices, bear_indices, 0.36f, 0.33f, 0.135f, 0.135f, brown);
    add_circle(bear_vertices, bear_indices, 0.36f, 0.33f, 0.08f, 0.08f, tan);
    // head
    add_circle(bear_vertices, bear_indices, 0.0f, 0.0f, 0.5f, 0.43f, black);
    add_circle(bear_vertices, bear_indices, 0.0f, 0.0f, 0.485f, 0.415f, brown);
    // left eye
    add_circle(bear_vertices, bear_indices, -0.19f, 0.06f, 0.12f, 0.14f, black);
    add_circle(bear_vertices, bear_indices, -0.19f, 0.06f, 0.105f, 0.125f, white);
    add_circle(bear_vertices, bear_indices, -0.19f, 0.06f, 0.075f, 0.09f, pink);
    add_circle(bear_vertices, bear_indices, -0.205f, 0.05f, 0.04f, 0.045f, blue);
    add_circle(bear_vertices, bear_indices, -0.17f, 0.11f, 0.02f, 0.022f, yellow);
    // right eye
    add_circle(bear_vertices, bear_indices, 0.19f, 0.06f, 0.12f, 0.14f, black);
    add_circle(bear_vertices, bear_indices, 0.19f, 0.06f, 0.105f, 0.125f, white);
    add_circle(bear_vertices, bear_indices, 0.19f, 0.06f, 0.075f, 0.09f, pink);
    add_circle(bear_vertices, bear_indices, 0.175f, 0.05f, 0.04f, 0.045f, blue);
    add_circle(bear_vertices, bear_indices, 0.21f, 0.11f, 0.02f, 0.022f, yellow);
    // muzzle and nose
    add_circle(bear_vertices, bear_indices, 0.0f, -0.2f, 0.23f, 0.17f, black);
    add_circle(bear_vertices, bear_indices, 0.0f, -0.2f, 0.215f, 0.155f, tan);
    add_circle(bear_vertices, bear_indices, 0.0f, -0.12f, 0.05f, 0.032f, black);

    Mesh bear;
    bear.create(bear_vertices, bear_indices);
    shapes.push_back(bear);

    // Star
    std::vector<Vertex> star_vertices;
    std::vector<uint16_t> star_indices;

    Color reddish_purple = {175, 30, 110, 255};

    // black outline first, then the colored star on top (same layering trick as the bear)
    add_star(star_vertices, star_indices, 0.0f, 0.0f, 0.5f, 0.2f, black);
    add_star(star_vertices, star_indices, 0.0f, 0.0f, 0.47f, 0.185f, reddish_purple);

    Mesh star;
    star.create(star_vertices, star_indices);
    shapes.push_back(star);

    // Ball
    std::vector<Vertex> ball_vertices;
    std::vector<uint16_t> ball_indices;

    add_circle(ball_vertices, ball_indices, 0.0f, 0.0f, 0.47f, 0.47f, black);
    add_circle(ball_vertices, ball_indices, 0.0f, 0.0f, 0.45f, 0.45f, white);
    add_circle(ball_vertices, ball_indices, 0.0f, 0.0f, 0.12f, 0.12f, black);
    for(int k = 0; k < 5; k++) {
        float angle = 3.14159f / 2.0f + 2.0f * 3.14159f * k / 5.0f;
        add_clipped_circle(ball_vertices, ball_indices, 0.45f * cosf(angle), 0.45f * sinf(angle), 0.12f, 0.45f, black);
    }

    Mesh ball;
    ball.create(ball_vertices, ball_indices);
    shapes.push_back(ball);

    size_t current_shape = 0;

    //  game loop
    while(!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        //  input handling
        // ESC quits the game
        if(glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        // number keys 1..N switch the drawn shape (GLFW_KEY_1..GLFW_KEY_9 are consecutive)
        for(size_t i = 0; i < shapes.size() && i < 9; i++)
            if(glfwGetKey(window, GLFW_KEY_1 + (int)i) == GLFW_PRESS)
                current_shape = i;

        // mouse position -> -1..1 coords (y flipped since mouse y goes down)
        double mouse_x, mouse_y;
        glfwGetCursorPos(window, &mouse_x, &mouse_y);
        int window_w, window_h;
        glfwGetWindowSize(window, &window_w, &window_h);
        float x = 2.0f * (float)mouse_x / window_w - 1.0f;
        float y = 1.0f - 2.0f * (float)mouse_y / window_h;

        //  rendering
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
