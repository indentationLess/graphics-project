#pragma once

// How many "whiskers" an enemy feels its surroundings with, evenly spread around it
const int WHISKER_COUNT = 8;

// Everything an enemy knows, seen from its own body. Filled in by the EnemyAISystem.
// Angles are in radians, counter-clockwise from above: 0 = straight ahead, positive = to the left.
struct BrainInput {
    bool target_known = false;    // it sees the player, or remembers where it last did
    bool target_visible = false;  // it sees the player right now
    float target_bearing = 0.0f;  // the angle to the player (or the remembered place)
    float target_distance = 0.0f; // world units
    bool can_attack = false;      // the player is visible and in range, and the last attack is long enough ago
    // How far the body could go before touching something: 0 = blocked, 1 = free up to the
    // whisker's full length. Whisker i points at the angle i * 360 / WHISKER_COUNT degrees.
    float whiskers[WHISKER_COUNT] = {};
    float health = 1.0f;       // 0..1
    float damage_taken = 0.0f; // since the last frame
};

// What the enemy wants to do. Only a wish: the EnemyAISystem limits the speeds and decides whether
// the attack happens, so no brain can break the rules of the game.
struct BrainOutput {
    float turn = 0.0f;    // -1..1 of the turning speed, positive = left
    float forward = 0.0f; // -1..1 of the walking speed
    float strafe = 0.0f;  // -1..1 of the walking speed, positive = right
    bool attack = false;
};

// The part of an enemy that makes decisions. Every enemy has its own, so it can remember things.
struct IEnemyBrain {
    virtual ~IEnemyBrain() {}
    virtual BrainOutput think(const BrainInput& input, float delta_time) = 0;
};
