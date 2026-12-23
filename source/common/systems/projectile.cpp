#include "projectile.hpp"

#include "../components/projectile.hpp"
#include "../components/sprite-renderer.hpp"
#include "collision.hpp"
#include "combat.hpp"

void ProjectileSystem::update(World* world, float delta_time) {
    for(Entity* entity : world->entities) {
        ProjectileComponent* projectile = entity->get_component<ProjectileComponent>();
        if(!projectile) continue;
        SpriteRendererComponent* sprite = entity->get_component<SpriteRendererComponent>();

        if(projectile->exploding) {
            if(!sprite || sprite->is_finished()) world->mark_for_removal(entity);
            continue;
        }
        projectile->lifetime -= delta_time;
        if(projectile->lifetime <= 0.0f) {
            world->mark_for_removal(entity);
            continue;
        }

        // Look along this frame's whole step, so a fast projectile can't jump over a thin wall
        float step = projectile->speed * delta_time;
        RaycastHit hit = raycast(world, entity->position, projectile->direction, step, projectile->shooter);
        if(!hit.entity) {
            entity->position += projectile->direction * step;
            continue;
        }
        entity->position = hit.point - projectile->direction * 0.1f; // just in front, or the wall would hide it
        projectile->exploding = true;
        if(sprite) sprite->play("explode");
        damage_entity(world, hit.entity, projectile->damage);
    }
}
