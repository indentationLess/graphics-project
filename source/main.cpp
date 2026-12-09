// Phase 2, Step 5 checkpoint: Lab 8's island, fully described by the config file, including
// the camera (a Camera component on an entity), its free-fly controller and the island's spin
// (a Movement component). Nothing about the scene is hard-coded here anymore.
// Temporary: Step 6 moves the drawing into the forward renderer, Step 8 replaces this with the application.
//
// Usage: game [config.json]   (defaults to config/phase2-test.json)
// Controls: hold the LEFT mouse button to look around, WASD to move, Q/E up/down,
//           Shift to run, ESC quits.

#include <stdio.h>
#include <fstream>

// We must include GLAD before GLFW
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>

#include "common/asset-loader.hpp"
#include "common/components/camera.hpp"
#include "common/components/mesh-renderer.hpp"
#include "common/ecs/world.hpp"
#include "common/systems/free-camera-controller.hpp"
#include "common/systems/movement.hpp"

#define WINDOW_W 1280
#define WINDOW_H 720

int main(int argc, char** argv) {
    const char* config_path = argc > 1 ? argv[1] : CONFIG_DIR "phase2-test.json";

    // Read the JSON file before opening a window, so a broken file fails fast
    std::ifstream file(config_path);
    if(!file) {
        printf("Couldn't open %s\n", config_path);
        return 1;
    }
    nlohmann::json config = nlohmann::json::parse(file, nullptr, false);
    if(config.is_discarded()) {
        printf("%s is not valid JSON\n", config_path);
        return 1;
    }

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
    GLFWwindow* window = glfwCreateWindow(WINDOW_W, WINDOW_H, "SWGCG301 Phase 2 - Step 5", NULL, NULL);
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
    deserialize_all_assets(config["assets"]);
    World world;
    world.deserialize(config["world"]);
    printf("Loaded %zu entities\n", world.entities.size());

    // The first camera in the world is the one we look through
    CameraComponent* camera = nullptr;
    for(Entity* entity : world.entities) {
        camera = entity->get_component<CameraComponent>();
        if(camera) break;
    }
    if(!camera) printf("The world has no entity with a Camera component, so nothing can be drawn\n");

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
        glViewport(0, 0, framebuffer_w, framebuffer_h);

        // The masks also control glClear: the glass material leaves the depth mask off,
        // so without this the depth buffer would never be cleared again
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_TRUE);
        glClearColor(0.90f, 0.95f, 1.00f, 1.00f);
        glClearDepth(1.0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        if(!camera) {
            glfwSwapBuffers(window);
            continue;
        }
        // Camera matrix once per frame, the same VP for every object
        glm::mat4 VP = camera->get_view_projection_matrix(glm::vec2(framebuffer_w, framebuffer_h));

        // Lab 8's draw loop. Entities are drawn in file order, which puts the glass last;
        // the forward renderer (Step 6) will sort opaque/transparent itself.
        for(Entity* entity : world.entities) {
            MeshRendererComponent* renderer = entity->get_component<MeshRendererComponent>();
            if(!renderer || !renderer->mesh || !renderer->material) continue; // group nodes are not drawn

            renderer->material->setup();
            glm::mat4 M = entity->get_model_matrix();
            glm::mat4 MVP = VP * M;
            glUniformMatrix4fv(renderer->material->get_uniform_location("MVP"), 1, GL_FALSE, &MVP[0][0]);
            renderer->mesh->draw();
        }

        world.delete_marked_entities();
        glfwSwapBuffers(window);
    }

    //  Clean up: give the cursor back, then entities first (their components point to assets), then the assets
    camera_controller.exit();
    world.clear();
    clear_all_assets();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
