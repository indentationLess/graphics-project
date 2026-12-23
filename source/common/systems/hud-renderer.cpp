#include "hud-renderer.hpp"

#include <cmath>

#include "../asset-loader.hpp"
#include "../deserialize-utils.hpp"

void HUDRenderer::initialize(const nlohmann::json& config) {
    if(!config.is_array() || config.empty()) return;
    canvas.create();
    for(const nlohmann::json& entry : config) {
        Element element;
        element.scale = entry.value("scale", 1.0f);
        element.color = read_vec4(entry, "color", element.color);
        element.anchor = read_vec2(entry, "anchor", element.anchor);
        element.position = read_vec2(entry, "position", element.position);
        element.show_if = entry.value("showIf", "");
        element.size = read_vec2(entry, "size", element.size);
        if(entry.contains("text")) {
            element.text = entry["text"].get<std::string>();
            element.font = AssetLoader<Font>::get(entry.value("font", "small"));
            if(!element.font) continue;
        } else if(entry.contains("texture")) {
            element.texture = AssetLoader<Texture2D>::get(entry["texture"].get<std::string>());
            if(!element.texture) continue;
            element.size = glm::vec2(element.texture->width, element.texture->height) * element.scale;
        }
        elements.push_back(element);
    }
}

// Replaces every {name} by its value
static std::string fill_in(const std::string& text, const GameValues& values) {
    std::string result;
    size_t position = 0;
    while(position < text.size()) {
        size_t start = text.find('{', position);
        size_t end = start == std::string::npos ? std::string::npos : text.find('}', start);
        if(end == std::string::npos) break; // no more names
        result += text.substr(position, start - position);
        std::string name = text.substr(start + 1, end - start - 1);
        // Rounded up, so somebody with half a health point left isn't shown as dead
        if(name == "message") result += values.message;
        else result += std::to_string((int)std::ceil(values.get(name)));
        position = end + 1;
    }
    return result + text.substr(position);
}

void HUDRenderer::render(const GameValues& values, glm::ivec2 framebuffer_size) {
    if(elements.empty()) return;
    canvas.begin(framebuffer_size, AssetLoader<Shader>::get("ui"));
    for(const Element& element : elements) {
        if(!element.show_if.empty() && values.get(element.show_if) == 0.0f) continue;
        std::string text;
        glm::vec2 size = element.size;
        if(element.font) {
            text = fill_in(element.text, values);
            size = glm::vec2(element.font->get_width(text), element.font->height) * element.scale;
        }
        glm::vec2 position = element.anchor * (canvas.size - size) + element.position;
        if(element.font) canvas.draw_text(element.font, text, position, element.scale, element.color);
        else if(element.texture) canvas.draw_image(element.texture, position, size, element.color);
        else canvas.draw_rectangle(position, size, element.color);
    }
}

void HUDRenderer::destroy() {
    canvas.destroy();
    elements.clear();
}
