#include "play-state.hpp"

#include <stdio.h>

#include "../common/asset-loader.hpp"
#include "../common/components/camera.hpp"
#include "../common/components/health.hpp"
#include "../common/components/player.hpp"
#include "../common/level-builder.hpp"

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
    world.prefabs = scene["prefabs"];
    world.deserialize(scene["world"]);
    // One texture pixel is one Doom unit; this is how big that is in the world
    float meters_per_doom_unit = scene.value("metersPerDoomUnit", 1.0f / 32.0f);
    LevelBuilder level_builder;
    level_builder.build(&world, scene["level"], meters_per_doom_unit);
    printf("Loaded %zu entities\n", world.entities.size());

    renderer.initialize(scene["renderer"]);
    hud_renderer.initialize(scene["hud"]);
    player_controller.setup(application);
    camera_controller.setup(application->window);
    collision_system.build_grid(&world);
}

void PlayState::on_draw(float delta_time) {
    // Systems: the controllers (the player's only chooses a velocity), then everything with a
    // Movement component, the enemies (which also only choose a velocity) and the doors, then collision,
    // which moves the player and the enemies and stops them at walls, then the rules for what the player
    // touched, the projectiles, and last the weapon, which shoots from where the camera ended up
    player_controller.update(&world, delta_time);
    camera_controller.update(&world, delta_time);
    movement_system.update(&world, delta_time);
    enemy_ai_system.update(&world, delta_time);
    door_system.update(&world, application->keyboard, delta_time);
    collision_system.update(&world, delta_time);
    GameResult result = game_logic_system.update(&world, collision_system.trigger_events, delta_time);
    if(result == GameResult::WON) show_screen("win");
    if(result == GameResult::LOST) show_screen("game-over");
    projectile_system.update(&world, delta_time);
    weapon_system.update(&world, application->mouse, delta_time);
    sprite_animation_system.update(&world, delta_time);
    if(application->keyboard.just_pressed(GLFW_KEY_P)) print_debug_info();

    glm::ivec2 size = application->get_framebuffer_size();
    if(size.x > 0 && size.y > 0) { // 0 while minimized: nothing to draw into
        renderer.game_values = get_game_values();
        renderer.render(&world, size);
        hud_renderer.render(renderer.game_values, size); // after the effects, so it stays sharp
    }

    if(!world.marked_for_removal.empty()) {
        world.delete_marked_entities();
        collision_system.build_grid(&world); // a deleted crate must not leave an invisible wall
    }
}

GameValues PlayState::get_game_values() {
    GameValues values;
    Entity* entity = find_player_entity(world);
    if(!entity) return values;
    PlayerComponent* player = entity->get_component<PlayerComponent>();
    HealthComponent* health = entity->get_component<HealthComponent>();
    values.numbers["player.alive"] = !health || !health->is_dead();
    if(health) {
        values.numbers["player.health"] = health->health;
        values.numbers["player.armor"] = health->armor;
    }
    values.numbers["player.damage_flash"] = player->damage_flash;
    for(auto& [type, count] : player->ammo) values.numbers["player.ammo." + type] = (float)count;
    for(const std::string& key : player->keys) values.numbers["player.key." + key] = 1.0f;
    if(player->message_time > 0.0f) values.message = player->message;
    return values;
}

bool PlayState::show_screen(const std::string& screen) {
    if(!application->config.contains("screens") || !application->config["screens"].contains(screen)) return false;
    application->change_state(screen);
    return true;
}

bool PlayState::on_escape() {
    return show_screen("menu");
}

void PlayState::print_debug_info() {
    Entity* camera = find_camera_entity(world);
    if(!camera) return;
    // The center of the screen is straight ahead of the camera: its origin and its -Z axis
    glm::mat4 M = camera->get_model_matrix();
    glm::vec3 origin = glm::vec3(M * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
    glm::vec3 direction = glm::vec3(M * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f));
    RaycastHit hit = raycast(&world, origin, direction, 100.0f, find_player_entity(world));
    if(hit.entity) {
        printf("Looking at \"%s\", %.2f away, at (%.2f, %.2f, %.2f)\n", hit.entity->name.c_str(),
               hit.distance, hit.point.x, hit.point.y, hit.point.z);
        if(HealthComponent* health = hit.entity->get_component<HealthComponent>())
            printf("  it has %g health\n", health->health);
    } else printf("Looking at nothing\n");

    for(const TriggerEvent& event : collision_system.trigger_events)
        printf("\"%s\" is inside the trigger \"%s\"\n", event.other->name.c_str(), event.trigger->name.c_str());
    if(Entity* player = find_player_entity(world)) {
        if(HealthComponent* health = player->get_component<HealthComponent>())
            printf("Health %g, armor %g\n", health->health, health->armor);
        PlayerComponent* inventory = player->get_component<PlayerComponent>();
        for(auto& [type, count] : inventory->ammo) printf("%s: %d\n", type.c_str(), count);
        for(const std::string& key : inventory->keys) printf("%s keycard\n", key.c_str());
    }
    fflush(stdout); // show it now, even when the output goes to a file
}

void PlayState::on_destroy() {
    // Give the cursor back, then entities first (their components point to assets), then the assets
    player_controller.exit();
    camera_controller.exit();
    collision_system.clear();
    renderer.destroy();
    hud_renderer.destroy();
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
