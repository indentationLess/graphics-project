#include "enemy-ai.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include "../components/brain.hpp"
#include "../components/collider.hpp"
#include "../components/health.hpp"
#include "../components/player.hpp"
#include "../components/projectile.hpp"
#include "../components/sprite-renderer.hpp"
#include "combat.hpp"

static const glm::vec3 UP = glm::vec3(0.0f, 1.0f, 0.0f);
static const float WHISKER_LENGTH = 2.0f;  // world units
static const float WHISKER_HEIGHT = 0.4f;  // above the feet: low enough to feel the low crates
static const float ARRIVED = 1.0f;         // this near the remembered place, there is nothing left to look for

// The point enemies look for and aim at: the player's chest, halfway between the middle and the top
static glm::vec3 get_target_point(const Entity* player) {
    const ColliderComponent* collider = player->get_component<ColliderComponent>();
    if(!collider) return player->position + UP;
    AABB box = collider->get_world_box();
    return collider->get_center() + UP * (box.max.y - box.min.y) * 0.25f;
}

// The angle from where the entity looks to a point, counter-clockwise from above
static float get_bearing(const Entity* entity, glm::vec3 point) {
    glm::vec3 local = glm::inverse(entity->rotation) * (point - entity->position);
    return std::atan2(-local.x, -local.z);
}

// How far the body can go at this angle. Two rays, along its left and right side: a single one from
// the middle would miss corners that its shoulders get stuck on.
static float feel(const std::vector<RayTarget>& near_targets, const Entity* entity, const Entity* player, float angle) {
    const ColliderComponent* collider = entity->get_component<ColliderComponent>();
    float half_width = collider ? collider->size.x * 0.5f * 0.8f : 0.0f; // a bit less, to not touch walls it walks along
    glm::quat rotation = entity->rotation * glm::angleAxis(angle, UP);
    glm::vec3 direction = rotation * glm::vec3(0.0f, 0.0f, -1.0f);
    glm::vec3 right = rotation * glm::vec3(1.0f, 0.0f, 0.0f);
    float nearest = WHISKER_LENGTH;
    for(float side : {-half_width, half_width}) {
        RaycastHit hit = raycast(near_targets, entity->position + UP * WHISKER_HEIGHT + right * side, direction, WHISKER_LENGTH, entity);
        if(hit.entity && hit.entity != player) nearest = std::min(nearest, hit.distance); // the player is no obstacle
    }
    return nearest / WHISKER_LENGTH;
}

static void play(const Entity* entity, const char* animation) {
    if(SpriteRendererComponent* sprite = entity->get_component<SpriteRendererComponent>()) sprite->play(animation);
}

static bool is_animation_finished(const Entity* entity) {
    SpriteRendererComponent* sprite = entity->get_component<SpriteRendererComponent>();
    return !sprite || sprite->is_finished();
}

void EnemyAISystem::update(World* world, float delta_time) {
    if(delta_time <= 0.0f) return;
    // Collected first: throwing a projectile adds an entity, which would break a loop over world->entities
    std::vector<EnemyComponent*> enemies;
    Entity* player = nullptr;
    for(Entity* entity : world->entities) {
        if(EnemyComponent* enemy = entity->get_component<EnemyComponent>()) enemies.push_back(enemy);
        if(entity->get_component<PlayerComponent>()) player = entity;
    }
    // Nobody hunts a dead player
    HealthComponent* health = player ? player->get_component<HealthComponent>() : nullptr;
    if(health && health->is_dead()) player = nullptr;

    if(!enemies.empty()) ray_targets = find_ray_targets(world);
    for(EnemyComponent* enemy : enemies) update_enemy(world, enemy->owner, enemy, player, delta_time);
}

void EnemyAISystem::update_enemy(World* world, Entity* entity, EnemyComponent* enemy, Entity* player, float delta_time) {
    if(enemy->action == EnemyComponent::Action::DEAD) return; // a corpse
    float damage_taken = react_to_damage(entity, enemy, player);
    if(enemy->action == EnemyComponent::Action::DEAD) return;

    // It stands still unless its brain says otherwise below. Gravity always pulls.
    enemy->velocity = glm::vec3(0.0f, enemy->velocity.y - enemy->gravity * delta_time, 0.0f);
    enemy->action_time += delta_time;
    BrainInput input = sense(entity, enemy, player, delta_time);
    input.damage_taken = damage_taken;

    // An attack or a flinch has to finish before the brain is asked again
    if(enemy->action == EnemyComponent::Action::ATTACKING) {
        if(!enemy->has_fired && enemy->action_time >= enemy->attack_delay) {
            enemy->has_fired = true;
            if(player) attack(world, entity, enemy, player);
        }
        if(enemy->has_fired && is_animation_finished(entity)) enemy->start(EnemyComponent::Action::FREE);
    } else if(enemy->action == EnemyComponent::Action::IN_PAIN) {
        if(is_animation_finished(entity)) enemy->start(EnemyComponent::Action::FREE);
    }
    if(enemy->action != EnemyComponent::Action::FREE) return;

    BrainComponent* brain = entity->get_component<BrainComponent>();
    BrainOutput output;
    if(brain) output = brain->brain->think(input, delta_time);

    if(output.attack && input.can_attack) {
        enemy->start(EnemyComponent::Action::ATTACKING);
        enemy->cooldown = enemy->attack_cooldown;
        play(entity, "attack");
        return;
    }
    float turn = glm::clamp(output.turn, -1.0f, 1.0f) * enemy->turn_speed * delta_time;
    entity->rotation = glm::normalize(glm::angleAxis(turn, UP) * entity->rotation);

    glm::vec3 wish = glm::vec3(output.strafe, 0.0f, -output.forward);
    if(glm::length(wish) > 1.0f) wish = glm::normalize(wish); // diagonally is not faster
    glm::vec3 walk = entity->rotation * wish * enemy->move_speed;
    enemy->velocity.x = walk.x;
    enemy->velocity.z = walk.z;
    play(entity, glm::length(wish) > 0.1f ? "walk" : "idle");
}

