#pragma once

#include <stdio.h>
#include <string>

#include "../ecs/component.hpp"

// Makes an entity something the player collects by walking into it (GameLogicSystem does the work).
// It needs a trigger Collider. A pickup the player has no use for (a medikit at full health) stays.
//
// Scene file: { "type": "Pickup", "kind": "health", "amount": 25 }
//             { "type": "Pickup", "kind": "armor", "amount": 100 }
//             { "type": "Pickup", "kind": "ammo", "name": "shells", "amount": 4 }
//             { "type": "Pickup", "kind": "key", "name": "red" }
struct PickupComponent : public Component {
    enum class Kind { HEALTH, ARMOR, AMMO, KEY };

    Kind kind = Kind::HEALTH;
    std::string name;   // which ammo, or which key
    int amount = 1;     // how much health, armor or ammo

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        std::string kind_name = data.value("kind", "health");
        if(kind_name == "health") kind = Kind::HEALTH;
        else if(kind_name == "armor") kind = Kind::ARMOR;
        else if(kind_name == "ammo") kind = Kind::AMMO;
        else if(kind_name == "key") kind = Kind::KEY;
        else printf("Unknown pickup kind \"%s\", using \"health\"\n", kind_name.c_str());
        name = data.value("name", name);
        amount = data.value("amount", amount);
    }
};
