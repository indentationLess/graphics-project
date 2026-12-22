#include "sprite-atlas.hpp"

#include <stdio.h>
#include <string>
#include <utility>

#include "../application.hpp"
#include "../deserialize-utils.hpp"

void SpriteAtlas::deserialize(const nlohmann::json& data) {
    if(!data.is_string()) {
        printf("A sprite entry must be the path of its .json file\n");
        return;
    }
    nlohmann::json file;
    if(!load_config(asset_path(data.get<std::string>()), file) || !file.contains("frames")) return;
    for(auto& [name, views] : file["frames"].items()) {
        for(const nlohmann::json& entry : views) {
            glm::vec4 uv = read_vec4(entry, "uv", glm::vec4(0.0f)); // left, bottom, right, top
            glm::vec2 offset = read_vec2(entry, "offset", glm::vec2(0.0f)); // from the top-left corner
            SpriteView view;
            view.uv_min = glm::vec2(uv.x, uv.y);
            view.uv_max = glm::vec2(uv.z, uv.w);
            view.size = read_vec2(entry, "size", glm::vec2(0.0f));
            view.origin = glm::vec2(offset.x, view.size.y - offset.y);
            if(entry.value("mirror", false)) {
                // Flipped left-right: read the picture from right to left. Its origin flips too.
                std::swap(view.uv_min.x, view.uv_max.x);
                view.origin.x = view.size.x - view.origin.x;
            }
            frames[name[0]].push_back(view);
        }
    }
}
