#pragma once

#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "../ecs/component.hpp"
#include "../ecs/entity.hpp"

// Makes an entity a gun, fired by the WeaponSystem while the left mouse button is held.
// The entity must be a child of the player's camera: shots go from the camera straight ahead.
// Its child called `muzzle` is only shown while the gun flashes: its Light is switched on and its
// mesh becomes visible for flash_time.
//
// Scene file: { "type": "Weapon", "damage": 10, "pellets": 7, "spread": 4, "range": 50, "fireRate": 1.2,
//               "ammoType": "shells", "muzzle": "muzzle", "flashTime": 0.05,
//               "recoilDistance": 0.05, "recoilAngle": 10 }
struct WeaponComponent : public Component {
    float damage = 10.0f;    // per pellet
    int pellets = 1;         // rays per shot
    float spread = 0.0f;     // how far a pellet can stray from the center (radians; degrees in the file)
    float range = 50.0f;     // world units
    float fire_rate = 2.0f;  // shots per second
    std::string ammo_type;   // which of the player's ammo a shot uses; empty = none
    std::string muzzle;      // the name of the muzzle flash child
    float flash_time = 0.05f;      // seconds
    float recoil_distance = 0.05f; // how far a shot kicks the gun back (world units)
    float recoil_angle = glm::radians(10.0f); // and turns it up (radians; degrees in the file)

    // State, changed by the WeaponSystem (not read from the file)
    float cooldown = 0.0f;    // seconds until it can fire again
    float flash_left = 0.0f;  // seconds the muzzle flash stays on
    float recoil = 0.0f;      // 1 right after a shot, easing back to 0
    glm::vec3 rest_position = glm::vec3(0.0f); // the entity's transform without recoil
    glm::quat rest_rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);

    void deserialize(const nlohmann::json& data) override {
        rest_position = owner->position; // the entity reads its transform before its components
        rest_rotation = owner->rotation;
        if(!data.is_object()) return;
        damage = data.value("damage", damage);
        pellets = data.value("pellets", pellets);
        spread = glm::radians(data.value("spread", glm::degrees(spread)));
        range = data.value("range", range);
        fire_rate = data.value("fireRate", fire_rate);
        ammo_type = data.value("ammoType", ammo_type);
        muzzle = data.value("muzzle", muzzle);
        flash_time = data.value("flashTime", flash_time);
        recoil_distance = data.value("recoilDistance", recoil_distance);
        recoil_angle = glm::radians(data.value("recoilAngle", glm::degrees(recoil_angle)));
    }
};
