#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "../components/light.hpp"
#include "../components/sprite-renderer.hpp"
#include "../ecs/world.hpp"
#include "../material/material.hpp"
#include "../mesh/mesh.hpp"
#include "../texture/sampler.hpp"
#include "../texture/texture2d.hpp"

// The most lights a lit object can receive: must match MAX_LIGHTS in assets/shaders/lit.frag
const int MAX_LIGHTS = 16;

// One object to draw this frame
struct RenderCommand {
    glm::mat4 local_to_world; // the entity's model matrix
    glm::vec3 center;         // its position in the world, used to sort transparent objects
    Mesh* mesh;
    Material* material;
    glm::vec2 uv_scale;       // how many times the textures repeat over the mesh
};

// Draws the world every frame, in the order the project document asks for:
//   1. opaque objects (any order: the depth test sorts them out), then sprites. Their transparent
//      pixels are thrown away rather than blended, so they count as opaque and need no sorting,
//   2. the sky (behind everything, only where nothing was drawn),
//   3. transparent objects, sorted from far to near so the blending mixes in the right order.
// Lit materials also get the scene's lights (every LightComponent in the world, at most
// MAX_LIGHTS), the camera position and the two hemisphere ambient colors.
// If a post-processing effect is configured, all of that is drawn into an offscreen framebuffer
// first, and then a full-screen triangle copies it to the window through the post-process shader.
//
// Configured from the scene file's "renderer" object (every part is optional):
// { "clearColor": [0, 0, 0, 1],
//   "ambient": { "sky": [0.2, 0.2, 0.25], "ground": [0.05, 0.05, 0.05] },
//   "sky": { "mesh": "sphere", "material": "sky",
//            "mapping": "cylindrical", "repeats": 4, "horizon": 0.22 },
//   "postprocess": { "shader": "vignette", "uniforms": { "strength": 0.6, "radius": 0.3 } } }
struct ForwardRenderer {
    glm::vec4 clear_color = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);

    // Ambient light for lit materials: surfaces facing up get sky_ambient, facing down ground_ambient
    glm::vec3 sky_ambient = glm::vec3(0.0f);
    glm::vec3 ground_ambient = glm::vec3(0.0f);

    // Lists rebuilt every frame
    std::vector<RenderCommand> opaque_commands;
    std::vector<RenderCommand> transparent_commands;
    std::vector<SpriteRendererComponent*> sprites;
    std::vector<LightComponent*> lights;
    // Shader programs that already received this frame's lights. A uniform keeps its value
    // inside its program until it is changed, so the lights are sent once per frame per shader,
    // not once per object.
    std::vector<GLuint> programs_with_lights;
    bool warned_too_many_lights = false; // print the "too many lights" message only once

    // Sky (assets owned by the AssetLoaders)
    Mesh* sky_mesh = nullptr;
    Material* sky_material = nullptr;
    // How the sky image is wrapped (see sky.frag): equirectangular covers every direction,
    // cylindrical is a strip around the horizon, repeated sky_repeats times
    bool sky_cylindrical = false;
    float sky_repeats = 4.0f;
    float sky_horizon = 0.22f; // where the horizon is in the strip: 0 = its bottom edge, 1 = its top

    // The square every sprite is drawn with, from (0, 0) to (1, 1). Created with the first sprite.
    Mesh sprite_square;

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
    // Sets up the command's material, sends its matrices (and the lights, for lit materials)
    // and draws its mesh
    void draw_command(const RenderCommand& command, const glm::mat4& VP, glm::vec3 camera_position);

    // Draws a sprite: picks the picture for the side the camera sees, and lets sprite.vert turn it
    // toward the camera
    void draw_sprite(const SpriteRendererComponent* sprite, const glm::mat4& VP, glm::vec3 camera_position, glm::vec3 camera_right);

    // Sends the lights, the ambient colors and the camera position to a lit material's shader,
    // if that shader didn't get them yet this frame. The shader must already be in use.
    void send_lights(const LitMaterial* material, glm::vec3 camera_position);

    // (Re)creates the offscreen framebuffer and its two images at the given size
    void create_render_targets(glm::ivec2 size);
    void destroy_render_targets();
};
