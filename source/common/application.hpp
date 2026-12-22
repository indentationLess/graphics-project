#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "input/keyboard.hpp"
#include "input/mouse.hpp"

struct Application;

// One screen of the game (play, menu, game over...). The application runs exactly one state
// at a time and calls these at the right moments:
//   on_initialize(): when the state starts (load its scene, set up its systems)
//   on_draw(dt):     every frame, with the seconds since the last frame (update + render)
//   on_destroy():    when the state ends (free everything on_initialize created)
//   on_reload():     when the config file changes or F5 is pressed (default: destroy + initialize)
//   on_escape():     when ESC is pressed; return true if the state did something with it (default: quit)
struct State {
    Application* application = nullptr;
    std::string name; // the one it was registered under

    virtual void on_initialize() {}
    virtual void on_draw(float /*delta_time*/) {}
    virtual void on_destroy() {}
    virtual void on_reload() {
        on_destroy();
        on_initialize();
    }

    virtual bool on_escape() { return false; }

    virtual ~State() {}
};

// Owns the window, the config file, the keyboard, the mouse and the game loop, and switches between states.
//
//   Application application;
//   application.register_state<PlayState>("play");
//   return application.run("config/level.json", "play");
//
// Keys handled here for every state: ESC quits (unless the state uses it), F5 reloads the config file.
// The config file is also checked twice a second and reloaded automatically when it is saved.
struct Application {
    GLFWwindow* window = nullptr;
    std::string config_path;
    nlohmann::json config; // the whole config file: "window", "firstState", "screens" and "scene"
    Keyboard keyboard;
    Mouse mouse;

    // Every state the game can switch to, by name (owned)
    std::unordered_map<std::string, State*> states;
    State* current_state = nullptr;
    State* next_state = nullptr; // set by change_state, applied at the start of the next frame

    // Creates a state of type T under a name, so change_state(name) can switch to it
    template<typename T>
    void register_state(const std::string& name) {
        T* state = new T();
        state->application = this;
        state->name = name;
        states[name] = state;
    }

    // Asks to switch state. The switch happens at the start of the next frame, so the current
    // state can call this from its own on_draw without destroying itself halfway through.
    void change_state(const std::string& name);

    // Opens the window described by the config file, starts its "firstState" (or `first_state` if the
    // file doesn't say), runs the game loop
    // until the window closes, then cleans up. Returns the program's exit code.
    int run(const std::string& config_path, const std::string& first_state);

    // The window's size in pixels (0 x 0 while minimized)
    glm::ivec2 get_framebuffer_size() const;

    // The config's "scene" object (an empty object if the file has none)
    nlohmann::json get_scene_config() const;

private:
    std::filesystem::file_time_type config_write_time; // when the config file was last saved
    float time_since_file_check = 0.0f;

    // Re-reads the config file and reloads the current state. On a syntax error it prints
    // the error and keeps the current scene running.
    void reload();
    // Reloads if the config file was saved since it was last read; true if it reloaded
    bool check_config_file(float delta_time);
};

// Reads a JSON file into `config`; // and /* */ comments are allowed.
// On a syntax error it prints where it is (line and column) and returns false.
bool load_config(const std::string& path, nlohmann::json& config);
