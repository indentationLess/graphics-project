#pragma once

#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>

#include "../ecs/component.hpp"

// Makes an entity the player's body, walked around by PlayerControllerSystem.
// The body's origin is at the player's FEET. It only turns left/right; its child entity with a
// Camera component is the head, which sits at eye_height and tilts up/down.
// The entity must be a root (no parent), and needs a Collider or it falls through the floor.
//
// Scene file: { "type": "Player", "moveSpeed": 4, "runSpeed": 7, "jumpSpeed": 5, "gravity": 15,
//               "eyeHeight": 1.6, "mouseSensitivity": 0.002, "keys": ["red"],
//               "ammo": { "shells": 20 }, "deathDelay": 2 }
struct PlayerComponent : public Component {
    float move_speed = 4.0f;          // units per second
    float run_speed = 7.0f;           // units per second while Shift is held
    float jump_speed = 5.0f;          // upward speed at the start of a jump; height = jump_speed^2 / (2 * gravity)
    float gravity = 15.0f;            // units per second^2, pulling down
    float eye_height = 1.6f;          // how high the camera is above the feet
    float mouse_sensitivity = 0.002f; // radians of turn per pixel of mouse movement
    float death_delay = 2.0f;         // seconds between dying and the game-over screen

    std::vector<std::string> keys; // the keycards the player holds (in the file: the ones to start with)
    std::unordered_map<std::string, int> ammo; // how many shots of each ammo type are left

    // State, changed every frame (not read from the file)
    glm::vec3 velocity = glm::vec3(0.0f); // units per second, in world space
    bool on_ground = false;               // standing on something, so a jump is allowed
    float damage_flash = 0.0f;            // 1 right after a hard hit, fading to 0: reddens the screen
    std::string message;                  // shown on the HUD for a few seconds
    float message_time = 0.0f;            // seconds it stays
    float time_dead = 0.0f;               // seconds since dying

    void show_message(const std::string& text) {
        message = text;
        message_time = 3.0f;
    }

    bool has_key(const std::string& key) const {
        return std::find(keys.begin(), keys.end(), key) != keys.end();
    }

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        move_speed = data.value("moveSpeed", move_speed);
        run_speed = data.value("runSpeed", run_speed);
        jump_speed = data.value("jumpSpeed", jump_speed);
        gravity = data.value("gravity", gravity);
        eye_height = data.value("eyeHeight", eye_height);
        mouse_sensitivity = data.value("mouseSensitivity", mouse_sensitivity);
        death_delay = data.value("deathDelay", death_delay);
        keys = data.value("keys", keys);
        ammo = data.value("ammo", ammo);
    }
};
