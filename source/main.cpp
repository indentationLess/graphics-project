// Phase 2, Step 7 checkpoint: everything comes from the config file (see docs/SCENE_FORMAT.md):
// the window ("window") and the scene ("scene": renderer settings, assets and the world).
// Temporary: Step 8 moves this into the Application and its states.
//
// Usage: game [config.json]   (defaults to config/phase2-test.json)
// Controls: hold the LEFT mouse button to look around, WASD to move, Q/E up/down,
//           Shift to run, ESC quits.

#include <stdio.h>
#include <fstream>
#include <string>

// We must include GLAD before GLFW
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "common/asset-loader.hpp"
#include "common/deserialize-utils.hpp"
#include "common/ecs/world.hpp"
#include "common/systems/forward-renderer.hpp"
#include "common/systems/free-camera-controller.hpp"
#include "common/systems/movement.hpp"

// Reads a config file into `config`. // and /* */ comments are allowed.
// On a syntax error it prints where the error is (line and column) and returns false.
bool load_config(const char* path, nlohmann::json& config) {
    std::ifstream file(path);
    if(!file) {
        printf("Couldn't open %s\n", path);
        return false;
    }
    try {
        config = nlohmann::json::parse(file, nullptr, true, /*ignore_comments=*/true);
    } catch(const nlohmann::json::parse_error& error) {
        printf("%s is not valid JSON: %s\n", path, error.what());
        return false;
    }
    return true;
}

int main(int argc, char** argv) {
    const char* config_path = argc > 1 ? argv[1] : CONFIG_DIR "phase2-test.json";

    // Read the config before opening a window, so a broken file fails fast
    nlohmann::json config;
    if(!load_config(config_path, config)) return 1;

    // Window settings: { "title": "...", "size": [width, height], "fullscreen": false }
    nlohmann::json window_config = config.value("window", nlohmann::json::object());
    std::string title = window_config.value("title", "SWGCG301");
    glm::ivec2 window_size = glm::ivec2(read_vec2(window_config, "size", glm::vec2(1280, 720)));
    bool fullscreen = window_config.value("fullscreen", false);
    if(!config.contains("scene")) printf("%s has no \"scene\" block, so the scene will be empty\n", config_path);
    // A copy that is an empty object when "scene" is missing: reading a missing key from it
    // (scene["assets"]) then gives null, which every deserialize function skips
    nlohmann::json scene = config.value("scene", nlohmann::json::object());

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
    GLFWwindow* window = glfwCreateWindow(window_size.x, window_size.y, title.c_str(), monitor, NULL);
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

    // Assets first: the components look their mesh/material up by name while being deserialized
    deserialize_all_assets(scene["assets"]);
    World world;
    world.deserialize(scene["world"]);
    printf("Loaded %zu entities\n", world.entities.size());

    ForwardRenderer renderer;
    renderer.initialize(scene["renderer"]);

    FreeCameraControllerSystem camera_controller;
    camera_controller.setup(window); // once
    MovementSystem movement_system;

    float last_frame_time = (float)glfwGetTime();

    //  game loop
    while(!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        if(glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        float time = (float)glfwGetTime();
        float delta_time = time - last_frame_time;
        last_frame_time = time;

        // Systems: move the camera, then everything with a Movement component
        camera_controller.update(&world, delta_time);
        movement_system.update(&world, delta_time);

        int framebuffer_w, framebuffer_h;
        glfwGetFramebufferSize(window, &framebuffer_w, &framebuffer_h);
        if(framebuffer_w == 0 || framebuffer_h == 0) continue; // minimized: nothing to draw into

        renderer.render(&world, glm::ivec2(framebuffer_w, framebuffer_h));

        world.delete_marked_entities();
        glfwSwapBuffers(window);
    }

    //  Clean up: give the cursor back, then entities first (their components point to assets), then the assets
    camera_controller.exit();
    renderer.destroy();
    world.clear();
    clear_all_assets();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
