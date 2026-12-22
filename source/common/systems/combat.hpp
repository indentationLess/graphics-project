#pragma once

#include <random>

#include <glm/glm.hpp>

#include "../ecs/world.hpp"

// What the player's gun, the enemies and the projectiles have in common

// Hurts an entity, if it has a Health component. Removes it if it died and should disappear.
void damage_entity(World* world, Entity* entity, float damage);

// Shoots one bullet that hits at once. `axes` are the shooter's axes in world space: the shot goes
// along -Z, straying at most `spread` radians in a random direction.
void shoot_bullet(World* world, std::mt19937& random, glm::vec3 origin, const glm::mat3& axes,
                  float spread, float range, float damage, const Entity* shooter);
