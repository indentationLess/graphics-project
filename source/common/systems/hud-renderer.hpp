#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "../game-values.hpp"
#include "../ui/canvas.hpp"

// Draws the scene's "hud" over the finished picture: health, ammo, the crosshair, messages...
// It is a list of elements, drawn in order. An element is a picture (it has a "texture"), a line of
// text (it has a "text") or a plain rectangle (it has a "size").
//
// Scene file: "hud": [
//   { "size": [7, 1], "color": [1, 1, 1, 0.8], "anchor": [0.5, 0.5] },
//   { "text": "{player.health}%", "font": "digits", "color": [1, 0.2, 0.1, 1], "anchor": [0, 1], "position": [8, -8] },
//   { "texture": "stkeys2", "scale": 2, "anchor": [1, 1], "position": [-8, -30], "showIf": "player.key.red" } ]
//
// anchor: the point of the screen it hangs on, [0, 0] = top-left, [1, 1] = bottom-right. The same point
//   of the element is put there, so it stays inside the screen at any window shape.
// position: moves it from there, in canvas units (the screen is 180 high; Y points down).
// {name} in a text is replaced by that game value, and {message} by the current message.
// showIf: only draw it while this game value isn't 0.
struct HUDRenderer {
    // Call once, after the assets are loaded
    void initialize(const nlohmann::json& config);
    // Call after the world has been drawn
    void render(const GameValues& values, glm::ivec2 framebuffer_size);
    void destroy();

private:
    struct Element {
        const Texture2D* texture = nullptr;
        const Font* font = nullptr;
        std::string text;
        glm::vec2 size = glm::vec2(0.0f); // of a picture or rectangle, in canvas units
        float scale = 1.0f;
        glm::vec4 color = glm::vec4(1.0f);
        glm::vec2 anchor = glm::vec2(0.0f);
        glm::vec2 position = glm::vec2(0.0f);
        std::string show_if;
    };
    std::vector<Element> elements;
    Canvas canvas;
};
