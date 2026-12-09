#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "../components/movement.hpp"
#include "../ecs/world.hpp"

// Moves every entity that has a MovementComponent by its velocities, scaled by the frame time
// so the speed is the same at any frame rate.
struct MovementSystem {
    void update(World* world, float delta_time) {
        for(Entity* entity : world->entities) {
            MovementComponent* movement = entity->get_component<MovementComponent>();
            if(!movement) continue;
            entity->position += movement->linear_velocity * delta_time;
            // This frame's small turn, put on the LEFT so it turns around the parent's axes
            // (like Lab 8's island). Normalizing stops rounding errors from building up.
            glm::quat turn = euler_to_quaternion(movement->angular_velocity * delta_time);
            entity->rotation = glm::normalize(turn * entity->rotation);
        }
    }
};
