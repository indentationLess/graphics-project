#pragma once

#include "../components/sprite-renderer.hpp"
#include "../ecs/world.hpp"

// Moves every sprite's animation forward. Which frame that gives is decided by
// SpriteRendererComponent::get_frame when the sprite is drawn.
struct SpriteAnimationSystem {
    void update(World* world, float delta_time) {
        for(Entity* entity : world->entities)
            if(SpriteRendererComponent* sprite = entity->get_component<SpriteRendererComponent>())
                sprite->time += delta_time;
    }
};
