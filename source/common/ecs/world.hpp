#pragma once

#include <unordered_set>
#include <vector>

#include <nlohmann/json.hpp>

#include "entity.hpp"

// The world is just a list of entities (Lab 8). The scene graph lives in the
// entities' parent pointers, not in the list. The world owns its entities.
struct World {
    std::vector<Entity*> entities;
    // Entities to delete at the end of the frame (see mark_for_removal)
    std::unordered_set<Entity*> marked_for_removal;

    // Always create entities through the world, so it can draw and delete them
    Entity* add_entity() {
        Entity* entity = new Entity();
        entity->world = this;
        entities.push_back(entity);
        return entity;
    }

    // Deletes an entity right away. Its children are adopted by its parent
    // (their transforms become relative to the grandparent).
    void remove_entity(Entity* entity);

    // Deleting an entity while systems are looping over `entities` would break the loop,
    // so game code marks it here and delete_marked_entities() runs once the frame is done.
    void mark_for_removal(Entity* entity) {
        marked_for_removal.insert(entity);
    }

    void delete_marked_entities() {
        for(Entity* entity : marked_for_removal) remove_entity(entity);
        marked_for_removal.clear();
    }

    // Creates the entities of a scene-file array, as children of `parent` (null = roots).
    // Each entity's "children" array is read the same way, so a whole scene graph
    // can be written in the file:
    // [ { "name": "island", "components": [...], "children": [ { "name": "tree", ... } ] } ]
    void deserialize(const nlohmann::json& data, Entity* parent = nullptr);

    // Deletes every entity (and their components)
    void clear() {
        for(Entity* entity : entities) delete entity;
        entities.clear();
        marked_for_removal.clear();
    }
};
