#pragma once

#include <string>

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "../shader/shader.hpp"
#include "../texture/sampler.hpp"
#include "../texture/texture2d.hpp"
#include "pipeline-state.hpp"

// Material: which shader + which uniform values + which pipeline state (Lab 8).
// The base class is abstract: every kind of material decides in setup() which uniforms it sends.
// Shaders, textures and samplers are shared assets, so a material only points to them.
struct Material {
    Shader* shader = nullptr;
    PipelineState pipeline_state;
    // Transparent objects are drawn after the opaque ones and sorted far to near (forward renderer)
    bool transparent = false;

    // Called right before drawing an object with this material:
    // applies the pipeline state, uses the shader and sends the material's uniforms.
    virtual void setup() const = 0;

    // Reads the material's settings from a scene-file object (see each subclass for its keys).
    virtual void deserialize(const nlohmann::json& data);

    GLint get_uniform_location(const char* name) const {
        if(shader) return shader->get_uniform_location(name);
        else return -1;
    }

    // Materials are deleted through a Material*, so the destructor must be virtual
    // or the subclass part would never be destroyed.
    virtual ~Material() {}
};

// An untextured material with one uniform color (Lab 8's StandardMaterial).
// Shader uniforms: vec4 tint.
struct TintedMaterial : public Material {
    glm::vec4 tint = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);

    void setup() const override;
    // Keys: "tint": [r, g, b, a] (plus the base Material keys: "shader", "pipelineState", "transparent")
    void deserialize(const nlohmann::json& data) override;
};

// A tinted material that also reads a texture: color = tint * vertex color * texture.
// Shader uniforms: vec4 tint, sampler2D tex, float alpha_threshold.
struct TexturedMaterial : public TintedMaterial {
    Texture2D* texture = nullptr;
    Sampler* sampler = nullptr;
    // Pixels with alpha below this are discarded (cut-outs like fences and sprites).
    // 0 = nothing is discarded.
    float alpha_threshold = 0.0f;

    void setup() const override;
    // Keys: "texture": "name", "sampler": "name", "alphaThreshold": 0.5 (plus the TintedMaterial keys)
    void deserialize(const nlohmann::json& data) override;
};

// Creates an empty material of the given scene-file "type": "tinted" or "textured".
// Returns nullptr (and prints a message) for an unknown type. The caller deletes it.
Material* create_material(const std::string& type);
