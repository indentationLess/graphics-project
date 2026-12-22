#pragma once

#include <stdio.h>
#include <memory>
#include <string>

#include "../ai/fsm-brain.hpp"
#include "../ecs/component.hpp"

// Chooses which brain makes an enemy's decisions, so every enemy in a level can have a different one.
// Scene file: { "type": "Brain", "kind": "fsm" }
struct BrainComponent : public Component {
    std::unique_ptr<IEnemyBrain> brain = std::make_unique<FSMBrain>();

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        std::string kind = data.value("kind", "fsm");
        if(kind != "fsm") printf("Unknown brain \"%s\", using \"fsm\"\n", kind.c_str());
    }
};
