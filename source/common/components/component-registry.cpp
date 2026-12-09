#include "component-registry.hpp"

#include <stdio.h>
#include <unordered_map>

#include "mesh-renderer.hpp"

Component* create_component(const std::string& type) {
    // Scene-file "type" -> a function that creates that component
    static const std::unordered_map<std::string, Component* (*)()> factories = {
        {"Mesh Renderer", []() -> Component* { return new MeshRendererComponent(); }},
    };
    auto found = factories.find(type);
    if(found == factories.end()) {
        printf("Unknown component type \"%s\"\n", type.c_str());
        return nullptr;
    }
    return found->second();
}
