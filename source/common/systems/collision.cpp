#include "collision.hpp"

#include <stdio.h>
#include <algorithm>
#include <cmath>
#include <utility>

#include "../components/enemy.hpp"
#include "../components/player.hpp"

// Positions are rounded, so a body resting against a wall may be a hair inside it.
// Overlaps smaller than this (1 mm) count as touching, not as being inside.
static const float TOLERANCE = 0.001f;

static int get_cell(float coordinate, float cell_size) {
    return (int)std::floor(coordinate / cell_size);
}

// Packs a cell's two indices into one number, to use as the map's key
static uint64_t get_cell_key(int x, int z) {
    return ((uint64_t)(uint32_t)x << 32) | (uint32_t)z;
}

void CollisionSystem::build_grid(World* world) {
    clear();
    for(Entity* entity : world->entities) {
        ColliderComponent* collider = entity->get_component<ColliderComponent>();
        if(entity->get_component<PlayerComponent>() && !collider)
            printf("The player \"%s\" has no Collider, so it will fall through the floor\n", entity->name.c_str());
        if(!collider || !collider->is_static || collider->is_kinematic || collider->is_trigger) continue;

        AABB box = collider->get_world_box();
        for(int x = get_cell(box.min.x, CELL_SIZE); x <= get_cell(box.max.x, CELL_SIZE); x++)
            for(int z = get_cell(box.min.z, CELL_SIZE); z <= get_cell(box.max.z, CELL_SIZE); z++)
                grid[get_cell_key(x, z)].push_back(box);
    }
}

void CollisionSystem::update(World* world, float delta_time) {
    // delta_time is 0 right after loading: nothing moves, and on_ground must not change
    if(delta_time > 0.0f) {
        find_moving_boxes(world);
        for(Entity* entity : world->entities) {
            PlayerComponent* player = entity->get_component<PlayerComponent>();
            EnemyComponent* enemy = entity->get_component<EnemyComponent>();
            if(enemy && enemy->action == EnemyComponent::Action::DEAD) continue; // a corpse stays where it is
            if(!player && !enemy) continue;
            bool on_ground = move_body(entity, entity->get_component<ColliderComponent>(),
                                       player ? player->velocity : enemy->velocity, delta_time);
            if(player) player->on_ground = on_ground;
            for(MovingBox& moving : moving_boxes) // the next bodies must see where this one is now
                if(moving.entity == entity) moving.box = entity->get_component<ColliderComponent>()->get_world_box();
        }
    }
    find_trigger_events(world);
}

void CollisionSystem::find_moving_boxes(World* world) {
    moving_boxes.clear();
    for(Entity* entity : world->entities) {
        ColliderComponent* collider = entity->get_component<ColliderComponent>();
        if(!collider || collider->is_trigger) continue;
        if(collider->is_kinematic || collider->is_body()) moving_boxes.push_back({entity, collider->get_world_box()});
    }
}

bool CollisionSystem::move_body(Entity* body, const ColliderComponent* collider, glm::vec3& velocity, float delta_time) {
    // The body is a root entity, so its position is already in world space
    if(!collider) {
        body->position += velocity * delta_time;
        return false;
    }

    bool on_ground = false;
    // One axis at a time: a wall in the way of X stops only X, so the Z part of the movement
    // still happens, and the body slides along the wall. Y goes last, to land where it ended up.
    const int axes[3] = {0, 2, 1};
    for(int axis : axes) {
        float distance = velocity[axis] * delta_time;
        if(distance == 0.0f) continue;
        float allowed = limit_distance(body, collider->get_world_box(), axis, distance);
        body->position[axis] += allowed;
        if(allowed != distance) {
            if(axis == 1 && velocity.y < 0.0f) on_ground = true; // stopped while falling
            velocity[axis] = 0.0f;
        }
    }
    return on_ground;
}

// Shortens `allowed`, the distance the box moves along the axis, if the wall is in the way
static void stop_at_wall(const AABB& box, const AABB& wall, int axis, float& allowed) {
    // Not in line with the wall on the other two axes: we pass beside it
    for(int side : {(axis + 1) % 3, (axis + 2) % 3})
        if(box.max[side] <= wall.min[side] + TOLERANCE || box.min[side] >= wall.max[side] - TOLERANCE) return;

    // The gap between our front face and the wall's near face. A negative gap means the
    // wall is behind us, or we are already inside it (then it lets us walk out).
    if(allowed > 0.0f) {
        float gap = wall.min[axis] - box.max[axis];
        if(gap >= -TOLERANCE) allowed = std::min(allowed, std::max(gap, 0.0f));
    } else {
        float gap = box.min[axis] - wall.max[axis];
        if(gap >= -TOLERANCE) allowed = std::max(allowed, -std::max(gap, 0.0f));
    }
}

float CollisionSystem::limit_distance(const Entity* body, const AABB& box, int axis, float distance) const {
    // The space the box passes through: the box, stretched by the movement
    AABB swept = box;
    if(distance > 0.0f) swept.max[axis] += distance;
    else swept.min[axis] += distance;

    float allowed = distance;
    for(int x = get_cell(swept.min.x, CELL_SIZE); x <= get_cell(swept.max.x, CELL_SIZE); x++) {
        for(int z = get_cell(swept.min.z, CELL_SIZE); z <= get_cell(swept.max.z, CELL_SIZE); z++) {
            auto cell = grid.find(get_cell_key(x, z));
            if(cell == grid.end()) continue;
            for(const AABB& wall : cell->second) stop_at_wall(box, wall, axis, allowed);
        }
    }
    for(const MovingBox& moving : moving_boxes)
        if(moving.entity != body) stop_at_wall(box, moving.box, axis, allowed);
    return allowed;
}

