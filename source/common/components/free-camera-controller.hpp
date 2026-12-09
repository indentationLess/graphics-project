#pragma once

#include "../ecs/component.hpp"

// Lets the player fly the owner entity (usually the camera) with the mouse and keyboard.
// This holds only the settings and the two angles; FreeCameraControllerSystem does the work.
// Scene file: { "type": "Free Camera Controller", "mouseSensitivity": 0.01,
//               "normalMovementSpeed": 1, "runMovementSpeed": 5 }
struct FreeCameraControllerComponent : public Component {
    float mouse_sensitivity = 0.01f;    // radians of turn per pixel of mouse movement
    float normal_movement_speed = 1.0f; // units per second
    float run_movement_speed = 5.0f;    // units per second while Shift is held

    // The camera's angles in radians (Lab 6). Filled from the entity's rotation each time
    // the mouse button is pressed, so they always start from where the camera really looks.
    float pitch = 0.0f, yaw = 0.0f;

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        mouse_sensitivity = data.value("mouseSensitivity", mouse_sensitivity);
        normal_movement_speed = data.value("normalMovementSpeed", normal_movement_speed);
        run_movement_speed = data.value("runMovementSpeed", run_movement_speed);
    }
};
