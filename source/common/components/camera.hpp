#pragma once

#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "../ecs/component.hpp"
#include "../ecs/entity.hpp"

// Makes an entity a camera (Lab 6's Camera, as a component).
// The lens settings live here; WHERE the camera is and WHERE it looks come from the owner
// entity's model matrix, so a camera can be moved by a controller or attached to a parent
// (e.g. a player body) like any other entity. The camera looks down its local -Z axis, up is +Y.
//
// Scene file: { "type": "Camera", "cameraType": "perspective", "fovY": 60, "near": 0.1, "far": 100 }
//         or: { "type": "Camera", "cameraType": "orthographic", "orthographicHeight": 10 }
struct CameraComponent : public Component {
    enum class CameraType { PERSPECTIVE, ORTHOGRAPHIC };

    CameraType camera_type = CameraType::PERSPECTIVE;
    float fov = glm::radians(60.0f);  // perspective: vertical field of view (radians; degrees in the file)
    float orthographic_height = 10.0f; // orthographic: how many world units fit vertically on the screen
    float near = 0.1f, far = 100.0f;   // visible depth range

    // V: moves the world so the camera sits at the origin looking down -Z.
    // Built with glm::lookAt (Lab 6), from the owner's position, forward and up in world space.
    glm::mat4 get_view_matrix() const {
        glm::mat4 M = owner->get_model_matrix();
        glm::vec3 eye = glm::vec3(M * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));     // a point: w = 1
        glm::vec3 center = glm::vec3(M * glm::vec4(0.0f, 0.0f, -1.0f, 1.0f)); // one step in front of the eye
        glm::vec3 up = glm::vec3(M * glm::vec4(0.0f, 1.0f, 0.0f, 0.0f));      // a direction: w = 0
        return glm::lookAt(eye, center, up);
    }

    // P: perspective (far things look smaller) or orthographic (no shrinking with distance).
    // The width follows the window's aspect ratio so the image is not stretched.
    glm::mat4 get_projection_matrix(glm::vec2 viewport_size) const {
        float aspect_ratio = viewport_size.x / viewport_size.y;
        if(camera_type == CameraType::ORTHOGRAPHIC) {
            float half_height = orthographic_height * 0.5f;
            float half_width = half_height * aspect_ratio;
            return glm::ortho(-half_width, half_width, -half_height, half_height, near, far);
        }
        return glm::perspective(fov, aspect_ratio, near, far);
    }

    // VP = P * V (Lab 6), computed once per frame and shared by every object
    glm::mat4 get_view_projection_matrix(glm::vec2 viewport_size) const {
        return get_projection_matrix(viewport_size) * get_view_matrix();
    }

    void deserialize(const nlohmann::json& data) override {
        if(!data.is_object()) return;
        std::string type = data.value("cameraType", "perspective");
        camera_type = (type == "orthographic") ? CameraType::ORTHOGRAPHIC : CameraType::PERSPECTIVE;
        fov = glm::radians(data.value("fovY", glm::degrees(fov)));
        orthographic_height = data.value("orthographicHeight", orthographic_height);
        near = data.value("near", near);
        far = data.value("far", far);
    }
};
