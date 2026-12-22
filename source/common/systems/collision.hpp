#pragma once

#include <stdint.h>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>

#include "../components/collider.hpp"
#include "../ecs/world.hpp"

// `other` (a moving body) is inside `trigger` during this frame
struct TriggerEvent {
    Entity* trigger;
    Entity* other;
};

// Moves the bodies that have a velocity (for now: the player) and stops them at static
// and kinematic colliders. Runs after the controllers, which only choose the velocity, and after
// the systems that move kinematic colliders (doors).
struct CollisionSystem {
    // Who is inside which trigger, found again every frame. Game logic reads this after update().
    std::vector<TriggerEvent> trigger_events;

    // Collects the static colliders. Call after loading a scene, and again whenever a static
    // collider is added, moved or deleted: update() uses the positions stored here.
    void build_grid(World* world);

    // Call EVERY frame with delta_time
    void update(World* world, float delta_time);

    // Forgets everything (call when leaving the scene)
    void clear() {
        grid.clear();
        kinematic_boxes.clear();
        trigger_events.clear();
    }

private:
    // The static boxes, sorted into square cells seen from above (X and Z). A moving body only
    // tests the boxes in the cells it touches instead of every wall in the level.
    // A box that covers several cells is stored in each of them.
    static constexpr float CELL_SIZE = 2.0f;
    std::unordered_map<uint64_t, std::vector<AABB>> grid;
    // The kinematic boxes move, so they are not in the grid: they are read again every frame.
    // There are only a few (doors), so every body simply tests all of them.
    std::vector<AABB> kinematic_boxes;

    // Moves the body by velocity * delta_time, one axis at a time, zeroing the velocity on every
    // axis that was blocked. Returns true if it landed on something.
    bool move_body(Entity* body, const ColliderComponent* collider, glm::vec3& velocity, float delta_time);
    // How much of `distance` (signed) the box can move along one axis (0 = X, 1 = Y, 2 = Z)
    // before it touches a static or kinematic box
    float limit_distance(const AABB& box, int axis, float distance) const;
    void find_trigger_events(World* world);
};

// What a ray hit first. entity is null if it hit nothing.
struct RaycastHit {
    Entity* entity = nullptr;
    glm::vec3 point = glm::vec3(0.0f);
    float distance = 0.0f; // from the ray's origin, in world units
};

// Finds the nearest collider along a ray: hitscan weapons, line of sight, "what am I looking at".
// Tests every static and moving collider except triggers and the entity `ignore` (usually the
// one that is shooting). `direction` doesn't have to be normalized.
RaycastHit raycast(World* world, glm::vec3 origin, glm::vec3 direction, float max_distance,
                   const Entity* ignore = nullptr);
