#pragma once

#include <nlohmann/json.hpp>

struct Entity;

// Base class of every component: a piece of data attached to an entity
// (a mesh renderer, a camera, a light...). Systems find entities by the components they have.
// Each component reads its own settings from the scene file in deserialize().
struct Component {
    Entity* owner = nullptr; // the entity this component is attached to

    // Reads the component's settings from its scene-file object, e.g.
    // { "type": "Mesh Renderer", "mesh": "cube", "material": "red" }.
    // The "type" key was already used to pick the class.
    // The base version reads nothing (for components that have no settings).
    virtual void deserialize(const nlohmann::json& /*data*/) {}

    // Components are deleted through a Component*, so the destructor must be virtual
    virtual ~Component() {}
};
