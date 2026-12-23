#include "menu-state.hpp"

#include <algorithm>

#include "../common/asset-loader.hpp"
#include "../common/deserialize-utils.hpp"

static const float OPTION_SCALE = 2.0f;
static const float OPTION_SPACING = 20.0f; // canvas units from one option to the next

void MenuState::on_initialize() {
    nlohmann::json screens = application->config.value("screens", nlohmann::json::object());
    deserialize_all_assets(screens["assets"]);
    canvas.create();

    nlohmann::json data = screens.value(name, nlohmann::json::object());
    if(data.empty()) printf("The config has no screen called \"%s\"\n", name.c_str());
    if(data.contains("background")) background = AssetLoader<Texture2D>::get(data["background"].get<std::string>());
    if(data.contains("cursor")) cursor = AssetLoader<Texture2D>::get(data["cursor"].get<std::string>());
    background_tint = read_vec4(data, "backgroundTint", glm::vec4(1.0f));
    for(const nlohmann::json& entry : data["texts"]) {
        Text text;
        text.text = entry.value("text", "");
        text.position = read_vec2(entry, "position", text.position);
        text.scale = entry.value("scale", text.scale);
        text.color = read_vec4(entry, "color", text.color);
        texts.push_back(text);
    }
    for(const nlohmann::json& entry : data["options"])
        options.push_back({entry.value("text", ""), entry.value("action", "")});
    options_position = read_vec2(data, "optionsPosition", glm::vec2(0.0f, 100.0f));
    escape_action = data.value("escape", "quit");
    selected = 0;
    click_started = false;
}

void MenuState::on_draw(float) {
    glm::ivec2 size = application->get_framebuffer_size();
    if(size.x <= 0 || size.y <= 0) return; // minimized
    draw(size);
    choose_option(); // after drawing, which finds out the canvas's size
}

void MenuState::choose_option() {
    if(options.empty()) return;
    const Keyboard& keyboard = application->keyboard;
    const Mouse& mouse = application->mouse;
    int count = (int)options.size();
    if(keyboard.just_pressed(GLFW_KEY_DOWN) || keyboard.just_pressed(GLFW_KEY_S)) selected = (selected + 1) % count;
    if(keyboard.just_pressed(GLFW_KEY_UP) || keyboard.just_pressed(GLFW_KEY_W)) selected = (selected + count - 1) % count;

    // The mouse only selects while it moves, so a resting mouse doesn't fight the keyboard
    int hovered = get_option_under_mouse();
    if(hovered >= 0 && mouse.delta != glm::vec2(0.0f)) selected = hovered;

    // A click picks when the button comes up: if it still was down, the game would start with a shot
    if(mouse.just_pressed(GLFW_MOUSE_BUTTON_LEFT)) click_started = true;
    if(mouse.just_released(GLFW_MOUSE_BUTTON_LEFT)) {
        if(click_started && hovered >= 0) run_action(options[hovered].action);
        click_started = false;
    }
    if(keyboard.just_pressed(GLFW_KEY_ENTER) || keyboard.just_pressed(GLFW_KEY_KP_ENTER) || keyboard.just_pressed(GLFW_KEY_SPACE))
        run_action(options[selected].action);
}

int MenuState::get_option_under_mouse() const {
    // From window coordinates to canvas units
    glm::ivec2 window_size;
    glfwGetWindowSize(application->window, &window_size.x, &window_size.y);
    if(window_size.x <= 0 || window_size.y <= 0) return -1;
    glm::vec2 position = glm::vec2(application->mouse.position) / glm::vec2(window_size) * canvas.size;

    const Font* font = AssetLoader<Font>::get("small");
    if(!font) return -1;
    for(int i = 0; i < (int)options.size(); i++) {
        float half_width = font->get_width(options[i].text) * OPTION_SCALE * 0.5f;
        float x = canvas.size.x * 0.5f + options_position.x, y = options_position.y + i * OPTION_SPACING;
        if(std::abs(position.x - x) <= half_width && position.y >= y && position.y <= y + font->height * OPTION_SCALE) return i;
    }
    return -1;
}

void MenuState::run_action(const std::string& action) {
    if(action == "quit") glfwSetWindowShouldClose(application->window, GLFW_TRUE);
    else application->change_state(action);
}

bool MenuState::on_escape() {
    run_action(escape_action);
    return true;
}

void MenuState::draw(glm::ivec2 framebuffer_size) {
    glViewport(0, 0, framebuffer_size.x, framebuffer_size.y);
    canvas.begin(framebuffer_size, AssetLoader<Shader>::get("ui"));
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT); // after begin, which makes sure all colors may be written
    glm::vec2 middle = canvas.size * 0.5f;

    // The background covers the whole screen without being stretched: what doesn't fit is cut off
    if(background && background->width > 0 && background->height > 0) {
        glm::vec2 image_size = glm::vec2(background->width, background->height);
        image_size *= std::max(canvas.size.x / image_size.x, canvas.size.y / image_size.y);
        canvas.draw_image(background, middle - image_size * 0.5f, image_size, background_tint);
    }

    const Font* font = AssetLoader<Font>::get("small");
    for(const Text& text : texts)
        canvas.draw_text(font, text.text, glm::vec2(middle.x + text.position.x, text.position.y), text.scale, text.color, Canvas::Align::CENTER);

    for(int i = 0; i < (int)options.size(); i++) {
        glm::vec2 position = glm::vec2(middle.x + options_position.x, options_position.y + i * OPTION_SPACING);
        glm::vec4 color = i == selected ? glm::vec4(1.0f, 0.25f, 0.15f, 1.0f) : glm::vec4(0.75f, 0.75f, 0.75f, 1.0f);
        canvas.draw_text(font, options[i].text, position, OPTION_SCALE, color, Canvas::Align::CENTER);
        if(i != selected || !cursor || !font) continue;
        glm::vec2 cursor_size = glm::vec2(cursor->width, cursor->height);
        float left = position.x - font->get_width(options[i].text) * OPTION_SCALE * 0.5f;
        canvas.draw_image(cursor, glm::vec2(left - cursor_size.x - 6.0f, position.y + (font->height * OPTION_SCALE - cursor_size.y) * 0.5f), cursor_size);
    }
}

void MenuState::on_destroy() {
    canvas.destroy();
    background = cursor = nullptr;
    texts.clear();
    options.clear();
    clear_all_assets();
}
