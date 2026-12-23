#pragma once

#include "../ecs/world.hpp"

// Flies the projectiles, and makes them hurt what they hit and explode.
// Runs after the CollisionSystem, so they are tested against where everybody is this frame.
struct ProjectileSystem {
    // Call EVERY frame with delta_time
    void update(World* world, float delta_time);
};
