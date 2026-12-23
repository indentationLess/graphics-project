#include "canvas.hpp"

#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "../material/pipeline-state.hpp"

void Canvas::create() {
    std::vector<Vertex> vertices(4);
    const glm::vec2 corners[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for(int i = 0; i < 4; i++) {
        vertices[i].position = glm::vec3(corners[i], 0.0f);
        vertices[i].color = {255, 255, 255, 255};
        vertices[i].tex_coord = corners[i];
        vertices[i].normal = glm::vec3(0.0f, 0.0f, 1.0f);
    }
    square.create(vertices, {0, 1, 2, 2, 3, 0});

    const unsigned char pixel[4] = {255, 255, 255, 255};
    white.create(1, 1, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, pixel);

    // Sharp pixels, and no wrapping, or the opposite edge would bleed in
    sampler.create();
    sampler.set(GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    sampler.set(GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    sampler.set(GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    sampler.set(GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

void Canvas::destroy() {
    square.destroy();
    white.destroy();
    sampler.destroy();
    shader = nullptr;
}

void Canvas::begin(glm::ivec2 framebuffer_size, const Shader* shader) {
    this->shader = shader;
    size = glm::vec2(HEIGHT * framebuffer_size.x / framebuffer_size.y, HEIGHT);
    if(!shader) return;

    // No depth test: later pictures cover earlier ones. No culling: Y points down, which turns
    // the square's front face away.
    PipelineState pipeline_state;
    pipeline_state.blending.enabled = true;
    pipeline_state.setup();

    glUseProgram(shader->program);
    glm::mat4 projection = glm::ortho(0.0f, size.x, size.y, 0.0f);
    glUniformMatrix4fv(shader->get_uniform_location("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniform1f(shader->get_uniform_location("alpha_threshold"), 0.0f);
    glUniform1i(shader->get_uniform_location("tex"), 0);
    glActiveTexture(GL_TEXTURE0);
    sampler.bind(0);
}

void Canvas::draw_image(const Texture2D* texture, glm::vec2 position, glm::vec2 image_size, glm::vec4 tint, glm::vec4 uv) const {
    if(!shader || !texture) return;
    texture->bind();
    glUniform4f(shader->get_uniform_location("rectangle"), position.x, position.y, position.x + image_size.x, position.y + image_size.y);
    glUniform4fv(shader->get_uniform_location("uv_rectangle"), 1, &uv[0]);
    glUniform4fv(shader->get_uniform_location("tint"), 1, &tint[0]);
    square.draw();
}

void Canvas::draw_text(const Font* font, const std::string& text, glm::vec2 position, float scale, glm::vec4 color, Align align) const {
    if(!font) return;
    if(align == Align::CENTER) position.x -= font->get_width(text) * scale * 0.5f;
    if(align == Align::RIGHT) position.x -= font->get_width(text) * scale;

    for(char letter : text) {
        const Glyph* glyph = font->get_glyph(letter);
        if(!glyph) {
            position.x += font->space_width * scale;
            continue;
        }
        glm::vec2 letter_size = glm::vec2(glyph->width, font->height) * scale;
        draw_image(&font->texture, position + scale, letter_size, glm::vec4(0.0f, 0.0f, 0.0f, color.a), glyph->uv);
        draw_image(&font->texture, position, letter_size, color, glyph->uv);
        position.x += letter_size.x;
    }
}
