#include "combat.hpp"

#include <stdio.h>
#include <cmath>

#include <glm/gtc/constants.hpp>

#include "../components/health.hpp"
#include "../components/player.hpp"
#include "collision.hpp"

void damage_entity(World* world, Entity* entity, float damage) {
    HealthComponent* health = entity ? entity->get_component<HealthComponent>() : nullptr;
    if(!health || health->is_dead()) return; // a wall, or already dead
    health->take_damage(damage);
    if(health->is_dead() && health->remove_on_death) world->mark_for_removal(entity);

    if(entity->get_component<PlayerComponent>()) {
        if(health->is_dead()) printf("You died\n");
        else printf("You were hit: health %.0f, armor %.0f\n", health->health, health->armor);
        fflush(stdout); // these messages move to the screen with the HUD
    }
}

void shoot_bullet(World* world, std::mt19937& random, glm::vec3 origin, const glm::mat3& axes,
                  float spread, float range, float damage, const Entity* shooter) {
    // A random point in a circle one unit in front of the shooter. The square root spreads the
    // points evenly: without it they would crowd around the center.
    std::uniform_real_distribution<float> zero_to_one(0.0f, 1.0f);
    float distance = std::tan(spread) * std::sqrt(zero_to_one(random));
    float angle = zero_to_one(random) * glm::two_pi<float>();
    glm::vec3 aim = glm::vec3(distance * glm::cos(angle), distance * glm::sin(angle), -1.0f);
    damage_entity(world, raycast(world, origin, axes * aim, range, shooter).entity, damage);
}
