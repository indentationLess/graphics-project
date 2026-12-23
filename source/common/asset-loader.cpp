#include "asset-loader.hpp"

#include "application.hpp"
#include "deserialize-utils.hpp"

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

// The scene's assets block merged on top of the files it includes
static nlohmann::json add_included_assets(const nlohmann::json& scene_data) {
    nlohmann::json data = nlohmann::json::object();
    for(const nlohmann::json& file : scene_data["include"]) {
        nlohmann::json included;
        if(load_config(asset_path(file.get<std::string>()), included))
            data.merge_patch(included); // objects are merged key by key, anything else is replaced
    }
    data.merge_patch(scene_data);
    return data;
}

void deserialize_all_assets(const nlohmann::json& scene_data) {
    if(!scene_data.is_object()) return;
    nlohmann::json data = scene_data.contains("include") ? add_included_assets(scene_data) : scene_data;
    if(data.contains("shaders")) AssetLoader<Shader>::deserialize(data["shaders"]);
    if(data.contains("textures")) AssetLoader<Texture2D>::deserialize(data["textures"]);
    if(data.contains("samplers")) AssetLoader<Sampler>::deserialize(data["samplers"]);
    if(data.contains("meshes")) AssetLoader<Mesh>::deserialize(data["meshes"]);
    if(data.contains("sprites")) AssetLoader<SpriteAtlas>::deserialize(data["sprites"]);
    if(data.contains("fonts")) AssetLoader<Font>::deserialize(data["fonts"]);
    if(data.contains("materials")) AssetLoader<Material>::deserialize(data["materials"]);
}

void clear_all_assets() {
    AssetLoader<Material>::clear();
    destroy_default_textures(); // the lit materials' fallbacks for missing maps
    AssetLoader<Shader>::clear();
    AssetLoader<Texture2D>::clear();
    AssetLoader<Sampler>::clear();
    AssetLoader<Mesh>::clear();
    AssetLoader<SpriteAtlas>::clear();
    AssetLoader<Font>::clear();
}
