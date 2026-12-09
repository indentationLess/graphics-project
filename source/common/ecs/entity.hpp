#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

#include "component.hpp"

struct World;

// Turns three angles (radians, around X, Y and Z) into a quaternion.
// The right-most rotation is applied first: Z first, then X, then Y (roll, pitch, yaw).
inline glm::quat euler_to_quaternion(glm::vec3 angles) {
    return glm::angleAxis(angles.y, glm::vec3(0.0f, 1.0f, 0.0f)) *
           glm::angleAxis(angles.x, glm::vec3(1.0f, 0.0f, 0.0f)) *
           glm::angleAxis(angles.z, glm::vec3(0.0f, 0.0f, 1.0f));
}

// Something in the scene (Labs 6 and 8): a transform relative to its parent, plus a list of
// components that say what it is (a mesh renderer makes it drawable, a camera makes it a camera...).
// An entity with no components is an invisible group node: moving it moves all its children.
struct Entity {
    std::string name;
    World* world = nullptr;   // the world that owns this entity
    Entity* parent = nullptr; // null = root

    // Transform RELATIVE TO THE PARENT
    glm::vec3 position = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f); // (w, x, y, z): no rotation
    glm::vec3 scale = glm::vec3(1.0f, 1.0f, 1.0f);

    std::vector<Component*> components; // owned: deleted with the entity

    // Local-to-world matrix: this entity's T * R * S, with the parent's matrix on the left.
    // Recursion walks up to the root, so moving a parent moves all its children.
    glm::mat4 get_model_matrix() const;

    // Creates a component of type T, attaches it to this entity and returns it
    template<typename T>
    T* add_component() {
        T* component = new T();
        component->owner = this;
        components.push_back(component);
        return component;
    }

    // Returns the first component of type T (or of a type derived from T), or nullptr if there is none
    template<typename T>
    T* get_component() const {
        for(Component* component : components) {
            if(T* found = dynamic_cast<T*>(component)) return found;
        }
        return nullptr;
    }

    // Deletes the first component of type T, if there is one
    template<typename T>
    void delete_component() {
        for(auto it = components.begin(); it != components.end(); ++it) {
            if(dynamic_cast<T*>(*it)) {
                delete *it;            // delete first,
                components.erase(it);  // then erase (erase makes `it` invalid)
                return;
            }
        }
    }

    // Reads the entity from its scene-file object (children are handled by World::deserialize):
    // { "name": "tree", "position": [0, 1, 0], "rotation": [0, 90, 0], "scale": [1, 1, 1],
    //   "components": [ { "type": "Mesh Renderer", ... } ] }
    // rotation is in degrees: Z first, then X, then Y (roll, pitch, yaw).
    void deserialize(const nlohmann::json& data);

    ~Entity() {
        for(Component* component : components) delete component;
    }
};
