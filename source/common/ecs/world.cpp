#include "world.hpp"

void World::remove_entity(Entity* entity) {
    auto found = entities.end();
    for(auto it = entities.begin(); it != entities.end(); ++it) {
        if(*it == entity) found = it;
        else if((*it)->parent == entity)
            (*it)->parent = entity->parent; // adopt by grandparent
    }
    if(found != entities.end()) {
        delete *found;          // delete first,
        entities.erase(found);  // then erase (erase makes `found` invalid)
    }
}

void World::deserialize(const nlohmann::json& data, Entity* parent) {
    if(!data.is_array()) return;
    for(const nlohmann::json& entity_data : data) {
        Entity* entity = add_entity();
        entity->parent = parent;
        entity->deserialize(entity_data);
        if(entity_data.contains("children"))
            deserialize(entity_data["children"], entity);
    }
}
