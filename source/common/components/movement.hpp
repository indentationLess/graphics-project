#pragma once

#include <glm/glm.hpp>

#include "../deserialize-utils.hpp"
#include "../ecs/component.hpp"

// Moves and spins the owner entity at a constant speed every frame (MovementSystem does the work).
// Velocities are relative to the entity's parent, like its position and rotation.
// Scene file: { "type": "Movement", "linearVelocity": [0, 0, 0], "angularVelocity": [0, 90, 0] }
//               Add "bobHeight": 0.1, "bobTime": 2 to float up and down (pickups).
// linearVelocity in units per second, angularVelocity in degrees per second around X, Y and Z.
struct MovementComponent : public Component {
    glm::vec3 linear_velocity = glm::vec3(0.0f);
    glm::vec3 angular_velocity = glm::vec3(0.0f); // radians per second (degrees in the file)
    // Floating: up and down by bob_height around where the entity would be, once every bob_time seconds
    float bob_height = 0.0f;
    float bob_time = 2.0f;
    float time = 0.0f; // seconds since the start, kept by the MovementSystem

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        linear_velocity = read_vec3(data, "linearVelocity", linear_velocity);
        angular_velocity = glm::radians(read_vec3(data, "angularVelocity", glm::degrees(angular_velocity)));
        bob_height = data.value("bobHeight", bob_height);
        bob_time = data.value("bobTime", bob_time);
    }
};
