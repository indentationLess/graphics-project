#pragma once

#include <string>

#include "../ecs/component.hpp"

// The way out of the level: the player wins by touching it, if they have the key.
// Needs a trigger Collider.
// Scene file: { "type": "Exit", "requiredKey": "red" }
struct ExitComponent : public Component {
    std::string required_key; // empty = none
    bool was_touched = false; // state: to say that the key is missing once per visit, not every frame

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        required_key = data.value("requiredKey", required_key);
    }
};
