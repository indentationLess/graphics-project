// Phase 2, Step 4 checkpoint: the whole scene (assets AND entities with their scene graph)
// comes from the config file. This is Lab 8's island, built from JSON instead of C++.
// Still hard-coded here: the camera (Step 5 adds a camera component and controller)
// and the island/water animation (Step 5 adds a movement component).
// Temporary: Step 8 replaces this with the application.
//
// Usage: game [config.json]   (defaults to config/phase2-test.json)
// Controls: ESC quits.

#include <stdio.h>
#include <fstream>

// We must include GLAD before GLFW
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>

#include "common/asset-loader.hpp"
#include "common/components/mesh-renderer.hpp"
#include "common/ecs/world.hpp"

#define WINDOW_W 1280
#define WINDOW_H 720

// Finds an entity by name (null if there is none). Only used for the temporary animation below.
Entity* find_entity(World& world, const char* name) {
    for(Entity* entity : world.entities)
        if(entity->name == name) return entity;
    return nullptr;
}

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
    GLFWwindow* window = glfwCreateWindow(WINDOW_W, WINDOW_H, "SWGCG301 Phase 2 - Step 4", NULL, NULL);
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

    Entity* water = find_entity(world, "water");
    Entity* island = find_entity(world, "island");

    float last_frame_time = (float)glfwGetTime();

    //  game loop
    while(!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        if(glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        float time = (float)glfwGetTime();
        float delta_time = time - last_frame_time;
        last_frame_time = time;

        // Lab 8's animation: the water breathes up and down, the island turns 1 radian per second.
        // Only the island node changes, and everything on it turns with it.
        if(water) water->scale = glm::vec3(10.0f, 1.0f + 0.1f * glm::sin(time), 10.0f);
        if(island) island->rotation = glm::angleAxis(delta_time, glm::vec3(0.0f, 1.0f, 0.0f)) * island->rotation;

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

        // Lab 8's camera, hard-coded until Step 5
        glm::vec3 camera_position = glm::vec3(10.0f, 5.0f, 10.0f);
        glm::vec3 camera_direction = glm::normalize(glm::vec3(-1.0f, 0.0f, -1.0f));
        glm::mat4 V = glm::lookAt(camera_position, camera_position + camera_direction, glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 P = glm::perspective(glm::radians(60.0f), (float)framebuffer_w / framebuffer_h, 0.1f, 100.0f);
        glm::mat4 VP = P * V;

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

    //  Clean up: entities first (their components point to assets), then the assets
    world.clear();
    clear_all_assets();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
