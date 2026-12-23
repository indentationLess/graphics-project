#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "../game-values.hpp"
#include "../material/material.hpp"
#include "../texture/sampler.hpp"
#include "../texture/texture2d.hpp"

// Effects applied to the finished picture, one after the other. The scene is drawn into an offscreen
// image instead of the window. Each pass reads the picture so far as a texture and draws it, changed,
// over a full screen: into the other of two images (they take turns, "ping-pong", because a shader
// can't read the image it is drawing into), and the last pass into the window.
//
// Scene file ("postprocess" in the renderer's settings): a list of passes, or just one.
//   [ { "shader": "retro", "uniforms": { "rows": 360, "levels": 24 } },
//     { "shader": "damage_flash", "uniforms": { "strength": "player.damage_flash" } } ]
// A uniform is a number, or the name of a game value it follows.
struct PostprocessChain {
    // Call once, after the assets are loaded
    void initialize(const nlohmann::json& config);
    void destroy();

    bool is_enabled() const { return !passes.empty(); }

    // Everything drawn after this goes into the offscreen image. Clear it as usual.
    void begin(glm::ivec2 framebuffer_size);
    // Runs the passes and puts the result in the window
    void finish(const GameValues& values);

private:
    struct Uniform {
        float value = 0.0f;
        std::string source; // the game value to follow; empty = always `value`
    };
    struct Pass {
        TexturedMaterial material; // the effect's shader, reading the picture so far
        std::unordered_map<std::string, Uniform> uniforms;
    };
    std::vector<Pass> passes;

    GLuint framebuffers[2] = {0, 0};
    Texture2D color_targets[2]; // the two images. The second one is only made for two passes or more.
    Texture2D depth_target;     // for drawing the scene, which goes into the first image
    glm::ivec2 target_size = glm::ivec2(0); // recreated when the window's size changes
    Sampler sampler;
    GLuint vertex_array = 0; // empty: the full-screen triangle needs no buffers

    void create_targets(glm::ivec2 size);
    void destroy_targets();
};
