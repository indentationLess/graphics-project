#pragma once

#include <string.h>

#include <glad/gl.h>
#include <GLFW/glfw3.h>

// Remembers every key's state in this frame and the previous one, so code can tell
// "held down" apart from "pressed this frame" (holding F5 should reload once, not every frame).
// update() once per frame, after glfwPollEvents().
struct Keyboard {
    bool current_keys[GLFW_KEY_LAST + 1] = {};
    bool previous_keys[GLFW_KEY_LAST + 1] = {};

    void update(GLFWwindow* window) {
        memcpy(previous_keys, current_keys, sizeof(current_keys));
        // GLFW key codes start at GLFW_KEY_SPACE (32); lower values are not keys
        for(int key = GLFW_KEY_SPACE; key <= GLFW_KEY_LAST; key++)
            current_keys[key] = glfwGetKey(window, key) == GLFW_PRESS;
    }

    // Held down right now
    bool is_pressed(int key) const { return current_keys[key]; }
    // Went down this frame (true for exactly one frame per press)
    bool just_pressed(int key) const { return current_keys[key] && !previous_keys[key]; }
    // Came up this frame
    bool just_released(int key) const { return !current_keys[key] && previous_keys[key]; }
};
