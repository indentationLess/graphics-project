#include "material.hpp"

#include <stdio.h>

#include "../asset-loader.hpp"
#include "../deserialize-utils.hpp"

// Base material keys:
// { "shader": "name", "pipelineState": { ... see PipelineState::deserialize ... }, "transparent": false }
// The shader is found by name in AssetLoader<Shader>, so shaders must be loaded first.
void Material::deserialize(const nlohmann::json& data) {
    if(!data.is_object()) return;
    if(data.contains("shader")) shader = AssetLoader<Shader>::get(data["shader"].get<std::string>());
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
    if(data.contains("texture")) texture = AssetLoader<Texture2D>::get(data["texture"].get<std::string>());
    if(data.contains("sampler")) sampler = AssetLoader<Sampler>::get(data["sampler"].get<std::string>());
    alpha_threshold = data.value("alphaThreshold", alpha_threshold);
}

// The 1x1 textures used for missing lit-material maps. Created the first time a lit material
// is drawn (the OpenGL context exists by then), freed by destroy_default_textures().
static Texture2D default_white, default_black, default_gray;

static Texture2D create_single_color_texture(uint8_t r, uint8_t g, uint8_t b) {
    uint8_t pixel[4] = {r, g, b, 255};
    Texture2D texture;
    // 1x1 is already the smallest mipmap level, so the texture works with any MIN_FILTER
    texture.create(1, 1, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    return texture;
}

static void create_default_textures() {
    if(default_white.texture) return; // already created
    default_white = create_single_color_texture(255, 255, 255);
    default_black = create_single_color_texture(0, 0, 0);
    default_gray = create_single_color_texture(128, 128, 128);
}

void destroy_default_textures() {
    default_white.destroy();
    default_black.destroy();
    default_gray.destroy();
}

// Binds one map to a texture unit and points the shader's sampler2D uniform at that unit.
// A missing texture is replaced by `fallback`; a missing sampler uses the texture's own parameters.
static void bind_texture_map(const LitMaterial& material, const TextureMap& map, GLuint unit,
                             const char* uniform_name, const Texture2D& fallback) {
    glActiveTexture(GL_TEXTURE0 + unit);
    if(map.texture) map.texture->bind();
    else fallback.bind();
    if(map.sampler) map.sampler->bind(unit);
    else glBindSampler(unit, 0);
    glUniform1i(material.get_uniform_location(uniform_name), unit);
}

void LitMaterial::setup() const {
    TintedMaterial::setup(); // pipeline state, shader and tint
    if(!shader) return;

    create_default_textures();
    bind_texture_map(*this, albedo, 0, "material.albedo", default_white);
    bind_texture_map(*this, specular, 1, "material.specular", default_white);
    bind_texture_map(*this, roughness, 2, "material.roughness", default_gray);
    bind_texture_map(*this, ambient_occlusion, 3, "material.ambient_occlusion", default_white);
    bind_texture_map(*this, emissive, 4, "material.emissive", default_black);
    glUniform1f(get_uniform_location("alpha_threshold"), alpha_threshold);
}

// Reads one map: either "key": "texture name" or "key": { "texture": "name", "sampler": "name" }.
// Every map starts with the material's shared sampler; the object form can replace it.
static void read_texture_map(const nlohmann::json& data, const char* key, TextureMap& map, Sampler* shared_sampler) {
    if(shared_sampler) map.sampler = shared_sampler;
    if(!data.contains(key)) return;
    const nlohmann::json& entry = data[key];
    if(entry.is_string()) {
        map.texture = AssetLoader<Texture2D>::get(entry.get<std::string>());
    } else if(entry.is_object()) {
        if(entry.contains("texture")) map.texture = AssetLoader<Texture2D>::get(entry["texture"].get<std::string>());
        if(entry.contains("sampler")) map.sampler = AssetLoader<Sampler>::get(entry["sampler"].get<std::string>());
    } else {
        printf("Map \"%s\" must be a texture name or { \"texture\", \"sampler\" }\n", key);
    }
}

void LitMaterial::deserialize(const nlohmann::json& data) {
    TintedMaterial::deserialize(data);
    if(!data.is_object()) return;
    Sampler* shared_sampler = nullptr;
    if(data.contains("sampler")) shared_sampler = AssetLoader<Sampler>::get(data["sampler"].get<std::string>());
    read_texture_map(data, "albedo", albedo, shared_sampler);
    read_texture_map(data, "specular", specular, shared_sampler);
    read_texture_map(data, "roughness", roughness, shared_sampler);
    read_texture_map(data, "ambientOcclusion", ambient_occlusion, shared_sampler);
    read_texture_map(data, "emissive", emissive, shared_sampler);
    alpha_threshold = data.value("alphaThreshold", alpha_threshold);
}

Material* create_material(const std::string& type) {
    if(type == "tinted") return new TintedMaterial();
    if(type == "textured") return new TexturedMaterial();
    if(type == "lit") return new LitMaterial();
    printf("Unknown material type \"%s\"\n", type.c_str());
    return nullptr;
}
