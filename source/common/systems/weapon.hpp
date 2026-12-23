#pragma once

#include <random>

#include "../components/weapon.hpp"
#include "../ecs/world.hpp"
#include "../input/mouse.hpp"

// Fires the player's gun: cooldown, ammo, hit test, damage, muzzle flash and recoil.
// Runs after the CollisionSystem, so shots start from where the camera is drawn this frame.
struct WeaponSystem {
    // Call EVERY frame with delta_time
    void update(World* world, const Mouse& mouse, float delta_time);

private:
    std::mt19937 random; // for the pellets' spread

    // Sends the pellets from the camera and damages what they hit
    void shoot(World* world, const WeaponComponent* weapon, const Entity* camera, const Entity* shooter);
    // Switches the muzzle's light and mesh, and puts the gun where the recoil says
    void animate(World* world, WeaponComponent* weapon, float delta_time);
};
