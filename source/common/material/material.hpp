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

// One texture map of a lit material: the image and how to read it.
// A null texture means "not given": the material uses a 1x1 default texture instead.
struct TextureMap {
    Texture2D* texture = nullptr;
    Sampler* sampler = nullptr;
};

// A material lit by the scene's lights (lit.vert / lit.frag, Blinn-Phong).
// Five maps describe the surface; each one may be left out and gets a 1x1 default:
//   albedo            base color and opacity           default white
//   specular          color/strength of highlights     default white
//   roughness         r: 0 = sharp, 1 = dull highlight default mid-gray (0.5)
//   ambient_occlusion r: how much ambient light reaches default white (fully open)
//   emissive          light the surface gives off      default black (none)
// They are bound to texture units 0-4 in that order.
// Shader uniforms: vec4 tint, float alpha_threshold, sampler2D material.albedo ... material.emissive.
// The renderer sends the rest (matrices, camera position, lights, ambient colors).
struct LitMaterial : public TintedMaterial {
    TextureMap albedo, specular, roughness, ambient_occlusion, emissive;
    // Pixels with alpha below this are discarded (cut-outs like sprites). 0 = nothing is discarded.
    float alpha_threshold = 0.0f;

    void setup() const override;
    // Keys (plus the TintedMaterial keys):
    //   "sampler": "name"  used by every map that doesn't name its own
    //   "albedo", "specular", "roughness", "ambientOcclusion", "emissive":
    //       a texture name, or { "texture": "name", "sampler": "name" }
    //   "alphaThreshold": 0.5
    void deserialize(const nlohmann::json& data) override;
};

// Frees the 1x1 default textures that lit materials use for missing maps.
// They are created again the next time a lit material needs them.
void destroy_default_textures();

// Creates an empty material of the given scene-file "type": "tinted", "textured" or "lit".
// Returns nullptr (and prints a message) for an unknown type. The caller deletes it.
Material* create_material(const std::string& type);
