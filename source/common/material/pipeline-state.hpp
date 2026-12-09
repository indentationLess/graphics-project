#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

// The fixed-function OpenGL settings used to draw something: face culling, depth testing,
// blending and the color/depth write masks. Every Material has one, and setup() applies it
// right before that material's objects are drawn.
// The defaults are OpenGL's own defaults (everything off, all masks on).
struct PipelineState {
    // Skip triangles that face away from the camera
    struct {
        bool enabled = false;
        GLenum culled_face = GL_BACK; // which side to throw away
        GLenum front_face = GL_CCW;   // counter-clockwise on screen = front
    } face_culling;

    // Keep only the closest surface per pixel
    struct {
        bool enabled = false;
        GLenum function = GL_LESS; // pass if the new depth is less than the stored one
    } depth_testing;

    // Mix the new color with the color already in the framebuffer:
    // result = source * source_factor  (equation)  destination * destination_factor
    struct {
        bool enabled = false;
        GLenum equation = GL_FUNC_ADD;
        GLenum source_factor = GL_SRC_ALPHA;
        GLenum destination_factor = GL_ONE_MINUS_SRC_ALPHA;
        glm::vec4 constant_color = glm::vec4(0.0f); // used by the GL_*CONSTANT* factors
    } blending;

    // Which color channels (r, g, b, a) are written
    glm::bvec4 color_mask = glm::bvec4(true);
    // Whether the depth buffer is written. Transparent objects turn this off so they
    // don't hide what is drawn behind them later. It also blocks glClear on depth!
    bool depth_mask = true;

    // Sends all the settings above to OpenGL
    void setup() const;

    // Reads the settings from a scene-file object; missing keys keep their defaults:
    // { "faceCulling":  { "enabled": true, "culledFace": "GL_BACK", "frontFace": "GL_CCW" },
    //   "depthTesting": { "enabled": true, "function": "GL_LEQUAL" },
    //   "blending":     { "enabled": true, "equation": "GL_FUNC_ADD", "sourceFactor": "GL_SRC_ALPHA",
    //                     "destinationFactor": "GL_ONE_MINUS_SRC_ALPHA", "constantColor": [0, 0, 0, 0] },
    //   "colorMask": [true, true, true, true],
    //   "depthMask": true }
    void deserialize(const nlohmann::json& data);
};
