#pragma once

#include <stdio.h>
#include <string>

#include <glm/glm.hpp>

#include "../deserialize-utils.hpp"
#include "../ecs/component.hpp"
#include "../ecs/entity.hpp"

// An axis-aligned bounding box (AABB): its faces always line up with the world's X, Y and Z axes,
// so two corners describe it completely
struct AABB {
    glm::vec3 min = glm::vec3(0.0f), max = glm::vec3(0.0f);
};

// Two boxes overlap when they overlap on all three axes
inline bool boxes_overlap(const AABB& a, const AABB& b) {
    return a.min.x < b.max.x && a.max.x > b.min.x &&
           a.min.y < b.max.y && a.max.y > b.min.y &&
           a.min.z < b.max.z && a.max.z > b.min.z;
}

// Gives an entity a simple solid shape for the CollisionSystem and raycast().
// The shape sits at the entity's world position plus an offset. Its size is in WORLD units:
// the entity's rotation and scale do NOT change it (a box stays axis-aligned).
//
//   static:     never moves, and blocks the bodies (walls, floors, crates)
//   kinematic:  blocks the bodies too, but may be moved by a system (doors)
//   trigger:    blocks nothing, but reports the bodies inside it (pickups, the exit)
//   none:       a body: it moves and gets blocked, such as the player
//
// Scene file:
//   { "type": "Collider", "shape": "box", "size": [1, 2, 1], "static": true }
//   { "type": "Collider", "shape": "sphere", "radius": 0.5, "offset": [0, 0.5, 0], "trigger": true }
struct ColliderComponent : public Component {
    enum class Shape { BOX, SPHERE };

    Shape shape = Shape::BOX;
    glm::vec3 size = glm::vec3(1.0f);   // box only: the full width, height and depth
    float radius = 0.5f;                // sphere only
    glm::vec3 offset = glm::vec3(0.0f); // from the entity's origin to the shape's center, in world axes
    bool is_static = false;
    bool is_kinematic = false;
    bool is_trigger = false;

    bool is_body() const { return !is_static && !is_kinematic && !is_trigger; }

    // The shape's center in world space
    glm::vec3 get_center() const {
        return glm::vec3(owner->get_model_matrix() * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f)) + offset;
    }

    // The box in world space. For a sphere: the smallest box around it.
    AABB get_world_box() const {
        glm::vec3 center = get_center();
        glm::vec3 half_size = (shape == Shape::SPHERE) ? glm::vec3(radius) : size * 0.5f;
        return {center - half_size, center + half_size};
    }

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        std::string name = data.value("shape", "box");
        if(name == "sphere") shape = Shape::SPHERE;
        else if(name == "box") shape = Shape::BOX;
        else printf("Unknown collider shape \"%s\", using \"box\"\n", name.c_str());

        size = read_vec3(data, "size", size);
        radius = data.value("radius", radius);
        offset = read_vec3(data, "offset", offset);
        is_static = data.value("static", is_static);
        is_kinematic = data.value("kinematic", is_kinematic);
        is_trigger = data.value("trigger", is_trigger);
    }
};
