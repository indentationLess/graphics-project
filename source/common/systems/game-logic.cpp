#include "game-logic.hpp"

#include <stdio.h>

#include "../components/exit.hpp"
#include "../components/health.hpp"
#include "../components/player.hpp"

GameResult GameLogicSystem::update(World* world, const std::vector<TriggerEvent>& trigger_events, float delta_time) {
    // Lost: a moment after dying, so the player sees what happened. The dead collect nothing.
    for(Entity* entity : world->entities) {
        PlayerComponent* player = entity->get_component<PlayerComponent>();
        HealthComponent* health = entity->get_component<HealthComponent>();
        if(!player || !health || !health->is_dead()) continue;
        player->time_dead += delta_time;
        return player->time_dead >= player->death_delay ? GameResult::LOST : GameResult::PLAYING;
    }

    for(const TriggerEvent& event : trigger_events) {
        PickupComponent* pickup = event.trigger->get_component<PickupComponent>();
        if(!pickup || !event.other->get_component<PlayerComponent>()) continue; // only the player collects
        // The entity is deleted at the end of the frame, so it can't be collected twice
        if(collect(pickup, event.other)) world->mark_for_removal(event.trigger);
    }
    return try_exit(world, trigger_events) ? GameResult::WON : GameResult::PLAYING;
}

bool GameLogicSystem::try_exit(World* world, const std::vector<TriggerEvent>& trigger_events) {
    for(Entity* entity : world->entities) {
        ExitComponent* exit = entity->get_component<ExitComponent>();
        if(!exit) continue;
        const PlayerComponent* player = nullptr; // the one touching this exit
        for(const TriggerEvent& event : trigger_events)
            if(event.trigger == entity && !player) player = event.other->get_component<PlayerComponent>();

        if(player && (exit->required_key.empty() || player->has_key(exit->required_key))) return true;
        if(player && !exit->was_touched) {
            printf("You need the %s keycard to leave\n", exit->required_key.c_str());
            fflush(stdout);
        }
        exit->was_touched = player != nullptr;
    }
    return false;
}

bool GameLogicSystem::collect(const PickupComponent* pickup, Entity* player_entity) {
    PlayerComponent* player = player_entity->get_component<PlayerComponent>();
    HealthComponent* health = player_entity->get_component<HealthComponent>();
    switch(pickup->kind) {
        case PickupComponent::Kind::HEALTH:
            if(!health || health->health >= health->max_health) return false;
            health->health = std::min(health->health + pickup->amount, health->max_health);
            printf("Picked up %d health\n", pickup->amount);
            break;
        case PickupComponent::Kind::ARMOR:
            if(!health || health->armor >= health->max_armor) return false;
            health->armor = std::min(health->armor + pickup->amount, health->max_armor);
            printf("Picked up %d armor\n", pickup->amount);
            break;
        case PickupComponent::Kind::AMMO:
            player->ammo[pickup->name] += pickup->amount;
            printf("Picked up %d %s\n", pickup->amount, pickup->name.c_str());
            break;
        case PickupComponent::Kind::KEY:
            if(player->has_key(pickup->name)) return false;
            player->keys.push_back(pickup->name);
            printf("Picked up the %s keycard\n", pickup->name.c_str());
            break;
    }
    fflush(stdout); // these messages move to the screen with the HUD
    return true;
}
