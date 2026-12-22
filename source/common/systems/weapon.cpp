#include "weapon.hpp"

#include <stdio.h>
#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>

#include "../components/health.hpp"
#include "../components/light.hpp"
#include "../components/mesh-renderer.hpp"
#include "../components/player.hpp"
#include "collision.hpp"

void WeaponSystem::update(World* world, const Mouse& mouse, float delta_time) {
    for(Entity* entity : world->entities) {
        WeaponComponent* weapon = entity->get_component<WeaponComponent>();
        if(!weapon) continue;

        // The gun hangs on the camera, and the camera on the player's body
        Entity* camera = entity->parent;
        Entity* body = camera ? camera->parent : nullptr;
        PlayerComponent* player = body ? body->get_component<PlayerComponent>() : nullptr;

        weapon->cooldown = std::max(weapon->cooldown - delta_time, 0.0f);
        if(player && mouse.is_pressed(GLFW_MOUSE_BUTTON_LEFT) && weapon->cooldown == 0.0f) {
            bool needs_ammo = !weapon->ammo_type.empty();
            if(!needs_ammo || player->ammo[weapon->ammo_type] > 0) {
                if(needs_ammo) player->ammo[weapon->ammo_type]--;
                shoot(world, weapon, camera, body);
                weapon->cooldown = 1.0f / weapon->fire_rate;
                weapon->flash_left = weapon->flash_time;
                weapon->recoil = 1.0f;
            } else if(mouse.just_pressed(GLFW_MOUSE_BUTTON_LEFT)) {
                printf("Out of %s\n", weapon->ammo_type.c_str());
                fflush(stdout);
            }
        }
        animate(world, weapon, delta_time);
    }
}

void WeaponSystem::shoot(World* world, const WeaponComponent* weapon, const Entity* camera, const Entity* shooter) {
    glm::mat4 M = camera->get_model_matrix();
    glm::vec3 origin = glm::vec3(M * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));

    std::uniform_real_distribution<float> zero_to_one(0.0f, 1.0f);
    for(int i = 0; i < weapon->pellets; i++) {
        // A random point in a circle one unit in front of the camera. The square root spreads the
        // points evenly: without it they would crowd around the center.
        float distance = std::tan(weapon->spread) * std::sqrt(zero_to_one(random));
        float angle = zero_to_one(random) * glm::two_pi<float>();
        glm::vec4 aim = glm::vec4(distance * glm::cos(angle), distance * glm::sin(angle), -1.0f, 0.0f);

        RaycastHit hit = raycast(world, origin, glm::vec3(M * aim), weapon->range, shooter);
        HealthComponent* health = hit.entity ? hit.entity->get_component<HealthComponent>() : nullptr;
        if(!health) continue; // missed, or hit a wall
        health->take_damage(weapon->damage);
        if(health->is_dead() && health->remove_on_death) world->mark_for_removal(hit.entity);
    }
}

void WeaponSystem::animate(World* world, WeaponComponent* weapon, float delta_time) {
    // The flash is on in the frame of the shot, whatever the frame rate, so count down after showing it
    bool flashing = weapon->flash_left > 0.0f;
    weapon->flash_left -= delta_time;
    for(Entity* child : world->entities) {
        if(child->parent != weapon->owner || child->name != weapon->muzzle) continue;
        if(LightComponent* light = child->get_component<LightComponent>()) light->enabled = flashing;
        if(MeshRendererComponent* renderer = child->get_component<MeshRendererComponent>()) renderer->visible = flashing;
    }

    // Recoil, in the camera's axes: back (+Z) and turned up (around X). exp makes it ease home,
    // fast at first and then slower, the same way at any frame rate.
    Entity* gun = weapon->owner;
    gun->position = weapon->rest_position + glm::vec3(0.0f, 0.0f, weapon->recoil_distance * weapon->recoil);
    gun->rotation = euler_to_quaternion(glm::vec3(weapon->recoil_angle * weapon->recoil, 0.0f, 0.0f)) * weapon->rest_rotation;
    weapon->recoil *= std::exp(-8.0f * delta_time);
}