float EnemyAISystem::react_to_damage(Entity* entity, EnemyComponent* enemy, const Entity* player) {
    HealthComponent* health = entity->get_component<HealthComponent>();
    if(!health) return 0.0f;
    float lost = enemy->last_health < 0.0f ? 0.0f : enemy->last_health - health->health;
    enemy->last_health = health->health;
    if(lost <= 0.0f) return 0.0f;

    if(health->is_dead()) {
        // Stays as a corpse: without its collider, nothing bumps into it or hits it
        enemy->start(EnemyComponent::Action::DEAD);
        enemy->velocity = glm::vec3(0.0f);
        play(entity, "death");
        entity->delete_component<ColliderComponent>();
        return lost;
    }
    // Being shot tells it where the player is, even from behind
    if(player) {
        enemy->target_known = true;
        enemy->last_seen = get_target_point(player);
        enemy->time_unseen = 0.0f;
    }
    // One flinch at a time, and not every hit, so it can't be held in place by shooting it
    std::uniform_real_distribution<float> zero_to_one(0.0f, 1.0f);
    if(enemy->action != EnemyComponent::Action::IN_PAIN && zero_to_one(random) < enemy->pain_chance) {
        enemy->start(EnemyComponent::Action::IN_PAIN); // this also cancels an attack that hasn't fired yet
        play(entity, "pain");
    }
    return lost;
}

BrainInput EnemyAISystem::sense(const Entity* entity, EnemyComponent* enemy, const Entity* player, float delta_time) {
    BrainInput input;
    if(HealthComponent* health = entity->get_component<HealthComponent>())
        input.health = health->max_health > 0.0f ? health->health / health->max_health : 0.0f;

    // Sight: near enough, in front of it, and nothing in between
    if(player) {
        glm::vec3 eye = entity->position + UP * enemy->eye_height, target = get_target_point(player);
        input.target_visible = glm::distance(eye, target) < enemy->sight_range &&
                               std::abs(get_bearing(entity, target)) < glm::half_pi<float>() &&
                               raycast(ray_targets, eye, target - eye, enemy->sight_range, entity).entity == player;
        if(input.target_visible) {
            enemy->target_known = true;
            enemy->last_seen = target;
            enemy->time_unseen = 0.0f;
        } else enemy->time_unseen += delta_time;
    }

    // Memory: it goes on to where it last saw the player, but not forever
    glm::vec3 offset = enemy->last_seen - entity->position;
    input.target_distance = glm::length(glm::vec2(offset.x, offset.z));
    if(!player || (!input.target_visible && (input.target_distance < ARRIVED || enemy->time_unseen > enemy->memory)))
        enemy->target_known = false;
    input.target_known = enemy->target_known;
    if(!input.target_known) return input; // it has nowhere to go, so it needs no whiskers

    input.target_bearing = get_bearing(entity, enemy->last_seen);
    enemy->cooldown = std::max(enemy->cooldown - delta_time, 0.0f);
    input.can_attack = input.target_visible && input.target_distance < enemy->attack_range && enemy->cooldown == 0.0f;

    // The whiskers only reach what is close by
    glm::vec3 reach = glm::vec3(WHISKER_LENGTH + 1.0f); // + 1 for the body's own width
    AABB area = {entity->position - reach, entity->position + reach};
    std::vector<RayTarget> near_targets;
    for(const RayTarget& target : ray_targets)
        if(boxes_overlap(area, target.box)) near_targets.push_back(target);
    for(int i = 0; i < WHISKER_COUNT; i++)
        input.whiskers[i] = feel(near_targets, entity, player, i * glm::two_pi<float>() / WHISKER_COUNT);
    return input;
}

void EnemyAISystem::attack(World* world, const Entity* entity, const EnemyComponent* enemy, const Entity* player) {
    glm::vec3 origin = entity->position + UP * enemy->eye_height;
    glm::vec3 direction = get_target_point(player) - origin;
    if(glm::length(direction) < 0.001f) return;
    direction = glm::normalize(direction);

    if(enemy->projectile.empty()) {
        // quatLookAt gives the rotation whose -Z axis is the direction (undefined for straight up or down)
        glm::vec3 up = std::abs(direction.y) > 0.99f ? glm::vec3(1.0f, 0.0f, 0.0f) : UP;
        glm::mat3 axes = glm::mat3_cast(glm::quatLookAt(direction, up));
        shoot_bullet(world, random, origin, axes, enemy->spread, enemy->sight_range, enemy->damage, entity);
        return;
    }
    Entity* thrown = world->spawn_prefab(enemy->projectile);
    ProjectileComponent* projectile = thrown ? thrown->get_component<ProjectileComponent>() : nullptr;
    if(!projectile) return;
    thrown->position = origin;
    projectile->direction = direction;
    projectile->shooter = entity;
}
