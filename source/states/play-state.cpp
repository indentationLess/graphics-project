#include "play-state.hpp"

#include <stdio.h>

#include "../common/asset-loader.hpp"
#include "../common/components/camera.hpp"

// The entity holding the first camera in the world (the one the renderer uses), or null
static Entity* find_camera_entity(World& world) {
    for(Entity* entity : world.entities)
        if(entity->get_component<CameraComponent>()) return entity;
    return nullptr;
}

void PlayState::on_initialize() {
    nlohmann::json scene = application->get_scene_config();

    // Assets first: the components look their mesh/material up by name while being deserialized
    deserialize_all_assets(scene["assets"]);
    world.deserialize(scene["world"]);
    printf("Loaded %zu entities\n", world.entities.size());

    renderer.initialize(scene["renderer"]);
    camera_controller.setup(application->window);
}

void PlayState::on_draw(float delta_time) {
    // Systems: move the camera, then everything with a Movement component
    camera_controller.update(&world, delta_time);
    movement_system.update(&world, delta_time);

    glm::ivec2 size = application->get_framebuffer_size();
    if(size.x > 0 && size.y > 0) // 0 while minimized: nothing to draw into
        renderer.render(&world, size);

    world.delete_marked_entities();
}

void PlayState::on_destroy() {
    // Give the cursor back, then entities first (their components point to assets), then the assets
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

    on_destroy();
    on_initialize();

    camera = find_camera_entity(world);
    if(had_camera && camera) {
        camera->position = position;
        camera->rotation = rotation;
    }
}
