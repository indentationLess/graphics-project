#include "free-camera-controller.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include "../components/free-camera-controller.hpp"

void FreeCameraControllerSystem::update(World* world, float delta_time) {
    // Find the controlled entity
    Entity* entity = nullptr;
    FreeCameraControllerComponent* controller = nullptr;
    for(Entity* candidate : world->entities) {
        controller = candidate->get_component<FreeCameraControllerComponent>();
        if(controller) {
            entity = candidate;
            break;
        }
    }
    if(!entity) return;

    // The camera looks down its local -Z axis, so its direction is the rotated -Z
    const glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);

    // Step 1: lock the mouse while the left button is held
    if(GLFW_PRESS == glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT)) {
        if(!enabled) {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
            // Remember where the mouse is now, otherwise the camera jumps on the first frame
            glfwGetCursorPos(window, &last_mouse_position.x, &last_mouse_position.y);
            enabled = true;

            // Lab 6's setup(): turn the current direction into angles
            glm::vec3 direction = glm::normalize(entity->rotation * glm::vec3(0.0f, 0.0f, -1.0f));
            controller->pitch = glm::asin(direction.y);              // y = sin(pitch)
            controller->yaw = glm::atan(-direction.z, direction.x);  // finds the right angle in all directions
        }
    } else {
        if(enabled) {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            enabled = false;
        }
    }

    // Unlike Lab 6, which returns here when the button is not held, only LOOKING needs the
    // button: the keyboard below always moves the camera, in whatever direction it faces.
    glm::vec3 direction = glm::normalize(entity->rotation * glm::vec3(0.0f, 0.0f, -1.0f));
    if(enabled) {
        // Step 2: mouse movement becomes angles (no delta_time: the mouse delta is already "this frame")
        glm::dvec2 curr_mouse_position;
        glfwGetCursorPos(window, &curr_mouse_position.x, &curr_mouse_position.y);
        glm::vec2 delta_mouse_position = glm::vec2(curr_mouse_position - last_mouse_position);
        last_mouse_position = curr_mouse_position;

        // Minus, because screen Y grows downward and +yaw turns left
        controller->pitch -= delta_mouse_position.y * controller->mouse_sensitivity;
        controller->yaw -= delta_mouse_position.x * controller->mouse_sensitivity;
        // Never look exactly up or down (the right vector below would become zero)
        controller->pitch = glm::clamp(controller->pitch, -glm::pi<float>() * 0.49f, glm::pi<float>() * 0.49f);
        controller->yaw = glm::mod(controller->yaw, glm::two_pi<float>());

        // Step 3: angles become the direction
        float pitch = controller->pitch, yaw = controller->yaw;
        direction = glm::vec3(
            glm::cos(pitch) * glm::cos(yaw),
            glm::sin(pitch),
            glm::cos(pitch) * -glm::sin(yaw)
        );

        // The entity stores a rotation, not a direction: quatLookAt builds the rotation
        // that turns the entity's -Z axis to `direction` while keeping +Y up
        entity->rotation = glm::quatLookAt(direction, up);
    }
    // Right = direction x up: a vector at 90 degrees to both, pointing to the camera's right
    glm::vec3 right = glm::normalize(glm::cross(direction, up));

    // Step 4: keyboard moves the entity
    glm::vec3 movement_direction = glm::vec3(0.0f);
    if(GLFW_PRESS == glfwGetKey(window, GLFW_KEY_W)) movement_direction += direction;
    if(GLFW_PRESS == glfwGetKey(window, GLFW_KEY_S)) movement_direction -= direction;
    if(GLFW_PRESS == glfwGetKey(window, GLFW_KEY_D)) movement_direction += right;
    if(GLFW_PRESS == glfwGetKey(window, GLFW_KEY_A)) movement_direction -= right;
    if(GLFW_PRESS == glfwGetKey(window, GLFW_KEY_Q)) movement_direction += up;
    if(GLFW_PRESS == glfwGetKey(window, GLFW_KEY_E)) movement_direction -= up;
    if(movement_direction != glm::vec3(0.0f)) {
        // Normalize, or diagonal moves would be 41% faster
        movement_direction = glm::normalize(movement_direction);
        float movement_speed = (GLFW_PRESS == glfwGetKey(window, GLFW_KEY_LEFT_SHIFT))
                                   ? controller->run_movement_speed
                                   : controller->normal_movement_speed;
        entity->position += movement_direction * movement_speed * delta_time;
    }
}
