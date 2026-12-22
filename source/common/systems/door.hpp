#pragma once

#include "../ecs/world.hpp"
#include "../input/keyboard.hpp"

// Opens and closes every entity that has a DoorComponent. Runs before the CollisionSystem, so
// bodies collide with the doors where they are in this frame.
// A door never closes on somebody: it opens again, as in Doom.
struct DoorSystem {
    // Call EVERY frame with delta_time
    void update(World* world, const Keyboard& keyboard, float delta_time);
};
