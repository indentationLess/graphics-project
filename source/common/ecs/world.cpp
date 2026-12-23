#include "world.hpp"

#include <stdio.h>
#include <string>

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

// Puts an entity's settings on top of a prefab's (the rules are in world.hpp)
static void merge_entity(nlohmann::json& base, const nlohmann::json& entity) {
    for(auto& [key, value] : entity.items()) {
        if(key == "components") {
            for(const nlohmann::json& component : value) {
                bool merged = false;
                for(nlohmann::json& base_component : base["components"]) {
                    if(base_component.value("type", "") != component.value("type", "")) continue;
                    base_component.merge_patch(component);
                    merged = true;
                    break;
                }
                if(!merged) base["components"].push_back(component);
            }
        } else if(key == "children") {
            for(const nlohmann::json& child : value) base["children"].push_back(child);
        } else base[key] = value;
    }
}

nlohmann::json World::expand_prefab(const nlohmann::json& entity_data) const {
    // Follow the chain of prefabs: the entity, its prefab, that prefab's prefab...
    std::vector<nlohmann::json> chain = {entity_data};
    while(chain.back().contains("prefab")) {
        std::string name = chain.back()["prefab"].get<std::string>();
        chain.back().erase("prefab");
        if(!prefabs.contains(name)) {
            printf("Prefab \"%s\" was not found\n", name.c_str());
            break;
        }
        if(chain.size() > prefabs.size()) {
            printf("Prefab \"%s\" is based on itself\n", name.c_str());
            break;
        }
        chain.push_back(prefabs[name]);
    }
    // Then build it from the most basic one up
    nlohmann::json result = chain.back();
    for(size_t i = chain.size() - 1; i > 0; i--) merge_entity(result, chain[i - 1]);
    return result;
}

void World::deserialize(const nlohmann::json& data, Entity* parent) {
    if(!data.is_array()) return;
    for(const nlohmann::json& file_data : data) {
        nlohmann::json entity_data = expand_prefab(file_data);
        Entity* entity = add_entity();
        entity->parent = parent;
        entity->deserialize(entity_data);
        if(entity_data.contains("children"))
            deserialize(entity_data["children"], entity);
    }
}

Entity* World::spawn_prefab(const std::string& name) {
    if(!prefabs.contains(name)) {
        printf("Prefab \"%s\" was not found\n", name.c_str());
        return nullptr;
    }
    size_t index = entities.size(); // where the new entity goes; its children come after it
    deserialize(nlohmann::json::array({{{"prefab", name}}}));
    return entities[index];
}
