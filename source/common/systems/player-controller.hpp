#pragma once

#include "../application.hpp"
#include "../components/player.hpp"
#include "../ecs/world.hpp"

// First-person controls for the first entity that has a PlayerComponent:
// the mouse looks around (the cursor stays locked while playing), WASD walks, Shift runs,
// Space jumps, F switches the flashlight (a spot Light on a child of the camera). In a scene without a player it does nothing, so the free camera can be used.
struct PlayerControllerSystem {
    Application* application = nullptr; // for its keyboard, mouse and window

    // Call ONCE before the game loop
    void setup(Application* application) {
        this->application = application;
    }

    // Call EVERY frame with delta_time
    void update(World* world, float delta_time);

    // Gives the cursor back (call when leaving the scene)
    void exit() {
        if(application) application->mouse.unlock(application->window);
    }

private:
    // Mouse: turns the body left/right and tilts the camera up/down
    void look(Entity* body, Entity* camera, const PlayerComponent* player);
    // A dead player falls over and can no longer look or walk
    void fall_dead(Entity* camera, PlayerComponent* player, float delta_time);
    // F: switches every spot light that is a child of the camera
    void toggle_flashlight(World* world, const Entity* camera);
    // Keyboard and gravity: decides the player's velocity, but moves nothing:
    // that is the CollisionSystem's job, which also sets on_ground
    void update_velocity(Entity* body, PlayerComponent* player, float delta_time);
};
