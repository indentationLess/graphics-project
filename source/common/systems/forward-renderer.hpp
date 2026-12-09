#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "../ecs/world.hpp"
#include "../material/material.hpp"
#include "../mesh/mesh.hpp"
#include "../texture/sampler.hpp"
#include "../texture/texture2d.hpp"

// One object to draw this frame
struct RenderCommand {
    glm::mat4 local_to_world; // the entity's model matrix
    glm::vec3 center;         // its position in the world, used to sort transparent objects
    Mesh* mesh;
    Material* material;
};

// Draws the world every frame, in the order the project document asks for:
//   1. opaque objects (any order: the depth test sorts them out),
//   2. the sky (behind everything, only where nothing was drawn),
//   3. transparent objects, sorted from far to near so the blending mixes in the right order.
// If a post-processing effect is configured, all of that is drawn into an offscreen framebuffer
// first, and then a full-screen triangle copies it to the window through the post-process shader.
//
// Configured from the scene file's "renderer" object (every part is optional):
// { "clearColor": [0, 0, 0, 1],
//   "sky": { "mesh": "sphere", "material": "sky" },
//   "postprocess": { "shader": "vignette", "uniforms": { "strength": 0.6, "radius": 0.3 } } }
struct ForwardRenderer {
    glm::vec4 clear_color = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);

    // Lists rebuilt every frame
    std::vector<RenderCommand> opaque_commands;
    std::vector<RenderCommand> transparent_commands;

    // Sky (assets owned by the AssetLoaders)
    Mesh* sky_mesh = nullptr;
    Material* sky_material = nullptr;

    // Post-processing
    bool postprocess_enabled = false;
    GLuint postprocess_framebuffer = 0;      // the offscreen "screen" the scene is drawn into
    Texture2D color_target, depth_target;    // its color and depth images
    glm::ivec2 target_size = glm::ivec2(0);  // their size (recreated when the window size changes)
    Sampler postprocess_sampler;             // how the post shader reads color_target
    TexturedMaterial postprocess_material;   // post shader + color_target + sampler
    std::unordered_map<std::string, float> postprocess_uniforms; // extra settings from the file
    GLuint fullscreen_vertex_array = 0;      // an empty VAO: the full-screen triangle needs no buffers

    // Reads the "renderer" settings. Call once, after the assets are loaded.
    void initialize(const nlohmann::json& config);

    // Draws the world as seen by its first camera into the window (or into the offscreen
    // framebuffer first, if post-processing is on). framebuffer_size = the window's size in pixels.
    void render(World* world, glm::ivec2 framebuffer_size);

    // Frees the renderer's own GPU objects
    void destroy();

private:
    // (Re)creates the offscreen framebuffer and its two images at the given size
    void create_render_targets(glm::ivec2 size);
    void destroy_render_targets();
};
