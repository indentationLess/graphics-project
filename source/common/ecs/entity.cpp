#include "entity.hpp"

#include <stdio.h>

#include <glm/gtc/matrix_transform.hpp>

#include "../components/component-registry.hpp"
#include "../deserialize-utils.hpp"

glm::mat4 Entity::get_model_matrix() const {
    glm::mat4 T = glm::translate(glm::mat4(1.0f), position);
    glm::mat4 R = glm::mat4_cast(rotation);
    glm::mat4 S = glm::scale(glm::mat4(1.0f), scale);
    glm::mat4 transform = T * R * S; // local matrix: scale, then rotate, then move
    if(parent) transform = parent->get_model_matrix() * transform;
    return transform;
}

void Entity::deserialize(const nlohmann::json& data) {
    if(!data.is_object()) return;
    name = data.value("name", name);
    position = read_vec3(data, "position", position);
    scale = read_vec3(data, "scale", scale);
    if(data.contains("rotation")) {
        // Degrees in the file, radians in glm
        rotation = euler_to_quaternion(glm::radians(read_vec3(data, "rotation", glm::vec3(0.0f))));
    }

    if(data.contains("components")) {
        for(const nlohmann::json& component_data : data["components"]) {
            std::string type = component_data.value("type", "");
            Component* component = create_component(type);
            if(!component) {
                printf("Entity \"%s\": component type \"%s\" was skipped\n", name.c_str(), type.c_str());
                continue;
            }
            component->owner = this;
            component->deserialize(component_data);
            components.push_back(component);
        }
    }
}
