#include "play-state.hpp"

#include <stdio.h>

#include "../common/asset-loader.hpp"
#include "../common/components/camera.hpp"
#include "../common/components/player.hpp"

// The entity holding the first camera in the world (the one the renderer uses), or null
static Entity* find_camera_entity(World& world) {
    for(Entity* entity : world.entities)
        if(entity->get_component<CameraComponent>()) return entity;
    return nullptr;
}

// The player's body, or null in a scene that uses the free camera
static Entity* find_player_entity(World& world) {
    for(Entity* entity : world.entities)
        if(entity->get_component<PlayerComponent>()) return entity;
    return nullptr;
}

void PlayState::on_initialize() {
    nlohmann::json scene = application->get_scene_config();

    // Assets first: the components look their mesh/material up by name while being deserialized
    deserialize_all_assets(scene["assets"]);
    world.deserialize(scene["world"]);
    printf("Loaded %zu entities\n", world.entities.size());

    renderer.initialize(scene["renderer"]);
    player_controller.setup(application);
    camera_controller.setup(application->window);
}

void PlayState::on_draw(float delta_time) {
    // Systems: move the player or the free camera, then everything with a Movement component
    player_controller.update(&world, delta_time);
    camera_controller.update(&world, delta_time);
    movement_system.update(&world, delta_time);

    glm::ivec2 size = application->get_framebuffer_size();
    if(size.x > 0 && size.y > 0) // 0 while minimized: nothing to draw into
        renderer.render(&world, size);

    world.delete_marked_entities();
}

void PlayState::on_destroy() {
    // Give the cursor back, then entities first (their components point to assets), then the assets
    player_controller.exit();
    camera_controller.exit();
    renderer.destroy();
    world.clear();
    clear_all_assets();
}

void PlayState::on_reload() {
    // Remember where the camera was (its transform relative to its parent)
    Entity* camera = find_camera_entity(world);
    bool had_camera = camera != nullptr;
    glm::vec3 position;
    glm::quat rotation;
    if(had_camera) {
        position = camera->position;
        rotation = camera->rotation;
    }

    // With a player, the camera only holds the tilt: the place and the heading are the body's
    Entity* player = find_player_entity(world);
    bool had_player = player != nullptr;
    glm::vec3 player_position;
    glm::quat player_rotation;
    if(had_player) {
        player_position = player->position;
        player_rotation = player->rotation;
    }

    on_destroy();
    on_initialize();

    // If the file switched between the player and the free camera, the old camera transform was
    // relative to something else, so the new scene starts from its own
    player = find_player_entity(world);
    if(had_player != (player != nullptr)) return;
    if(player) {
        player->position = player_position;
        player->rotation = player_rotation;
    }

    camera = find_camera_entity(world);
    if(had_camera && camera) {
        camera->position = position;
        camera->rotation = rotation;
    }
}
