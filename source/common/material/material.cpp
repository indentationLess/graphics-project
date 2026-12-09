#include "material.hpp"

#include <stdio.h>

#include "../deserialize-utils.hpp"

// Base material keys:
// { "pipelineState": { ... see PipelineState::deserialize ... }, "transparent": false }
// The "shader" (and "texture"/"sampler") names are looked up by the asset loaders (Step 3).
void Material::deserialize(const nlohmann::json& data) {
    if(!data.is_object()) return;
    if(data.contains("pipelineState")) pipeline_state.deserialize(data["pipelineState"]);
    transparent = data.value("transparent", transparent);
}

void TintedMaterial::setup() const {
    pipeline_state.setup();
    if(shader) {
        glUseProgram(shader->program);
        glUniform4f(get_uniform_location("tint"), tint.r, tint.g, tint.b, tint.a);
    } else {
        glUseProgram(0); // nothing will be drawn
    }
}

void TintedMaterial::deserialize(const nlohmann::json& data) {
    Material::deserialize(data);
    if(!data.is_object()) return;
    tint = read_vec4(data, "tint", tint);
}

void TexturedMaterial::setup() const {
    TintedMaterial::setup(); // pipeline state, shader and tint
    if(!shader) return;

    // The texture and its sampler go on texture unit 0,
    // and the shader's sampler2D is told to read unit 0
    glActiveTexture(GL_TEXTURE0);
    if(texture) texture->bind();
    else glBindTexture(GL_TEXTURE_2D, 0);
    if(sampler) sampler->bind(0);
    else glBindSampler(0, 0); // no sampler: the texture's own parameters are used
    glUniform1i(get_uniform_location("tex"), 0);
    glUniform1f(get_uniform_location("alpha_threshold"), alpha_threshold);
}

void TexturedMaterial::deserialize(const nlohmann::json& data) {
    TintedMaterial::deserialize(data);
    if(!data.is_object()) return;
    alpha_threshold = data.value("alphaThreshold", alpha_threshold);
}

Material* create_material(const std::string& type) {
    if(type == "tinted") return new TintedMaterial();
    if(type == "textured") return new TexturedMaterial();
    printf("Unknown material type \"%s\"\n", type.c_str());
    return nullptr;
}
