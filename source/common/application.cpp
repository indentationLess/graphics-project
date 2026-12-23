#include "application.hpp"

#include <stdio.h>
#include <fstream>
#include <system_error>

#include "deserialize-utils.hpp"

bool load_config(const std::string& path, nlohmann::json& config) {
    std::ifstream file(path);
    if(!file) {
        printf("Couldn't open %s\n", path.c_str());
        return false;
    }
    try {
        config = nlohmann::json::parse(file, nullptr, true, /*ignore_comments=*/true);
    } catch(const nlohmann::json::parse_error& error) {
        printf("%s is not valid JSON: %s\n", path.c_str(), error.what());
        return false;
    }
    return true;
}

void Application::change_state(const std::string& name) {
    auto it = states.find(name);
    if(it == states.end()) {
        printf("There is no state called \"%s\"\n", name.c_str());
        return;
    }
    next_state = it->second;
}

glm::ivec2 Application::get_framebuffer_size() const {
    glm::ivec2 size;
    glfwGetFramebufferSize(window, &size.x, &size.y);
    return size;
}

nlohmann::json Application::get_scene_config() const {
    // A copy that is an empty object when "scene" is missing: reading a missing key from it
    // (scene["assets"]) then gives null, which every deserialize function skips
    return config.value("scene", nlohmann::json::object());
}

void Application::reload() {
    nlohmann::json new_config;
    if(!load_config(config_path, new_config)) {
        printf("Keeping the current scene until the file is fixed\n");
        return;
    }
    config = new_config;
    if(config.contains("window") && config["window"].contains("title"))
        glfwSetWindowTitle(window, config["window"]["title"].get<std::string>().c_str());
    if(current_state) current_state->on_reload();
    printf("Reloaded %s\n", config_path.c_str());
}

bool Application::check_config_file(float delta_time) {
    // Looking at the file's time is cheap, but twice a second is plenty
    time_since_file_check += delta_time;
    if(time_since_file_check < 0.5f) return false;
    time_since_file_check = 0.0f;

    std::error_code error; // editors may briefly delete the file while saving: just try again later
    std::filesystem::file_time_type write_time = std::filesystem::last_write_time(config_path, error);
    if(error || write_time == config_write_time) return false;
    config_write_time = write_time;
    reload();
    return true;
}

int Application::run(const std::string& config_path, const std::string& first_state) {
    this->config_path = config_path;

    // Read the config before opening a window, so a broken file fails fast
    if(!load_config(config_path, config)) return 1;
    std::error_code error;
    config_write_time = std::filesystem::last_write_time(config_path, error);
    if(!config.contains("scene")) printf("%s has no \"scene\" block, so the scene will be empty\n", config_path.c_str());

    // Window settings: { "title": "...", "size": [width, height], "fullscreen": false }
    nlohmann::json window_config = config.value("window", nlohmann::json::object());
    std::string title = window_config.value("title", "SWGCG301");
    glm::ivec2 window_size = glm::ivec2(read_vec2(window_config, "size", glm::vec2(1280, 720)));
    bool fullscreen = window_config.value("fullscreen", false);

    //  Startup
    if(!glfwInit()) {
        printf("Failed to initialize GLFW\n");
        return 1;
    }

    // OpenGL 3.3, core profile, forward compatible
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

    // Fullscreen: use the main monitor at its current resolution
    GLFWmonitor* monitor = NULL;
    if(fullscreen) {
        monitor = glfwGetPrimaryMonitor();
        const GLFWvidmode* mode = glfwGetVideoMode(monitor);
        window_size = glm::ivec2(mode->width, mode->height);
    }
    window = glfwCreateWindow(window_size.x, window_size.y, title.c_str(), monitor, NULL);
    if(!window) {
        printf("Failed to create Window\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    if(!gladLoadGL(glfwGetProcAddress)) {
        printf("Failed to initialize GLAD\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    glfwSwapInterval(1); // vsync

    change_state(config.value("firstState", first_state));
    float last_frame_time = (float)glfwGetTime();

    //  game loop
    while(!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        keyboard.update(window);
        mouse.update(window);

        // Switch state if one was asked for last frame
        bool loaded_something = false;
        if(next_state) {
            if(current_state) current_state->on_destroy();
            current_state = next_state;
            next_state = nullptr;
            current_state->on_initialize();
            loaded_something = true;
        }

        // Keys every state shares
        if(keyboard.just_pressed(GLFW_KEY_ESCAPE) && !(current_state && current_state->on_escape())) glfwSetWindowShouldClose(window, GLFW_TRUE);
        if(keyboard.just_pressed(GLFW_KEY_F5)) {
            reload();
            loaded_something = true;
        }

        float time = (float)glfwGetTime();
        float delta_time = time - last_frame_time;
        last_frame_time = time;

        if(check_config_file(delta_time)) loaded_something = true;
        if(loaded_something) delta_time = 0.0f; // loading took a while: don't make everything jump

        if(current_state) current_state->on_draw(delta_time);
        glfwSwapBuffers(window);
    }

    //  Clean up: the state frees its scene while the OpenGL context still exists
    if(current_state) current_state->on_destroy();
    for(auto& [name, state] : states) delete state;
    states.clear();
    current_state = next_state = nullptr;

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