// Do the two shapes overlap?
static bool overlaps(const ColliderComponent* first, const ColliderComponent* second) {
    bool first_is_sphere = first->shape == ColliderComponent::Shape::SPHERE;
    bool second_is_sphere = second->shape == ColliderComponent::Shape::SPHERE;

    // Two spheres: their centers are closer than the two radii together
    if(first_is_sphere && second_is_sphere)
        return glm::distance(first->get_center(), second->get_center()) < first->radius + second->radius;

    if(!first_is_sphere && !second_is_sphere)
        return boxes_overlap(first->get_world_box(), second->get_world_box());

    // A sphere and a box: the box's nearest point to the center is within the radius
    const ColliderComponent* sphere = first_is_sphere ? first : second;
    AABB box = (first_is_sphere ? second : first)->get_world_box();
    glm::vec3 center = sphere->get_center();
    glm::vec3 nearest = glm::clamp(center, box.min, box.max);
    return glm::distance(center, nearest) < sphere->radius;
}

void CollisionSystem::find_trigger_events(World* world) {
    trigger_events.clear();
    std::vector<ColliderComponent*> triggers, bodies;
    for(Entity* entity : world->entities) {
        ColliderComponent* collider = entity->get_component<ColliderComponent>();
        if(!collider) continue;
        if(collider->is_trigger) triggers.push_back(collider);
        else if(collider->is_body()) bodies.push_back(collider);
    }
    for(ColliderComponent* trigger : triggers)
        for(ColliderComponent* body : bodies)
            if(overlaps(trigger, body)) trigger_events.push_back({trigger->owner, body->owner});
}

// Slab test: a box is where three "slabs" (the space between two opposite faces) overlap.
// The ray is inside each slab between two distances; it hits the box if there is a moment when
// it is inside all three. `direction` is normalized. A ray that starts inside hits at distance 0.
static bool ray_hits_box(glm::vec3 origin, glm::vec3 direction, const AABB& box, float& distance) {
    float enter = 0.0f, exit = INFINITY;
    for(int axis = 0; axis < 3; axis++) {
        if(direction[axis] == 0.0f) {
            // Parallel to this slab: always inside it, or never
            if(origin[axis] < box.min[axis] || origin[axis] > box.max[axis]) return false;
            continue;
        }
        float first = (box.min[axis] - origin[axis]) / direction[axis];
        float second = (box.max[axis] - origin[axis]) / direction[axis];
        if(first > second) std::swap(first, second);
        enter = std::max(enter, first);
        exit = std::min(exit, second);
    }
    distance = enter;
    return enter <= exit;
}

// `direction` is normalized. A ray that starts inside hits at distance 0.
static bool ray_hits_sphere(glm::vec3 origin, glm::vec3 direction, glm::vec3 center, float radius, float& distance) {
    glm::vec3 to_center = center - origin;
    distance = 0.0f;
    if(glm::length(to_center) <= radius) return true;

    // Walk along the ray to the point nearest to the center...
    float along = glm::dot(to_center, direction);
    if(along < 0.0f) return false; // the sphere is behind the ray
    float miss = glm::length(to_center - direction * along); // ...which is this far from it
    if(miss > radius) return false;
    // ...then step back to the surface (Pythagoras)
    distance = along - std::sqrt(radius * radius - miss * miss);
    return true;
}

std::vector<RayTarget> find_ray_targets(World* world) {
    std::vector<RayTarget> targets;
    for(Entity* entity : world->entities) {
        ColliderComponent* collider = entity->get_component<ColliderComponent>();
        if(!collider || collider->is_trigger) continue;
        RayTarget target;
        target.entity = entity;
        target.box = collider->get_world_box();
        target.is_sphere = collider->shape == ColliderComponent::Shape::SPHERE;
        target.center = collider->get_center();
        target.radius = collider->radius;
        targets.push_back(target);
    }
    return targets;
}

RaycastHit raycast(const std::vector<RayTarget>& targets, glm::vec3 origin, glm::vec3 direction, float max_distance, const Entity* ignore) {
    RaycastHit nearest;
    if(glm::length(direction) == 0.0f) return nearest;
    direction = glm::normalize(direction);

    for(const RayTarget& target : targets) {
        if(target.entity == ignore) continue;
        float distance;
        bool hit = target.is_sphere ? ray_hits_sphere(origin, direction, target.center, target.radius, distance)
                                    : ray_hits_box(origin, direction, target.box, distance);
        if(!hit || distance > max_distance) continue;
        if(nearest.entity && distance >= nearest.distance) continue;
        nearest.entity = target.entity;
        nearest.distance = distance;
        nearest.point = origin + direction * distance;
    }
    return nearest;
}

RaycastHit raycast(World* world, glm::vec3 origin, glm::vec3 direction, float max_distance, const Entity* ignore) {
    return raycast(find_ray_targets(world), origin, direction, max_distance, ignore);
}
