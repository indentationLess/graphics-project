#pragma once

#include "../asset-loader.hpp"
#include "../deserialize-utils.hpp"
#include "../ecs/component.hpp"

// Makes an entity drawable: which mesh to draw and which material to draw it with.
// Both are shared assets, found by name in the AssetLoaders.
// Scene file: { "type": "Mesh Renderer", "mesh": "cube", "material": "red", "uvScale": [3, 1] }
struct MeshRendererComponent : public Component {
    Mesh* mesh = nullptr;
    Material* material = nullptr;
    // How many times the textures repeat over the mesh. It is here and not in the material so
    // walls of different sizes can share one material. Only the lit shader uses it.
    glm::vec2 uv_scale = glm::vec2(1.0f);
    bool visible = true; // false = not drawn (a muzzle flash between shots)

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        if(data.contains("mesh")) mesh = AssetLoader<Mesh>::get(data["mesh"].get<std::string>());
        if(data.contains("material")) material = AssetLoader<Material>::get(data["material"].get<std::string>());
        uv_scale = read_vec2(data, "uvScale", uv_scale);
        visible = data.value("visible", visible);
    }
};
