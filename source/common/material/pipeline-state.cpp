#include "pipeline-state.hpp"

#include "../deserialize-utils.hpp"

void PipelineState::setup() const {
    if(face_culling.enabled) {
        glEnable(GL_CULL_FACE);
        glCullFace(face_culling.culled_face);
        glFrontFace(face_culling.front_face);
    } else {
        glDisable(GL_CULL_FACE);
    }

    if(depth_testing.enabled) {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(depth_testing.function);
    } else {
        glDisable(GL_DEPTH_TEST);
    }

    if(blending.enabled) {
        glEnable(GL_BLEND);
        glBlendEquation(blending.equation);
        glBlendFunc(blending.source_factor, blending.destination_factor);
        glm::vec4 c = blending.constant_color;
        glBlendColor(c.r, c.g, c.b, c.a);
    } else {
        glDisable(GL_BLEND);
    }

    glColorMask(color_mask.r, color_mask.g, color_mask.b, color_mask.a);
    glDepthMask(depth_mask);
}

void PipelineState::deserialize(const nlohmann::json& data) {
    if(!data.is_object()) return;

    if(data.contains("faceCulling")) {
        const nlohmann::json& culling = data["faceCulling"];
        face_culling.enabled = culling.value("enabled", face_culling.enabled);
        face_culling.culled_face = read_gl_enum(culling, "culledFace", face_culling.culled_face);
        face_culling.front_face = read_gl_enum(culling, "frontFace", face_culling.front_face);
    }

    if(data.contains("depthTesting")) {
        const nlohmann::json& depth = data["depthTesting"];
        depth_testing.enabled = depth.value("enabled", depth_testing.enabled);
        depth_testing.function = read_gl_enum(depth, "function", depth_testing.function);
    }

    if(data.contains("blending")) {
        const nlohmann::json& blend = data["blending"];
        blending.enabled = blend.value("enabled", blending.enabled);
        blending.equation = read_gl_enum(blend, "equation", blending.equation);
        blending.source_factor = read_gl_enum(blend, "sourceFactor", blending.source_factor);
        blending.destination_factor = read_gl_enum(blend, "destinationFactor", blending.destination_factor);
        blending.constant_color = read_vec4(blend, "constantColor", blending.constant_color);
    }

    if(data.contains("colorMask")) {
        const nlohmann::json& mask = data["colorMask"];
        color_mask = glm::bvec4(mask[0].get<bool>(), mask[1].get<bool>(), mask[2].get<bool>(), mask[3].get<bool>());
    }
    depth_mask = data.value("depthMask", depth_mask);
}
