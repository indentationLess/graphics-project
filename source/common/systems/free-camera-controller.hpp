#pragma once

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include "../ecs/world.hpp"

// Lab 6's CameraController, working on an entity instead of a Camera struct.
// Hold the LEFT mouse button to look around (the cursor is hidden and locked until released).
// W/S move forward/back, A/D left/right, Q/E up/down, Shift runs; unlike Lab 6 the keys work
// whether or not the button is held.
// It drives the first entity that has a FreeCameraControllerComponent.
struct FreeCameraControllerSystem {
    GLFWwindow* window = nullptr;
    bool enabled = false;                // true while the left mouse button is held
    glm::dvec2 last_mouse_position = glm::dvec2(0.0); // to know how far the mouse moved

    // Call ONCE before the game loop
    void setup(GLFWwindow* window) {
        this->window = window;
        enabled = false; // wait for the left mouse button
    }

    // Call EVERY frame with delta_time
    void update(World* world, float delta_time);

    // Gives the cursor back if the controller still holds it (call when leaving the scene)
    void exit() {
        if(enabled) glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        enabled = false;
    }
};
