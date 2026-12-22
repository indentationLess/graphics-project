#pragma once

#include <vector>

#include "../components/pickup.hpp"
#include "../ecs/world.hpp"
#include "collision.hpp"

// The rules of the game. For now: what happens when the player touches a pickup.
struct GameLogicSystem {
    // Call EVERY frame, after the CollisionSystem found who is inside which trigger
    void update(World* world, const std::vector<TriggerEvent>& trigger_events);

private:
    // Gives the pickup to the player. Returns false if the player has no use for it.
    bool collect(const PickupComponent* pickup, Entity* player_entity);
};
