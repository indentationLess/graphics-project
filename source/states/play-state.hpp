#pragma once

#include "../common/application.hpp"
#include "../common/ecs/world.hpp"
#include "../common/systems/collision.hpp"
#include "../common/systems/door.hpp"
#include "../common/systems/enemy-ai.hpp"
#include "../common/systems/forward-renderer.hpp"
#include "../common/systems/free-camera-controller.hpp"
#include "../common/systems/game-logic.hpp"
#include "../common/systems/movement.hpp"
#include "../common/systems/player-controller.hpp"
#include "../common/systems/projectile.hpp"
#include "../common/systems/sprite-animation.hpp"
#include "../common/systems/weapon.hpp"

// The state that runs a scene: loads the config's "scene" (assets, prefabs, world, level, renderer), then every
// frame runs the systems in order: player and free camera controllers, movement, enemies, doors, collision,
// game logic, projectiles, weapon, sprite animation, renderer. A scene uses one controller or the other:
// a "Player" entity or a "Free Camera Controller" on the camera.
struct PlayState : public State {
    World world;
    ForwardRenderer renderer;
    PlayerControllerSystem player_controller;
    FreeCameraControllerSystem camera_controller;
    MovementSystem movement_system;
    EnemyAISystem enemy_ai_system;
    DoorSystem door_system;
    CollisionSystem collision_system;
    GameLogicSystem game_logic_system;
    ProjectileSystem projectile_system;
    WeaponSystem weapon_system;
    SpriteAnimationSystem sprite_animation_system;

    void on_initialize() override;
    void on_draw(float delta_time) override;
    void on_destroy() override;
    // Rebuilds the scene from the (re-read) config file but keeps the camera (and the player) where it was,
    // so tuning the scene doesn't throw away the view you were looking from
    void on_reload() override;
    // ESC goes back to the menu, if the config has one
    bool on_escape() override;

private:
    // Switches to one of the config's "screens" at the end of the game. Returns false if it doesn't have
    // that screen (a test scene): then the scene just goes on.
    bool show_screen(const std::string& screen);
    // Debug key P: prints what the center of the screen points at, the triggers being touched,
    // and the player's health, ammo and keys (until there is a HUD)
    void print_debug_info();
};
