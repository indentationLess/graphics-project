#include "asset-loader.hpp"

template<>
void AssetLoader<Material>::deserialize(const nlohmann::json& data) {
    if(!data.is_object()) return;
    for(auto& [name, entry] : data.items()) {
        std::string type = entry.value("type", "");
        Material* material = create_material(type);
        if(!material) {
            printf("Material \"%s\" was skipped\n", name.c_str());
            continue;
        }
        material->deserialize(entry);
        add(name, material);
    }
}

void deserialize_all_assets(const nlohmann::json& data) {
    if(!data.is_object()) return;
    if(data.contains("shaders")) AssetLoader<Shader>::deserialize(data["shaders"]);
    if(data.contains("textures")) AssetLoader<Texture2D>::deserialize(data["textures"]);
    if(data.contains("samplers")) AssetLoader<Sampler>::deserialize(data["samplers"]);
    if(data.contains("meshes")) AssetLoader<Mesh>::deserialize(data["meshes"]);
    if(data.contains("materials")) AssetLoader<Material>::deserialize(data["materials"]);
}

void clear_all_assets() {
    AssetLoader<Material>::clear();
    destroy_default_textures(); // the lit materials' fallbacks for missing maps
    AssetLoader<Shader>::clear();
    AssetLoader<Texture2D>::clear();
    AssetLoader<Sampler>::clear();
    AssetLoader<Mesh>::clear();
}
