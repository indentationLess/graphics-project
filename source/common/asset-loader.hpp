#pragma once

#include <stdio.h>
#include <string>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "material/material.hpp"
#include "mesh/mesh.hpp"
#include "shader/shader.hpp"
#include "sprite/sprite-atlas.hpp"
#include "ui/font.hpp"
#include "texture/sampler.hpp"
#include "texture/texture2d.hpp"

// Frees one asset's GPU objects and its memory. Materials own no GPU objects
// (they only point to shared shaders/textures), so deleting them is enough.
inline void destroy_asset(Shader* shader) { shader->destroy(); delete shader; }
inline void destroy_asset(Mesh* mesh) { mesh->destroy(); delete mesh; }
inline void destroy_asset(Texture2D* texture) { texture->destroy(); delete texture; }
inline void destroy_asset(Sampler* sampler) { sampler->destroy(); delete sampler; }
inline void destroy_asset(Material* material) { delete material; }
inline void destroy_asset(SpriteAtlas* atlas) { delete atlas; }
inline void destroy_asset(Font* font) { font->destroy(); delete font; }

// Keeps every loaded asset of one type in a map from its name in the scene file to the asset.
// There is exactly one loader per type (all members are static), so any code can find a shared
// asset by name: AssetLoader<Mesh>::get("cube"), AssetLoader<Material>::get("glass")...
// Assets are created once when a scene is loaded and freed together by clear().
template<typename T>
struct AssetLoader {
    static inline std::unordered_map<std::string, T*> assets;

    // Creates one asset per entry of a scene-file object ({ "name": entry, ... }),
    // letting each asset read its own entry with T::deserialize.
    static void deserialize(const nlohmann::json& data) {
        if(!data.is_object()) return;
        for(auto& [name, entry] : data.items()) {
            T* asset = new T();
            asset->deserialize(entry);
            add(name, asset);
        }
    }

    // Stores an asset under a name. An asset that already had this name is freed.
    static void add(const std::string& name, T* asset) {
        auto found = assets.find(name);
        if(found != assets.end()) destroy_asset(found->second);
        assets[name] = asset;
    }

    // Finds an asset by name. Prints a message and returns nullptr if there is none.
    static T* get(const std::string& name) {
        auto found = assets.find(name);
        if(found == assets.end()) {
            printf("Asset \"%s\" was not found\n", name.c_str());
            return nullptr;
        }
        return found->second;
    }

    // Frees every asset of this type
    static void clear() {
        for(auto& [name, asset] : assets) destroy_asset(asset);
        assets.clear();
    }
};

// Materials come in several types, so the "type" of each entry picks the class first.
template<>
void AssetLoader<Material>::deserialize(const nlohmann::json& data);

// Loads a scene file's whole "assets" block:
// { "shaders": {...}, "textures": {...}, "samplers": {...}, "meshes": {...},
//   "sprites": {...}, "fonts": {...}, "materials": {...} }
// Materials are loaded last because they find their shader/texture/sampler by name.
// "include": ["freedoom/materials.json"] first reads more assets blocks from files in the assets
// folder. What the scene file itself says wins over them, down to single settings of a material.
void deserialize_all_assets(const nlohmann::json& data);

// Frees every loaded asset. Materials go first since they point to the other assets.
void clear_all_assets();
