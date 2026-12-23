#pragma once

#include <string>
#include <unordered_map>

// Numbers about the running game by name, e.g. "player.health". The HUD shows them, and
// post-processing effects can follow them, without knowing where they come from: the scene file only
// uses the names. Filled in every frame by the PlayState.
struct GameValues {
    std::unordered_map<std::string, float> numbers;
    std::string message; // the line of text for the player, empty if there is none

    // 0 for a name that doesn't exist (a key the player doesn't have)
    float get(const std::string& name) const {
        auto found = numbers.find(name);
        return found == numbers.end() ? 0.0f : found->second;
    }
};
