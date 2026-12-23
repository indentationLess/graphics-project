#pragma once

#include <stdint.h>
#include <stddef.h>
#include <vector>

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

// 4 bytes: r, g, b, a. The VAO normalizes them so 255 becomes 1.0 in the shader.
struct Color {
    uint8_t r, g, b, a;
};

// One vertex, laid out exactly as the GPU reads it (see Mesh::create).
// Shader inputs: layout(location = 0) position, 1 color, 2 tex_coord, 3 normal.
struct Vertex {
    glm::vec3 position;  // 12 bytes
    Color color;         // 4 bytes
    glm::vec2 tex_coord; // 8 bytes, UV: (0,0) = bottom-left of the texture
    glm::vec3 normal;    // 12 bytes, used for lighting in Phase 3
};

// A shape stored on the GPU: a VBO (vertices), an EBO (indices) and a VAO that
// remembers how to read them. create() once, draw() every frame, destroy() at the end.
struct Mesh {
    GLuint vbo = 0, ebo = 0, vao = 0;
    GLsizei count = 0; // how many indices to draw

    void create(const std::vector<Vertex>& vertices, const std::vector<uint16_t>& indices) {
        // 1. VAO first: it records everything below
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);

        // 2. VBO: upload the vertices
        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

        // 3. Attributes: how to read one vertex
        glEnableVertexAttribArray(0); // position
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));
        glEnableVertexAttribArray(1); // color
        glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void*)offsetof(Vertex, color));
        glEnableVertexAttribArray(2); // tex_coord
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, tex_coord));
        glEnableVertexAttribArray(3); // normal
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));

        // 4. EBO: upload the indices (the VAO remembers this binding too)
        glGenBuffers(1, &ebo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(uint16_t), indices.data(), GL_STATIC_DRAW);

        // 5. Done: unbind the VAO, keep the count
        glBindVertexArray(0);
        count = (GLsizei)indices.size();
    }

    // Loads the mesh from a scene-file entry: the path of an .obj file, relative to the assets
    // folder, e.g. "models/cube.obj". Defined in mesh-utils.cpp next to the OBJ loader.
    void deserialize(const nlohmann::json& data);

    // Binding the VAO brings back the attributes, the VBO and the EBO
    void draw() const {
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_SHORT, 0);
        glBindVertexArray(0);
    }

    // GPU memory is not freed by C++: every glGen needs a matching glDelete
    void destroy() {
        if(vao) glDeleteVertexArrays(1, &vao);
        if(vbo) glDeleteBuffers(1, &vbo);
        if(ebo) glDeleteBuffers(1, &ebo);
        vao = vbo = ebo = 0;
        count = 0;
    }
};
