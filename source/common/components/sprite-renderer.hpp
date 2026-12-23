#pragma once

#include <stdio.h>
#include <map>
#include <string>

#include "../asset-loader.hpp"
#include "../ecs/component.hpp"

// A list of frames shown one after the other
struct SpriteAnimation {
    std::string frames;       // frame letters, e.g. "ABCD"
    float frame_time = 0.15f; // seconds per frame
    bool loop = true;         // false: stay on the last frame (a death)
};

// Draws the entity as a flat animated picture that always turns toward the camera but stays
// upright, like Doom's monsters. Which of the 8 pictures is shown depends on which side of the
// entity the camera is: the entity looks down its own -Z axis, like a camera.
// The entity's origin is between the character's feet. Its scale is ignored: pixelSize sets the size.
//
// Scene file:
//   { "type": "Sprite Renderer", "atlas": "poss", "material": "poss", "pixelSize": 0.03125,
//     "animation": "walk", "standing": true,
//     "animations": { "walk": { "frames": "ABCD", "frameTime": 0.15 },
//                     "death": { "frames": "HIJKL", "frameTime": 0.12, "loop": false } } }
struct SpriteRendererComponent : public Component {
    SpriteAtlas* atlas = nullptr;
    Material* material = nullptr; // a lit material whose shader is the "sprite" one
    float pixel_size = 1.0f / 32.0f; // world units per pixel
    bool standing = true; // lift pictures that reach below the origin onto the floor; false for flying things
    std::map<std::string, SpriteAnimation> animations;

    // State: the animation being played, and how long ago it started (kept by the SpriteAnimationSystem)
    std::string animation;
    float time = 0.0f;

    // Starts an animation, unless it is already the one playing
    void play(const std::string& name) {
        if(name == animation) return;
        animation = name;
        time = 0.0f;
    }

    const SpriteAnimation* get_animation() const {
        auto found = animations.find(animation);
        return found == animations.end() || found->second.frames.empty() ? nullptr : &found->second;
    }

    // True once an animation that doesn't loop has shown all its frames
    bool is_finished() const {
        const SpriteAnimation* current = get_animation();
        return !current || (!current->loop && time >= current->frame_time * current->frames.size());
    }

    // The letter of the frame to show now
    char get_frame() const {
        const SpriteAnimation* current = get_animation();
        if(!current) return 'A';
        size_t index = (size_t)(time / current->frame_time), count = current->frames.size();
        if(current->loop) index %= count;
        else if(index >= count) index = count - 1;
        return current->frames[index];
    }

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        if(data.contains("atlas")) atlas = AssetLoader<SpriteAtlas>::get(data["atlas"].get<std::string>());
        if(data.contains("material")) material = AssetLoader<Material>::get(data["material"].get<std::string>());
        pixel_size = data.value("pixelSize", pixel_size);
        standing = data.value("standing", standing);
        if(data.contains("animations")) {
            for(auto& [name, entry] : data["animations"].items()) {
                SpriteAnimation& target = animations[name];
                target.frames = entry.value("frames", "A");
                target.frame_time = entry.value("frameTime", target.frame_time);
                if(target.frame_time <= 0.0f) target.frame_time = 0.15f;
                target.loop = entry.value("loop", true);
                for(char frame : target.frames)
                    if(atlas && !atlas->get_view(frame, 0))
                        printf("Animation \"%s\" uses frame '%c', which the sprite doesn't have\n", name.c_str(), frame);
            }
        }
        animation = data.value("animation", animation);
        if(!animations.empty() && !get_animation()) printf("The sprite has no animation called \"%s\"\n", animation.c_str());
    }
};
