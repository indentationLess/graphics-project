#pragma once

#include <string>

#include <glm/glm.hpp>

#include "../deserialize-utils.hpp"
#include "../ecs/component.hpp"
#include "../ecs/entity.hpp"

// Makes an entity a sliding door (DoorSystem does the work). The entity must be a root and needs
// a "kinematic" box Collider: one that blocks, and may move. Its position in the scene file is the
// closed one.
//   No requiredKey: opens by itself when somebody comes near.
//   With one:       opens when the player presses E near it and has that key.
// Either way it closes again once nobody is near it for a while.
//
// Scene file: { "type": "Door", "requiredKey": "red", "openOffset": [0, 4, 0], "speed": 5,
//               "openDistance": 1.5, "closeDelay": 2 }
struct DoorComponent : public Component {
    enum class DoorState { CLOSED, OPENING, OPEN, CLOSING };

    std::string required_key;                              // empty = not locked
    glm::vec3 open_offset = glm::vec3(0.0f, 4.0f, 0.0f);   // from the closed position to the open one
    float speed = 5.0f;                                    // units per second
    float open_distance = 1.5f;                            // how near "near" is, from the door's sides
    float close_delay = 2.0f;                              // seconds it stays open once nobody needs it

    // State, changed by the DoorSystem (not read from the file)
    DoorState state = DoorState::CLOSED;
    glm::vec3 closed_position = glm::vec3(0.0f);
    float openness = 0.0f;   // 0 = closed, 1 = open
    float open_time = 0.0f;  // seconds since somebody last needed it open

    void deserialize(const nlohmann::json& data) override {
        closed_position = owner->position; // the entity reads its position before its components
        if(!data.is_object()) return;
        required_key = data.value("requiredKey", required_key);
        open_offset = read_vec3(data, "openOffset", open_offset);
        speed = data.value("speed", speed);
        open_distance = data.value("openDistance", open_distance);
        close_delay = data.value("closeDelay", close_delay);
    }
};
