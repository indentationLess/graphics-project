#include "game-logic.hpp"

#include <cmath>
#include <string>

#include "../components/exit.hpp"
#include "../components/health.hpp"
#include "../components/player.hpp"

GameResult GameLogicSystem::update(World* world, const std::vector<TriggerEvent>& trigger_events, float delta_time) {
    // The player's own state, and losing: a moment after dying, so the player sees what happened.
    // The dead collect nothing.
    for(Entity* entity : world->entities) {
        PlayerComponent* player = entity->get_component<PlayerComponent>();
        HealthComponent* health = entity->get_component<HealthComponent>();
        if(!player) continue;
        // The red flash and the message fade away. Staying red after dying is on purpose.
        bool dead = health && health->is_dead();
        if(!dead) player->damage_flash *= std::exp(-3.0f * delta_time); // the same at any frame rate
        player->message_time -= delta_time;
        if(!dead) continue;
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
        PlayerComponent* player = nullptr; // the one touching this exit
        for(const TriggerEvent& event : trigger_events)
            if(event.trigger == entity && !player) player = event.other->get_component<PlayerComponent>();

        if(player && (exit->required_key.empty() || player->has_key(exit->required_key))) return true;
        if(player && !exit->was_touched) player->show_message("You need the " + exit->required_key + " keycard to leave");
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
            player->show_message("Picked up " + std::to_string(pickup->amount) + " health");
            break;
        case PickupComponent::Kind::ARMOR:
            if(!health || health->armor >= health->max_armor) return false;
            health->armor = std::min(health->armor + pickup->amount, health->max_armor);
            player->show_message("Picked up " + std::to_string(pickup->amount) + " armor");
            break;
        case PickupComponent::Kind::AMMO:
            player->ammo[pickup->name] += pickup->amount;
            player->show_message("Picked up " + std::to_string(pickup->amount) + " " + pickup->name);
            break;
        case PickupComponent::Kind::KEY:
            if(player->has_key(pickup->name)) return false;
            player->keys.push_back(pickup->name);
            player->show_message("Picked up the " + pickup->name + " keycard");
            break;
    }
    return true;
}
