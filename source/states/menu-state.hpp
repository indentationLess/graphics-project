#pragma once

#include <string>
#include <vector>

#include "../common/application.hpp"
#include "../common/ui/canvas.hpp"

// A full-screen page with a background, some text and a list of options: the main menu, and the
// win and game-over screens. They only differ in their data: a state registered as "menu" shows the
// config's "screens" -> "menu". The "assets" there are shared by all the screens.
// The arrow keys or W/S choose an option and Enter, Space or a click picks it.
//
// Config: "screens": {
//   "assets": { "shaders": { "ui": ... }, "textures": {...}, "fonts": { "small": ... } },
//   "menu": {
//     "background": "bossback", "backgroundTint": [0.5, 0.5, 0.5, 1],
//     "texts": [ { "text": "Hello", "position": [0, 40], "scale": 2, "color": [1, 1, 1, 1] } ],
//     "cursor": "m_skull1",
//     "optionsPosition": [0, 100],
//     "options": [ { "text": "Start", "action": "play" }, { "text": "Quit", "action": "quit" } ],
//     "escape": "quit" } }
// Positions are in canvas units: X from the middle of the screen (the text is centered on it), Y from
// the top. An action is the name of the state to switch to, or "quit".
struct MenuState : public State {
    void on_initialize() override;
    void on_draw(float delta_time) override;
    void on_destroy() override;
    bool on_escape() override;

private:
    struct Text {
        std::string text;
        glm::vec2 position = glm::vec2(0.0f);
        float scale = 1.0f;
        glm::vec4 color = glm::vec4(1.0f);
    };
    struct Option {
        std::string text;
        std::string action;
    };

    Canvas canvas;
    const Texture2D* background = nullptr;
    glm::vec4 background_tint = glm::vec4(1.0f);
    const Texture2D* cursor = nullptr; // drawn left of the selected option
    std::vector<Text> texts;
    std::vector<Option> options;
    glm::vec2 options_position = glm::vec2(0.0f, 100.0f);
    std::string escape_action;

    int selected = 0;
    // The mouse button went down on this screen. Without it, letting go of the trigger after dying
    // would pick an option.
    bool click_started = false;

    void choose_option();              // moves the selection and picks, from the keyboard and mouse
    int get_option_under_mouse() const; // -1 = none
    void run_action(const std::string& action);
    void draw(glm::ivec2 framebuffer_size);
};
