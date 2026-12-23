#pragma once

#include <string>

#include <glm/glm.hpp>

#include "../ecs/component.hpp"

// Makes an entity an enemy, run by the EnemyAISystem: what its body can do. What it decides to do
// comes from its Brain. It looks down its own -Z axis and its origin is between its feet.
// Must be a root, and needs a Brain, a Health and a box Collider (a moving body). Its Sprite
// Renderer, if it has one, plays "idle", "walk", "attack", "pain" and "death".
//
// Scene file: { "type": "Enemy", "sightRange": 20, "attackRange": 15, "attackCooldown": 1.5,
//               "attackDelay": 0.25, "moveSpeed": 2, "turnSpeed": 180, "damage": 8, "spread": 4,
//               "projectile": "fireball", "eyeHeight": 1.5, "painChance": 0.75, "memory": 8 }
struct EnemyComponent : public Component {
    float sight_range = 20.0f;    // world units
    float attack_range = 15.0f;   // world units
    float attack_cooldown = 1.5f; // seconds between the starts of two attacks
    float attack_delay = 0.25f;   // seconds from the start of the attack animation to the shot
    float move_speed = 2.0f;      // units per second
    float turn_speed = glm::radians(180.0f); // radians per second (degrees in the file)
    float gravity = 15.0f;        // units per second^2
    float damage = 8.0f;          // of a shot (a projectile has its own)
    float spread = glm::radians(4.0f); // how far a shot can stray (radians; degrees in the file)
    std::string projectile;       // the prefab it throws; empty = it shoots a bullet that hits at once
    float eye_height = 1.5f;      // it sees and shoots from here, above its feet
    float pain_chance = 0.75f;    // how likely a hit is to make it flinch, 0..1
    float memory = 8.0f;          // seconds it looks for a player it no longer sees

    // State, changed by the EnemyAISystem (not read from the file)
    enum class Action { FREE, ATTACKING, IN_PAIN, DEAD }; // only a FREE enemy does what its brain wants
    Action action = Action::FREE;
    float action_time = 0.0f;  // seconds since the action started
    bool has_fired = false;    // this attack's shot has been made
    float cooldown = 0.5f;     // until the next attack; starts as the time it needs to react
    float last_health = -1.0f; // to notice being hit; -1 = not known yet
    bool target_known = false;
    glm::vec3 last_seen = glm::vec3(0.0f); // where the player was seen last
    float time_unseen = 0.0f;              // seconds since then
    glm::vec3 velocity = glm::vec3(0.0f);  // units per second, in world space

    void start(Action new_action) {
        action = new_action;
        action_time = 0.0f;
        has_fired = false;
    }

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        sight_range = data.value("sightRange", sight_range);
        attack_range = data.value("attackRange", attack_range);
        attack_cooldown = data.value("attackCooldown", attack_cooldown);
        attack_delay = data.value("attackDelay", attack_delay);
        move_speed = data.value("moveSpeed", move_speed);
        turn_speed = glm::radians(data.value("turnSpeed", glm::degrees(turn_speed)));
        gravity = data.value("gravity", gravity);
        damage = data.value("damage", damage);
        spread = glm::radians(data.value("spread", glm::degrees(spread)));
        projectile = data.value("projectile", projectile);
        eye_height = data.value("eyeHeight", eye_height);
        pain_chance = data.value("painChance", pain_chance);
        memory = data.value("memory", memory);
    }
};
