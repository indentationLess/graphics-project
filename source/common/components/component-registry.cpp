#include "component-registry.hpp"

#include <stdio.h>
#include <unordered_map>

#include "camera.hpp"
#include "collider.hpp"
#include "door.hpp"
#include "free-camera-controller.hpp"
#include "health.hpp"
#include "light.hpp"
#include "mesh-renderer.hpp"
#include "movement.hpp"
#include "pickup.hpp"
#include "player.hpp"
#include "projectile.hpp"
#include "enemy.hpp"
#include "exit.hpp"
#include "brain.hpp"
#include "sprite-renderer.hpp"
#include "weapon.hpp"

Component* create_component(const std::string& type) {
    // Scene-file "type" -> a function that creates that component
    static const std::unordered_map<std::string, Component* (*)()> factories = {
        {"Mesh Renderer", []() -> Component* { return new MeshRendererComponent(); }},
        {"Camera", []() -> Component* { return new CameraComponent(); }},
        {"Free Camera Controller", []() -> Component* { return new FreeCameraControllerComponent(); }},
        {"Movement", []() -> Component* { return new MovementComponent(); }},
        {"Light", []() -> Component* { return new LightComponent(); }},
        {"Player", []() -> Component* { return new PlayerComponent(); }},
        {"Collider", []() -> Component* { return new ColliderComponent(); }},
        {"Door", []() -> Component* { return new DoorComponent(); }},
        {"Health", []() -> Component* { return new HealthComponent(); }},
        {"Weapon", []() -> Component* { return new WeaponComponent(); }},
        {"Pickup", []() -> Component* { return new PickupComponent(); }},
        {"Exit", []() -> Component* { return new ExitComponent(); }},
        {"Enemy", []() -> Component* { return new EnemyComponent(); }},
        {"Brain", []() -> Component* { return new BrainComponent(); }},
        {"Projectile", []() -> Component* { return new ProjectileComponent(); }},
        {"Sprite Renderer", []() -> Component* { return new SpriteRendererComponent(); }},
    };
    auto found = factories.find(type);
    if(found == factories.end()) {
        printf("Unknown component type \"%s\"\n", type.c_str());
        return nullptr;
    }
    return found->second();
}
