#pragma once

#include "enemy-brain.hpp"

// A finite state machine: always in one of a few states, each with its own behavior.
//   IDLE   -> stand still until the player is noticed
//   CHASE  -> walk toward the player, or to where the player was last seen, around obstacles
//   ATTACK -> stop, face the player and attack
// (Being hurt and dying are not decisions, so they are not here but in the EnemyAISystem.)
struct FSMBrain : public IEnemyBrain {
    enum class State { IDLE, CHASE, ATTACK };
    State state = State::IDLE;

    BrainOutput think(const BrainInput& input, float delta_time) override;

private:
    // Walking around an obstacle: the side it chose (1 = left, -1 = right, 0 = none), and for how
    // long it still sticks to it. Without this it would change its mind in front of every wall.
    int detour_side = 0;
    float detour_time = 0.0f;

    // The angle to walk at to get closer to the target. Returns false if every way is blocked.
    bool find_way(const BrainInput& input, float delta_time, float& angle);
};
