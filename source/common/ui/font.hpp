#pragma once

#include <map>
#include <string>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "../texture/texture2d.hpp"

// One letter's place in the font's texture
struct Glyph {
    glm::vec4 uv = glm::vec4(0.0f); // left, bottom, right, top
    float width = 0.0f;             // in pixels
};

// A bitmap font: one texture with all the letters, and where each one is. Made by
// tools/import_freedoom.py from Doom's small font, which only has capitals, so text is always
// drawn in capitals. The letters are white: the color comes from the tint.
// Scene file (assets): "fonts": { "small": "freedoom/graphics/stcfn.json" }
struct Font {
    Texture2D texture;
    std::map<char, Glyph> glyphs;
    float height = 7.0f;      // of every letter, in pixels
    float space_width = 4.0f; // of a space, and of letters the font doesn't have

    // Defined in font.cpp
    void deserialize(const nlohmann::json& data);
    // The width of a line of text in pixels
    float get_width(const std::string& text) const;
    // Returns nullptr for a letter the font doesn't have
    const Glyph* get_glyph(char letter) const;

    void destroy() { texture.destroy(); }
};
