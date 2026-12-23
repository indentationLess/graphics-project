#pragma once

#include <glm/glm.hpp>

#include "../ecs/component.hpp"
#include "../ecs/entity.hpp"

// Something that was thrown and flies straight until it hits something (ProjectileSystem).
// Enemies create it from a prefab. If the entity also has a Sprite Renderer with an "explode"
// animation, that is played where it hit before it disappears.
// It must be a root without children, and needs no Collider: the system looks ahead along its path.
// Scene file: { "type": "Projectile", "speed": 9, "damage": 12, "lifetime": 5 }
struct ProjectileComponent : public Component {
    float speed = 9.0f;    // units per second
    float damage = 12.0f;
    float lifetime = 5.0f; // seconds before it disappears if it hits nothing (thrown at the sky)

    // State, set by whoever throws it and changed by the ProjectileSystem (not read from the file)
    glm::vec3 direction = glm::vec3(0.0f, 0.0f, -1.0f); // normalized, in world space
    const Entity* shooter = nullptr; // it flies through this one. Only compared, never used.
    bool exploding = false;

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        speed = data.value("speed", speed);
        damage = data.value("damage", damage);
        lifetime = data.value("lifetime", lifetime);
    }
};
