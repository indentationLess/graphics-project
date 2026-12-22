#include "mesh-utils.hpp"

#include <stdio.h>
#include <string.h>
#include <unordered_map>
#include <string>

#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>

#include "../deserialize-utils.hpp"

void Mesh::deserialize(const nlohmann::json& data) {
    if(!data.is_string()) {
        printf("A mesh entry must be the path of an .obj file\n");
        return;
    }
    std::string path = asset_path(data.get<std::string>());
    *this = load_obj(path.c_str());
}

// The OBJ format numbers positions, UVs and normals separately, but OpenGL needs one index per
// whole vertex. A map from vertex bytes to index lets identical corners share one index.
// Vertex has no padding (36 bytes of floats and bytes), so its raw bytes are a safe key.
static_assert(sizeof(Vertex) == 36, "Vertex must have no padding bytes");
static std::string vertex_key(const Vertex& vertex) {
    return std::string((const char*)&vertex, sizeof(Vertex));
}

Mesh load_obj(const char* file_path) {
    Mesh mesh;

    tinyobj::ObjReaderConfig config;
    config.triangulate = true;  // quads and polygons become triangles
    config.vertex_color = true; // missing vertex colors default to white
    tinyobj::ObjReader reader;
    if(!reader.ParseFromFile(file_path, config)) {
        printf("Failed to load OBJ \"%s\": %s\n", file_path, reader.Error().c_str());
        return mesh;
    }
    if(!reader.Warning().empty())
        printf("OBJ \"%s\": %s", file_path, reader.Warning().c_str());

    const tinyobj::attrib_t& attrib = reader.GetAttrib();
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
    std::unordered_map<std::string, uint16_t> vertex_to_index;

    for(const tinyobj::shape_t& shape : reader.GetShapes()) {
        const std::vector<tinyobj::index_t>& corners = shape.mesh.indices;
        // After triangulation every 3 corners make one triangle
        for(size_t first = 0; first + 2 < corners.size(); first += 3) {
            Vertex triangle[3];
            for(int k = 0; k < 3; k++) {
                const tinyobj::index_t& corner = corners[first + k];
                Vertex& vertex = triangle[k];
                memset(&vertex, 0, sizeof(Vertex)); // so missing parts are 0

                int p = corner.vertex_index;
                vertex.position = glm::vec3(attrib.vertices[3 * p + 0], attrib.vertices[3 * p + 1], attrib.vertices[3 * p + 2]);

                vertex.color = {255, 255, 255, 255};
                if(3 * p + 2 < (int)attrib.colors.size()) {
                    vertex.color.r = (uint8_t)(glm::clamp(attrib.colors[3 * p + 0], 0.0f, 1.0f) * 255.0f);
                    vertex.color.g = (uint8_t)(glm::clamp(attrib.colors[3 * p + 1], 0.0f, 1.0f) * 255.0f);
                    vertex.color.b = (uint8_t)(glm::clamp(attrib.colors[3 * p + 2], 0.0f, 1.0f) * 255.0f);
                }

                if(corner.texcoord_index >= 0) {
                    int t = corner.texcoord_index;
                    vertex.tex_coord = glm::vec2(attrib.texcoords[2 * t + 0], attrib.texcoords[2 * t + 1]);
                }
                if(corner.normal_index >= 0) {
                    int n = corner.normal_index;
                    vertex.normal = glm::vec3(attrib.normals[3 * n + 0], attrib.normals[3 * n + 1], attrib.normals[3 * n + 2]);
                }
            }

            // Corners without a normal get the triangle's own normal.
            // Counter-clockwise corners (the front face) give a normal pointing out of the front.
            glm::vec3 face_normal = glm::cross(triangle[1].position - triangle[0].position,
                                               triangle[2].position - triangle[0].position);
            if(glm::length(face_normal) > 0.0f) face_normal = glm::normalize(face_normal);
            else face_normal = glm::vec3(0.0f, 1.0f, 0.0f);

            for(int k = 0; k < 3; k++) {
                if(corners[first + k].normal_index < 0) triangle[k].normal = face_normal;

                std::string key = vertex_key(triangle[k]);
                auto found = vertex_to_index.find(key);
                if(found != vertex_to_index.end()) {
                    indices.push_back(found->second);
                } else {
                    if(vertices.size() > UINT16_MAX) {
                        printf("OBJ \"%s\" has more than 65536 unique vertices, too many for uint16_t indices\n", file_path);
                        return mesh;
                    }
                    uint16_t index = (uint16_t)vertices.size();
                    vertices.push_back(triangle[k]);
                    vertex_to_index[key] = index;
                    indices.push_back(index);
                }
            }
        }
    }

    if(indices.empty()) {
        printf("OBJ \"%s\" has no faces\n", file_path);
        return mesh;
    }
    mesh.create(vertices, indices);
    return mesh;
}

Mesh create_box(glm::vec3 min, glm::vec3 max, glm::vec2 texture_size) {
    // Each face: its normal, and which way is right and up for someone looking at it from outside
    struct Face { glm::vec3 normal, right, up; };
    const Face faces[6] = {
        {{ 0,  0,  1}, { 1, 0,  0}, {0, 1,  0}}, // front
        {{ 0,  0, -1}, {-1, 0,  0}, {0, 1,  0}}, // back
        {{ 1,  0,  0}, { 0, 0, -1}, {0, 1,  0}}, // right
        {{-1,  0,  0}, { 0, 0,  1}, {0, 1,  0}}, // left
        {{ 0,  1,  0}, { 1, 0,  0}, {0, 0, -1}}, // top
        {{ 0, -1,  0}, { 1, 0,  0}, {0, 0,  1}}, // bottom
    };
    // The four corners, counter-clockwise: how far along right and up
    const glm::vec2 corners[4] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};

    glm::vec3 center = (min + max) * 0.5f, half_size = (max - min) * 0.5f;
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
    for(const Face& face : faces) {
        uint16_t first = (uint16_t)vertices.size();
        for(glm::vec2 corner : corners) {
            Vertex vertex;
            vertex.position = (face.normal + face.right * corner.x + face.up * corner.y) * half_size;
            vertex.color = {255, 255, 255, 255};
            vertex.normal = face.normal;
            // How far the corner is from the world's origin along the face, measured in textures
            glm::vec3 world_position = center + vertex.position;
            vertex.tex_coord = glm::vec2(glm::dot(world_position, face.right), glm::dot(world_position, face.up)) / texture_size;
            vertices.push_back(vertex);
        }
        for(int i : {0, 1, 2, 2, 3, 0}) indices.push_back((uint16_t)(first + i));
    }
    Mesh mesh;
    mesh.create(vertices, indices);
    return mesh;
}
