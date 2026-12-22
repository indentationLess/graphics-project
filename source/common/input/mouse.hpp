#pragma once

#include <string.h>

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

// The mouse, in the style of Keyboard: where the cursor is, how far it moved this frame,
// and every button's state in this frame and the previous one.
// update() once per frame, after glfwPollEvents().
struct Mouse {
    glm::dvec2 position = glm::dvec2(0.0); // in window coordinates: (0, 0) = top-left, y grows DOWN
    glm::vec2 delta = glm::vec2(0.0f);     // movement since the last frame
    bool has_position = false;             // false until the first update, which has nothing to compare to
    bool locked = false;                   // true while the cursor is hidden and held by the window

    bool current_buttons[GLFW_MOUSE_BUTTON_LAST + 1] = {};
    bool previous_buttons[GLFW_MOUSE_BUTTON_LAST + 1] = {};

    void update(GLFWwindow* window) {
        glm::dvec2 new_position;
        glfwGetCursorPos(window, &new_position.x, &new_position.y);
        delta = has_position ? glm::vec2(new_position - position) : glm::vec2(0.0f);
        position = new_position;
        has_position = true;

        memcpy(previous_buttons, current_buttons, sizeof(current_buttons));
        for(int button = 0; button <= GLFW_MOUSE_BUTTON_LAST; button++)
            current_buttons[button] = glfwGetMouseButton(window, button) == GLFW_PRESS;
    }

    // Held down right now
    bool is_pressed(int button) const { return current_buttons[button]; }
    // Went down this frame (true for exactly one frame per press)
    bool just_pressed(int button) const { return current_buttons[button] && !previous_buttons[button]; }
    // Came up this frame
    bool just_released(int button) const { return !current_buttons[button] && previous_buttons[button]; }

    // Hides the cursor and lets it move forever without hitting the screen's edge (Lab 6)
    void lock(GLFWwindow* window) { set_locked(window, true); }
    // Gives the cursor back
    void unlock(GLFWwindow* window) { set_locked(window, false); }

private:
    void set_locked(GLFWwindow* window, bool lock) {
        if(locked == lock) return;
        locked = lock;
        glfwSetInputMode(window, GLFW_CURSOR, lock ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        // Changing the mode can move the cursor: start again from here, or the view would jump
        glfwGetCursorPos(window, &position.x, &position.y);
        delta = glm::vec2(0.0f);
    }
};
