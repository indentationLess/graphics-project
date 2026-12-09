// Phase 2, Step 2 checkpoint: materials and pipeline states read from a JSON file.
// Draws an opaque tinted cube, an opaque textured cube, an alpha-tested (cut-out) cube,
// and a blended transparent glass panel in front of them.
// Temporary: Step 3 adds the asset loaders and Step 8 replaces this with the application.
//
// Usage: game [materials.json]   (defaults to config/step2-materials.json)
// Controls: ESC quits.

#include <stdio.h>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>

// We must include GLAD before GLFW
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>

#include "common/material/material.hpp"
#include "common/mesh/mesh-utils.hpp"
#include "common/shader/shader.hpp"
#include "common/texture/sampler.hpp"
#include "common/texture/texture-utils.hpp"

#define WINDOW_W 1280
#define WINDOW_H 720

// One thing to draw: which material, and where (model matrix computed each frame)
struct DrawItem {
    Material* material;
    glm::vec3 position;
    glm::vec3 scale;
    bool spins;
};

int main(int argc, char** argv) {
    const char* materials_path = argc > 1 ? argv[1] : CONFIG_DIR "step2-materials.json";

    // Read the JSON file before opening a window, so a broken file fails fast
    std::ifstream file(materials_path);
    if(!file) {
        printf("Couldn't open %s\n", materials_path);
        return 1;
    }
    nlohmann::json config = nlohmann::json::parse(file, nullptr, false);
    if(config.is_discarded()) {
        printf("%s is not valid JSON\n", materials_path);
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
    GLFWwindow* window = glfwCreateWindow(WINDOW_W, WINDOW_H, "SWGCG301 Phase 2 - Step 2", NULL, NULL);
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

    // Assets. Step 3 moves these into AssetLoaders filled from the scene file;
    // for now the materials find them by name through these maps.
    Shader tinted_shader, textured_shader;
    tinted_shader.create(ASSETS_DIR "shaders/tinted.vert", ASSETS_DIR "shaders/tinted.frag");
    textured_shader.create(ASSETS_DIR "shaders/textured.vert", ASSETS_DIR "shaders/textured.frag");
    Texture2D checker_texture = load_texture(ASSETS_DIR "textures/checker.png");
    Texture2D grate_texture = load_texture(ASSETS_DIR "textures/grate.png");
    Sampler pixel_sampler;
    pixel_sampler.create();
    pixel_sampler.set(GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    pixel_sampler.set(GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR);
    pixel_sampler.set(GL_TEXTURE_WRAP_S, GL_REPEAT);
    pixel_sampler.set(GL_TEXTURE_WRAP_T, GL_REPEAT);
    Mesh cube = load_obj(ASSETS_DIR "models/cube.obj");

    std::unordered_map<std::string, Shader*> shaders = {{"tinted", &tinted_shader}, {"textured", &textured_shader}};
    std::unordered_map<std::string, Texture2D*> textures = {{"checker", &checker_texture}, {"grate", &grate_texture}};
    std::unordered_map<std::string, Sampler*> samplers = {{"pixel", &pixel_sampler}};

    // Materials: the "type" picks the class, deserialize() reads the rest
    std::unordered_map<std::string, Material*> materials;
    for(auto& [name, data] : config["materials"].items()) {
        Material* material = create_material(data.value("type", ""));
        if(!material) continue;
        material->deserialize(data);
        material->shader = shaders[data.value("shader", "")];
        if(TexturedMaterial* textured = dynamic_cast<TexturedMaterial*>(material)) {
            textured->texture = textures[data.value("texture", "")];
            textured->sampler = samplers[data.value("sampler", "")];
        }
        materials[name] = material;
    }

    bool ok = tinted_shader.program && textured_shader.program && cube.count &&
              checker_texture.texture && grate_texture.texture;
    for(const char* name : {"red", "checker", "grate", "glass"}) {
        if(!materials[name]) {
            printf("Material \"%s\" is missing from %s\n", name, materials_path);
            ok = false;
        }
    }

    if(ok) {
        // Opaque objects first, then transparent ones (the forward renderer sorts this in Step 6)
        std::vector<DrawItem> items = {
            {materials["red"],     {-1.6f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, true},
            {materials["checker"], { 0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, true},
            {materials["grate"],   { 1.6f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, true},
            {materials["glass"],   { 0.0f, 0.0f, 1.2f}, {4.5f, 1.4f, 0.1f}, false},
        };

        //  game loop
        while(!glfwWindowShouldClose(window)) {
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
            glm::mat4 V = glm::lookAt(glm::vec3(0.0f, 1.5f, 4.5f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
            glm::mat4 P = glm::perspective(glm::radians(60.0f), (float)framebuffer_w / framebuffer_h, 0.1f, 100.0f);
            glm::mat4 VP = P * V;

            for(const DrawItem& item : items) {
                glm::mat4 M = glm::translate(glm::mat4(1.0f), item.position);
                if(item.spins) M = glm::rotate(M, time, glm::normalize(glm::vec3(0.3f, 1.0f, 0.2f)));
                M = glm::scale(M, item.scale);
                glm::mat4 MVP = VP * M;

                item.material->setup(); // pipeline state, shader, uniforms
                glUniformMatrix4fv(item.material->get_uniform_location("MVP"), 1, GL_FALSE, &MVP[0][0]);
                cube.draw();
            }

            glfwSwapBuffers(window);
        }
    }

    //  Clean up (every glGen needs a matching glDelete)
    for(auto& [name, material] : materials) delete material;
    tinted_shader.destroy();
    textured_shader.destroy();
    checker_texture.destroy();
    grate_texture.destroy();
    pixel_sampler.destroy();
    cube.destroy();

    glfwDestroyWindow(window);
    glfwTerminate();
    return ok ? 0 : 1;
}
