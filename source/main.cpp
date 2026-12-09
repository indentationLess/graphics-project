// Phase 2, Step 3 checkpoint: every asset (shaders, textures, samplers, meshes, materials)
// is loaded from the scene file's "assets" block into the AssetLoaders and found by name.
// The objects' placement is still hard-coded here; Step 4 (ECS) moves it into the file too.
// Temporary: Step 8 replaces this with the application.
//
// Usage: game [config.json]   (defaults to config/phase2-test.json)
// Controls: ESC quits.

#include <stdio.h>
#include <fstream>
#include <vector>

// We must include GLAD before GLFW
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>

#include "common/asset-loader.hpp"

#define WINDOW_W 1280
#define WINDOW_H 720

// One thing to draw: a mesh and a material by name, and where to put it
struct DrawItem {
    const char* mesh;
    const char* material;
    glm::vec3 position;
    glm::vec3 scale;
    bool spins;
};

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
    GLFWwindow* window = glfwCreateWindow(WINDOW_W, WINDOW_H, "SWGCG301 Phase 2 - Step 3", NULL, NULL);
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

    // Everything in the "assets" block goes into the AssetLoaders (needs the OpenGL context)
    deserialize_all_assets(config["assets"]);

    // Opaque objects first, then transparent ones (the forward renderer sorts this in Step 6)
    std::vector<DrawItem> items = {
        {"cube",   "red",            {-2.4f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, true},
        {"cube",   "checker",        {-0.8f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, true},
        {"sphere", "checker_smooth", { 0.8f, 0.0f, 0.0f}, {1.2f, 1.2f, 1.2f}, true},
        {"cube",   "grate",          { 2.4f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, true},
        {"cube",   "glass",          { 0.0f, 0.0f, 1.2f}, {6.4f, 1.4f, 0.1f}, false},
    };

    bool ok = true;
    for(const DrawItem& item : items) {
        Mesh* mesh = AssetLoader<Mesh>::get(item.mesh);
        Material* material = AssetLoader<Material>::get(item.material);
        if(!mesh || !mesh->count || !material || !material->shader || !material->shader->program) ok = false;
    }
    if(!ok) printf("Some assets are missing or failed to load (see the messages above)\n");

    //  game loop
    while(ok && !glfwWindowShouldClose(window)) {
        glfwPollEvents();
        if(glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        int framebuffer_w, framebuffer_h;
        glfwGetFramebufferSize(window, &framebuffer_w, &framebuffer_h);
        if(framebuffer_w == 0 || framebuffer_h == 0) continue; // minimized: nothing to draw into
        glViewport(0, 0, framebuffer_w, framebuffer_h);

        // The masks also control glClear: the glass material leaves the depth mask off,
        // so without this the depth buffer would never be cleared again
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_TRUE);
        glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
        glClearDepth(1.0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float time = (float)glfwGetTime();
        glm::mat4 V = glm::lookAt(glm::vec3(0.0f, 1.5f, 5.5f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 P = glm::perspective(glm::radians(60.0f), (float)framebuffer_w / framebuffer_h, 0.1f, 100.0f);
        glm::mat4 VP = P * V;

        for(const DrawItem& item : items) {
            Mesh* mesh = AssetLoader<Mesh>::get(item.mesh);
            Material* material = AssetLoader<Material>::get(item.material);

            glm::mat4 M = glm::translate(glm::mat4(1.0f), item.position);
            if(item.spins) M = glm::rotate(M, time, glm::normalize(glm::vec3(0.3f, 1.0f, 0.2f)));
            M = glm::scale(M, item.scale);
            glm::mat4 MVP = VP * M;

            material->setup(); // pipeline state, shader, uniforms
            glUniformMatrix4fv(material->get_uniform_location("MVP"), 1, GL_FALSE, &MVP[0][0]);
            mesh->draw();
        }

        glfwSwapBuffers(window);
    }

    //  Clean up: frees every GPU object the loaders created (needs the context, so before glfwTerminate)
    clear_all_assets();

    glfwDestroyWindow(window);
    glfwTerminate();
    return ok ? 0 : 1;
}
