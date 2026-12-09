#pragma once

#include <glm/glm.hpp>

#include "../deserialize-utils.hpp"
#include "../ecs/component.hpp"

// Moves and spins the owner entity at a constant speed every frame (MovementSystem does the work).
// Velocities are relative to the entity's parent, like its position and rotation.
// Scene file: { "type": "Movement", "linearVelocity": [0, 0, 0], "angularVelocity": [0, 90, 0] }
// linearVelocity in units per second, angularVelocity in degrees per second around X, Y and Z.
struct MovementComponent : public Component {
    glm::vec3 linear_velocity = glm::vec3(0.0f);
    glm::vec3 angular_velocity = glm::vec3(0.0f); // radians per second (degrees in the file)

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        linear_velocity = read_vec3(data, "linearVelocity", linear_velocity);
        angular_velocity = glm::radians(read_vec3(data, "angularVelocity", glm::degrees(angular_velocity)));
    }
};
