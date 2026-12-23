#include "font.hpp"

#include <ctype.h>
#include <stdio.h>

#include "../application.hpp"
#include "../deserialize-utils.hpp"

void Font::deserialize(const nlohmann::json& data) {
    if(!data.is_string()) {
        printf("A font entry must be the path of its .json file\n");
        return;
    }
    nlohmann::json file;
    if(!load_config(asset_path(data.get<std::string>()), file) || !file.contains("glyphs")) return;
    texture.deserialize(file["texture"]);
    height = file.value("height", height);
    space_width = file.value("spaceWidth", space_width);
    for(auto& [letter, entry] : file["glyphs"].items()) {
        Glyph glyph;
        glyph.uv = read_vec4(entry, "uv", glyph.uv);
        glyph.width = entry.value("width", glyph.width);
        glyphs[letter[0]] = glyph;
    }
}

const Glyph* Font::get_glyph(char letter) const {
    auto found = glyphs.find((char)toupper((unsigned char)letter));
    return found == glyphs.end() ? nullptr : &found->second;
}

float Font::get_width(const std::string& text) const {
    float width = 0.0f;
    for(char letter : text) {
        const Glyph* glyph = get_glyph(letter);
        width += glyph ? glyph->width : space_width;
    }
    return width;
}
