#include "player-controller.hpp"

#include <algorithm>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include "../components/camera.hpp"
#include "../components/health.hpp"
#include "../components/light.hpp"

void PlayerControllerSystem::update(World* world, float delta_time) {
    // Find the player's body, then the camera that is its child
    Entity* body = nullptr;
    PlayerComponent* player = nullptr;
    for(Entity* entity : world->entities) {
        player = entity->get_component<PlayerComponent>();
        if(player) {
            body = entity;
            break;
        }
    }
    if(!body) return;

    Entity* camera = nullptr;
    for(Entity* entity : world->entities) {
        if(entity->parent == body && entity->get_component<CameraComponent>()) {
            camera = entity;
            break;
        }
    }

    application->mouse.lock(application->window); // does nothing if it is already locked

    HealthComponent* health = body->get_component<HealthComponent>();
    if(health && health->is_dead()) {
        fall_dead(camera, player, delta_time);
        return;
    }
    look(body, camera, player);
    if(camera && application->keyboard.just_pressed(GLFW_KEY_F)) toggle_flashlight(world, camera);
    update_velocity(body, player, delta_time);
}

void PlayerControllerSystem::fall_dead(Entity* camera, PlayerComponent* player, float delta_time) {
    player->velocity = glm::vec3(0.0f, player->velocity.y - player->gravity * delta_time, 0.0f);
    // The head sinks to the floor
    if(camera) camera->position.y = std::max(camera->position.y - 2.0f * delta_time, 0.3f);
}

void PlayerControllerSystem::toggle_flashlight(World* world, const Entity* camera) {
    for(Entity* entity : world->entities) {
        if(entity->parent != camera) continue;
        LightComponent* light = entity->get_component<LightComponent>();
        if(light && light->light_type == LightComponent::LightType::SPOT) light->enabled = !light->enabled;
    }
}

void PlayerControllerSystem::look(Entity* body, Entity* camera, const PlayerComponent* player) {
    // No delta_time: the mouse delta is already "this frame"
    glm::vec2 turn = application->mouse.delta * player->mouse_sensitivity;

    // Yaw: read the body's current angle back from its forward direction (a yaw of 0 looks
    // down -Z), and turn it. Minus, because moving the mouse right must turn right,
    // and a positive angle around +Y turns left.
    glm::vec3 forward = body->rotation * glm::vec3(0.0f, 0.0f, -1.0f);
    float yaw = glm::atan(-forward.x, -forward.z) - turn.x;
    body->rotation = euler_to_quaternion(glm::vec3(0.0f, yaw, 0.0f));

    if(!camera) return;
    // Pitch: the same for the camera, relative to the body. y = sin(pitch), as in Lab 6.
    // Minus, because screen Y grows downward. Stops just before straight up/down.
    glm::vec3 direction = camera->rotation * glm::vec3(0.0f, 0.0f, -1.0f);
    float pitch = glm::asin(glm::clamp(direction.y, -1.0f, 1.0f)) - turn.y;
    pitch = glm::clamp(pitch, glm::radians(-89.0f), glm::radians(89.0f));
    camera->rotation = euler_to_quaternion(glm::vec3(pitch, 0.0f, 0.0f));
    camera->position.y = player->eye_height;
}

void PlayerControllerSystem::update_velocity(Entity* body, PlayerComponent* player, float delta_time) {
    const Keyboard& keyboard = application->keyboard;

    // The body only has yaw, so these are always horizontal: looking up doesn't slow the walk
    glm::vec3 forward = body->rotation * glm::vec3(0.0f, 0.0f, -1.0f);
    glm::vec3 right = body->rotation * glm::vec3(1.0f, 0.0f, 0.0f);

    glm::vec3 direction = glm::vec3(0.0f);
    if(keyboard.is_pressed(GLFW_KEY_W)) direction += forward;
    if(keyboard.is_pressed(GLFW_KEY_S)) direction -= forward;
    if(keyboard.is_pressed(GLFW_KEY_D)) direction += right;
    if(keyboard.is_pressed(GLFW_KEY_A)) direction -= right;
    // Normalize, or diagonal moves would be 41% faster. The length check (instead of comparing
    // to exactly 0) is for opposite keys, which may leave a tiny rounding error behind.
    if(glm::length(direction) > 0.001f) direction = glm::normalize(direction);
    else direction = glm::vec3(0.0f);

    float speed = keyboard.is_pressed(GLFW_KEY_LEFT_SHIFT) ? player->run_speed : player->move_speed;
    player->velocity.x = direction.x * speed;
    player->velocity.z = direction.z * speed;

    // Gravity always pulls, even on the ground: that is what keeps the player touching it.
    // is_pressed, not just_pressed: a press just before landing still jumps.
    player->velocity.y -= player->gravity * delta_time;
    if(player->on_ground && keyboard.is_pressed(GLFW_KEY_SPACE)) {
        player->velocity.y = player->jump_speed;
        player->on_ground = false;
    }
}
