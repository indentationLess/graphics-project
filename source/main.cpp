// Phase 2, Step 1 checkpoint: draw a textured OBJ with a hard-coded MVP matrix,
// using the GPU resource structs (Shader, Mesh, Texture2D, Sampler).
// Temporary: Step 8 replaces this with an application that loads a JSON scene file.
//
// Controls: ESC quits, N = nearest filtering (pixel look), L = smooth filtering.

#include <stdio.h>

// We must include GLAD before GLFW
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "common/mesh/mesh-utils.hpp"
#include "common/shader/shader.hpp"
#include "common/texture/sampler.hpp"
#include "common/texture/texture-utils.hpp"

#define WINDOW_W 1280
#define WINDOW_H 720

// Nearest = blocky pixels (the retro look). Linear + mipmaps + anisotropy = smooth.
void configure_sampler(Sampler& sampler, bool pixelated) {
    sampler.set(GL_TEXTURE_MAG_FILTER, pixelated ? GL_NEAREST : GL_LINEAR);
    sampler.set(GL_TEXTURE_MIN_FILTER, pixelated ? GL_NEAREST_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_LINEAR);
    sampler.set(GL_TEXTURE_WRAP_S, GL_REPEAT);
    sampler.set(GL_TEXTURE_WRAP_T, GL_REPEAT);
    sampler.set_max_anisotropy(pixelated ? 1.0f : 16.0f);
}

int main() {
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
    GLFWwindow* window = glfwCreateWindow(WINDOW_W, WINDOW_H, "SWGCG301 Phase 2 - Step 1", NULL, NULL);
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

    Shader shader;
    shader.create(ASSETS_DIR "shaders/textured.vert", ASSETS_DIR "shaders/textured.frag");
    Mesh cube = load_obj(ASSETS_DIR "models/cube.obj");
    Texture2D checker = load_texture(ASSETS_DIR "textures/checker.png");
    Sampler sampler;
    sampler.create();
    configure_sampler(sampler, true);

    if(!shader.program || !cube.count || !checker.texture) {
        // The loaders already printed what went wrong
        shader.destroy();
        cube.destroy();
        checker.destroy();
        sampler.destroy();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    // Hidden surfaces: keep the closest surface, skip faces turned away from the camera
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glFrontFace(GL_CCW);
    glCullFace(GL_BACK);

    //  game loop
    while(!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        //  input handling
        if(glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        if(glfwGetKey(window, GLFW_KEY_N) == GLFW_PRESS) configure_sampler(sampler, true);
        if(glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS) configure_sampler(sampler, false);

        //  rendering
        int framebuffer_w, framebuffer_h;
        glfwGetFramebufferSize(window, &framebuffer_w, &framebuffer_h);
        if(framebuffer_w == 0 || framebuffer_h == 0) continue; // minimized: nothing to draw into
        glViewport(0, 0, framebuffer_w, framebuffer_h);

        glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
        glClearDepth(1.0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Hard-coded MVP: the cube spins around a tilted axis in front of a fixed camera
        float time = (float)glfwGetTime();
        glm::mat4 M = glm::rotate(glm::mat4(1.0f), time, glm::normalize(glm::vec3(0.3f, 1.0f, 0.2f)));
        glm::mat4 V = glm::lookAt(glm::vec3(0.0f, 1.2f, 2.5f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 P = glm::perspective(glm::radians(60.0f), (float)framebuffer_w / framebuffer_h, 0.1f, 100.0f);
        glm::mat4 MVP = P * V * M;

        glUseProgram(shader.program);
        glUniformMatrix4fv(shader.get_uniform_location("MVP"), 1, GL_FALSE, &MVP[0][0]);
        glUniform4f(shader.get_uniform_location("tint"), 1.0f, 1.0f, 1.0f, 1.0f);

        // Texture and sampler on unit 0, and tell the shader's sampler2D to read unit 0
        glActiveTexture(GL_TEXTURE0);
        checker.bind();
        sampler.bind(0);
        glUniform1i(shader.get_uniform_location("tex"), 0);

        cube.draw();

        glfwSwapBuffers(window);
    }

    //  Clean up (every glGen needs a matching glDelete)
    shader.destroy();
    cube.destroy();
    checker.destroy();
    sampler.destroy();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
