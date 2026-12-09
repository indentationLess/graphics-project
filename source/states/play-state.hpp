#pragma once

#include "../common/application.hpp"
#include "../common/ecs/world.hpp"
#include "../common/systems/forward-renderer.hpp"
#include "../common/systems/free-camera-controller.hpp"
#include "../common/systems/movement.hpp"

// The state that runs a scene: loads the config's "scene" (assets, world, renderer), then every
// frame runs the systems in order: camera controller, movement, renderer.
struct PlayState : public State {
    World world;
    ForwardRenderer renderer;
    FreeCameraControllerSystem camera_controller;
    MovementSystem movement_system;

    void on_initialize() override;
    void on_draw(float delta_time) override;
    void on_destroy() override;
    // Rebuilds the scene from the (re-read) config file but keeps the camera where it was,
    // so tuning the scene doesn't throw away the view you were looking from
    void on_reload() override;
};
