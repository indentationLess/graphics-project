#pragma once

#include <string>

#include <glm/glm.hpp>

#include "../deserialize-utils.hpp"
#include "../ecs/component.hpp"
#include "../ecs/entity.hpp"

// Makes an entity a light source. Only the light's own settings live here: WHERE the light is
// and WHICH WAY it points come from the owner entity's model matrix, so a light can be moved,
// spun by a Movement component or attached to a parent (e.g. a flashlight on the camera).
// A light shines down its entity's local -Z axis, the same way a camera looks.
//
// Scene file:
//   { "type": "Light", "lightType": "point", "color": [1, 0.8, 0.6], "intensity": 3,
//     "attenuation": [1, 0.09, 0.032] }
//   { "type": "Light", "lightType": "spot", "cone": { "inner": 15, "outer": 25 } }
//   { "type": "Light", "lightType": "directional", "color": [1, 1, 0.9], "intensity": 0.5 }
struct LightComponent : public Component {
    enum class LightType { DIRECTIONAL, POINT, SPOT };

    LightType light_type = LightType::POINT;
    bool enabled = true; // false = switched off: it lights nothing and doesn't count toward MAX_LIGHTS
    glm::vec3 color = glm::vec3(1.0f); // the light's color, multiplied by its intensity
    float intensity = 1.0f;
    // How the light fades with distance d (point and spot only): 1 / (constant + linear*d + quadratic*d^2)
    glm::vec3 attenuation = glm::vec3(1.0f, 0.0f, 0.0f); // (constant, linear, quadratic)
    // Spot only: full brightness inside the inner angle, fading to nothing at the outer angle.
    // Both are measured from the spot's axis to its edge (radians; degrees in the file).
    float inner_cone_angle = glm::radians(15.0f);
    float outer_cone_angle = glm::radians(25.0f);

    // The light's position in world space: the owner's origin (a point, so w = 1)
    glm::vec3 get_world_position() const {
        return glm::vec3(owner->get_model_matrix() * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
    }

    // The direction the light travels in world space: the owner's -Z axis (a direction, so w = 0).
    // Normalized because the entity may be scaled.
    glm::vec3 get_world_direction() const {
        return glm::normalize(glm::vec3(owner->get_model_matrix() * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f)));
    }

    // The color the shader uses: color times intensity (can go above 1 for bright lights)
    glm::vec3 get_radiance() const { return color * intensity; }

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        std::string type = data.value("lightType", "point");
        if(type == "directional") light_type = LightType::DIRECTIONAL;
        else if(type == "spot") light_type = LightType::SPOT;
        else if(type == "point") light_type = LightType::POINT;
        else printf("Unknown lightType \"%s\", using \"point\"\n", type.c_str());

        enabled = data.value("enabled", enabled);
        color = read_vec3(data, "color", color);
        intensity = data.value("intensity", intensity);
        attenuation = read_vec3(data, "attenuation", attenuation);

        if(data.contains("cone") && data["cone"].is_object()) {
            const nlohmann::json& cone = data["cone"];
            inner_cone_angle = glm::radians(cone.value("inner", glm::degrees(inner_cone_angle)));
            outer_cone_angle = glm::radians(cone.value("outer", glm::degrees(outer_cone_angle)));
        }
        // A cone whose inner edge is past its outer edge would make smoothstep undefined
        if(inner_cone_angle > outer_cone_angle) inner_cone_angle = outer_cone_angle;
    }
};
