#pragma once

#include <vector>

#include "../components/pickup.hpp"
#include "../ecs/world.hpp"
#include "collision.hpp"

enum class GameResult { PLAYING, WON, LOST };

// The rules of the game: what happens when the player touches a pickup or the exit, and when the
// game is won or lost.
struct GameLogicSystem {
    // Call EVERY frame, after the CollisionSystem found who is inside which trigger
    // and with delta_time. Tells whether the game is over, but switching to another screen is up to the state.
    GameResult update(World* world, const std::vector<TriggerEvent>& trigger_events, float delta_time);

private:
    // True if the player is on the exit and may leave
    bool try_exit(World* world, const std::vector<TriggerEvent>& trigger_events);
    // Gives the pickup to the player. Returns false if the player has no use for it.
    bool collect(const PickupComponent* pickup, Entity* player_entity);
};
