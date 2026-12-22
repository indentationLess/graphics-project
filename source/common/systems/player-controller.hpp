#pragma once

#include "../application.hpp"
#include "../components/player.hpp"
#include "../ecs/world.hpp"

// First-person controls for the first entity that has a PlayerComponent:
// the mouse looks around (the cursor stays locked while playing), WASD walks, Shift runs,
// Space jumps. In a scene without a player it does nothing, so the free camera can be used.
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
    // Keyboard and gravity: decides the player's velocity, but moves nothing
    void update_velocity(Entity* body, PlayerComponent* player, float delta_time);
    // Moves the body by its velocity and stops it at a floor at y = 0.
    // Temporary: the collision system (Phase 3B, Step 2) takes this over.
    void move(Entity* body, PlayerComponent* player, float delta_time);
};
