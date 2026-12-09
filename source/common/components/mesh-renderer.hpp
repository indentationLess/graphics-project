#pragma once

#include "../asset-loader.hpp"
#include "../ecs/component.hpp"

// Makes an entity drawable: which mesh to draw and which material to draw it with.
// Both are shared assets, found by name in the AssetLoaders.
// Scene file: { "type": "Mesh Renderer", "mesh": "cube", "material": "red" }
struct MeshRendererComponent : public Component {
    Mesh* mesh = nullptr;
    Material* material = nullptr;

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        if(data.contains("mesh")) mesh = AssetLoader<Mesh>::get(data["mesh"].get<std::string>());
        if(data.contains("material")) material = AssetLoader<Material>::get(data["material"].get<std::string>());
    }
};
