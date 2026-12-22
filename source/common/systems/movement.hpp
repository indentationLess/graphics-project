#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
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
            if(movement->bob_height != 0.0f && movement->bob_time > 0.0f) {
                // Only the change of the sine wave since the last frame is added, so bobbing works
                // together with the linear velocity
                float frequency = glm::two_pi<float>() / movement->bob_time;
                float before = glm::sin(movement->time * frequency);
                movement->time += delta_time;
                entity->position.y += (glm::sin(movement->time * frequency) - before) * movement->bob_height;
            }
            // This frame's small turn, put on the LEFT so it turns around the parent's axes
            // (like Lab 8's island). Normalizing stops rounding errors from building up.
            glm::quat turn = euler_to_quaternion(movement->angular_velocity * delta_time);
            entity->rotation = glm::normalize(turn * entity->rotation);
        }
    }
};
