#pragma once

#include <algorithm>

#include "../ecs/component.hpp"

// Makes an entity something that can be hurt: the player, an enemy, a crate.
// Scene file: { "type": "Health", "health": 100, "maxHealth": 100, "armor": 0, "maxArmor": 100,
//               "removeOnDeath": true }
struct HealthComponent : public Component {
    float health = 100.0f;
    float max_health = 100.0f;     // pickups can't heal above this
    float armor = 0.0f;            // takes a third of every hit until it is used up, as in Doom
    float max_armor = 100.0f;      // pickups can't give more than this
    bool remove_on_death = false;  // the entity disappears at 0 health (a crate; not the player)

    bool is_dead() const { return health <= 0.0f; }

    void take_damage(float amount) {
        float absorbed = std::min(armor, amount / 3.0f);
        armor -= absorbed;
        health = std::max(health - (amount - absorbed), 0.0f);
    }

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        health = data.value("health", health);
        max_health = data.value("maxHealth", std::max(max_health, health));
        armor = data.value("armor", armor);
        max_armor = data.value("maxArmor", std::max(max_armor, armor));
        remove_on_death = data.value("removeOnDeath", remove_on_death);
    }
};
