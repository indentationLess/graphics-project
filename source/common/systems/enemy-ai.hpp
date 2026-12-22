#pragma once

#include <random>
#include <vector>

#include "../ai/enemy-brain.hpp"
#include "../components/enemy.hpp"
#include "../ecs/world.hpp"
#include "collision.hpp"

// Runs the enemies: finds out what each one senses, lets its brain decide, and turns that into a
// velocity and attacks within the enemy's limits. Being hurt and dying are handled here too.
// Runs before the CollisionSystem, which does the moving.
struct EnemyAISystem {
    // Call EVERY frame with delta_time
    void update(World* world, float delta_time);

private:
    std::mt19937 random; // for the shots' spread and for who flinches

    std::vector<RayTarget> ray_targets; // this frame's colliders, for all the enemies' senses

    void update_enemy(World* world, Entity* entity, EnemyComponent* enemy, Entity* player, float delta_time);
    // Flinches or dies if it lost health since the last frame. Returns how much it lost.
    float react_to_damage(Entity* entity, EnemyComponent* enemy, const Entity* player);
    BrainInput sense(const Entity* entity, EnemyComponent* enemy, const Entity* player, float delta_time);
    // Shoots a bullet or throws a projectile at the player
    void attack(World* world, const Entity* entity, const EnemyComponent* enemy, const Entity* player);
};
