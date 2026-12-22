#pragma once

#include <map>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

// One picture inside a sprite atlas
struct SpriteView {
    glm::vec2 uv_min, uv_max; // its rectangle in the atlas (v = 0 at the bottom)
    glm::vec2 size;           // in pixels
    glm::vec2 origin;         // the pixel that sits on the entity's origin, from the picture's bottom-left corner
};

// Where every picture of an animated sprite is in its atlas texture. A frame is named by a letter
// ('A', 'B'...) and has 8 views, one for every 45 degrees around the character, or just one that is
// used from everywhere. Made by tools/import_freedoom.py; holds no GPU objects.
// Scene file (assets): "sprites": { "poss": "freedoom/sprites/poss.json" }
struct SpriteAtlas {
    std::map<char, std::vector<SpriteView>> frames;

    // Defined in sprite-atlas.cpp
    void deserialize(const nlohmann::json& data);

    // The picture of a frame from a direction: 0 = from the front, then counter-clockwise around the
    // character as seen from above, so 2 = from its left side and 4 = from behind.
    // Returns nullptr if there is no such frame.
    const SpriteView* get_view(char frame, int direction) const {
        auto found = frames.find(frame);
        if(found == frames.end() || found->second.empty()) return nullptr;
        return &found->second[direction % found->second.size()];
    }
};
