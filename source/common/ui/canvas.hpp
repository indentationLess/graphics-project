#pragma once

#include <string>

#include <glm/glm.hpp>

#include "../mesh/mesh.hpp"
#include "../shader/shader.hpp"
#include "../texture/sampler.hpp"
#include "../texture/texture2d.hpp"
#include "font.hpp"

// Draws flat pictures and text on top of everything, for menus and the HUD.
// Positions and sizes are in canvas units: the screen is always HEIGHT units high, whatever the
// window's size, and (0, 0) is the top-left corner with Y growing down. One unit is one pixel of
// Doom's pictures; 180 fits a whole number of times into 720, 1080 and 1440, so they stay sharp.
//
//   canvas.create();                                  once
//   canvas.begin(framebuffer_size, shader);           every frame, before drawing
//   canvas.draw_image(texture, position, size);
//   canvas.destroy();                                 at the end
struct Canvas {
    static constexpr float HEIGHT = 180.0f;
    enum class Align { LEFT, CENTER, RIGHT };

    glm::vec2 size = glm::vec2(320.0f, HEIGHT); // of the whole screen, in canvas units

    void create();
    void destroy();

    // Prepares OpenGL for drawing over what is already in the framebuffer.
    // The shader is the scene file's "ui" shader (shaders/ui.vert + shaders/textured.frag).
    void begin(glm::ivec2 framebuffer_size, const Shader* shader);

    // uv = the part of the texture to show: left, bottom, right, top
    void draw_image(const Texture2D* texture, glm::vec2 position, glm::vec2 image_size,
                    glm::vec4 tint = glm::vec4(1.0f), glm::vec4 uv = glm::vec4(0.0f, 0.0f, 1.0f, 1.0f)) const;

    // A plain rectangle
    void draw_rectangle(glm::vec2 position, glm::vec2 rectangle_size, glm::vec4 color) const {
        draw_image(&white, position, rectangle_size, color);
    }

    // One line of text with a dark shadow, so it can be read on any background.
    // position.x is its left edge, middle or right edge, depending on `align`; position.y its top.
    void draw_text(const Font* font, const std::string& text, glm::vec2 position, float scale = 1.0f,
                   glm::vec4 color = glm::vec4(1.0f), Align align = Align::LEFT) const;

private:
    Mesh square; // from (0, 0) to (1, 1), stretched over every picture and letter
    Texture2D white; // one white pixel, for plain rectangles
    Sampler sampler;
    const Shader* shader = nullptr;
};
