#include "door.hpp"

#include <stdio.h>
#include <algorithm>
#include <vector>

#include "../components/collider.hpp"
#include "../components/door.hpp"
#include "../components/player.hpp"

// Does the box, made bigger by `margin` on its four sides (not up or down), overlap the other one?
static bool is_near(AABB box, const AABB& other, float margin) {
    box.min -= glm::vec3(margin, 0.0f, margin);
    box.max += glm::vec3(margin, 0.0f, margin);
    return boxes_overlap(box, other);
}

void DoorSystem::update(World* world, const Keyboard& keyboard, float delta_time) {
    // Everybody a door can react to: the moving bodies, and the player among them
    std::vector<AABB> bodies;
    const PlayerComponent* player = nullptr;
    AABB player_box;
    for(Entity* entity : world->entities) {
        ColliderComponent* collider = entity->get_component<ColliderComponent>();
        if(!collider || !collider->is_body()) continue;
        bodies.push_back(collider->get_world_box());
        if(!player) {
            player = entity->get_component<PlayerComponent>();
            if(player) player_box = bodies.back();
        }
    }
    bool use_pressed = keyboard.just_pressed(GLFW_KEY_E);

    for(Entity* entity : world->entities) {
        DoorComponent* door = entity->get_component<DoorComponent>();
        ColliderComponent* collider = entity->get_component<ColliderComponent>();
        if(!door || !collider) continue;

        // 1. Who is there? Measured from where the door is when closed, wherever it is now.
        glm::vec3 moved = entity->position - door->closed_position;
        AABB doorway = collider->get_world_box();
        doorway.min -= moved;
        doorway.max -= moved;
        bool somebody_near = false, somebody_inside = false;
        for(const AABB& body : bodies) {
            if(is_near(doorway, body, door->open_distance)) somebody_near = true;
            if(is_near(doorway, body, 0.1f)) somebody_inside = true;
        }

        // 2. Should it open, or stay open?
        bool locked = !door->required_key.empty();
        bool open = !locked && somebody_near;
        if(locked && use_pressed && player && is_near(doorway, player_box, door->open_distance)) {
            if(player->has_key(door->required_key)) open = true;
            else if(door->state == DoorComponent::DoorState::CLOSED) {
                printf("You need the %s keycard\n", door->required_key.c_str());
                fflush(stdout);
            }
        }
        // Not while closed: leaning on a locked door must not open it
        if(somebody_inside && door->state != DoorComponent::DoorState::CLOSED) open = true;

        if(open) {
            door->open_time = 0.0f;
            if(door->state != DoorComponent::DoorState::OPEN) door->state = DoorComponent::DoorState::OPENING;
        }

        // 3. Move. The speed is in units per second, openness goes from 0 to 1 over the whole way.
        float way = glm::length(door->open_offset);
        float step = way > 0.0f ? door->speed * delta_time / way : 1.0f;
        switch(door->state) {
            case DoorComponent::DoorState::OPENING:
                door->openness = std::min(door->openness + step, 1.0f);
                if(door->openness == 1.0f) door->state = DoorComponent::DoorState::OPEN;
                break;
            case DoorComponent::DoorState::OPEN:
                door->open_time += delta_time;
                if(door->open_time > door->close_delay) door->state = DoorComponent::DoorState::CLOSING;
                break;
            case DoorComponent::DoorState::CLOSING:
                door->openness = std::max(door->openness - step, 0.0f);
                if(door->openness == 0.0f) door->state = DoorComponent::DoorState::CLOSED;
                break;
            case DoorComponent::DoorState::CLOSED:
                break;
        }
        entity->position = door->closed_position + door->open_offset * door->openness;
    }
}
