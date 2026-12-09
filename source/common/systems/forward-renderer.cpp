#include "forward-renderer.hpp"

#include <stdio.h>
#include <algorithm>

#include <glm/gtc/matrix_transform.hpp>

#include "../asset-loader.hpp"
#include "../components/camera.hpp"
#include "../components/mesh-renderer.hpp"
#include "../deserialize-utils.hpp"

void ForwardRenderer::initialize(const nlohmann::json& config) {
    if(!config.is_object()) return;
    clear_color = read_vec4(config, "clearColor", clear_color);

    if(config.contains("sky")) {
        const nlohmann::json& sky = config["sky"];
        sky_mesh = AssetLoader<Mesh>::get(sky.value("mesh", ""));
        sky_material = AssetLoader<Material>::get(sky.value("material", ""));
    }

    if(config.contains("postprocess")) {
        const nlohmann::json& postprocess = config["postprocess"];
        Shader* shader = AssetLoader<Shader>::get(postprocess.value("shader", ""));
        if(shader) {
            postprocess_enabled = true;

            // Linear filtering, and clamp so pixels near one edge never read the opposite edge
            postprocess_sampler.create();
            postprocess_sampler.set(GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            postprocess_sampler.set(GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            postprocess_sampler.set(GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            postprocess_sampler.set(GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

            // The default pipeline state (no depth test, no culling, no blending) is what a
            // full-screen copy needs. The texture is set once the render targets exist.
            postprocess_material.shader = shader;
            postprocess_material.sampler = &postprocess_sampler;

            if(postprocess.contains("uniforms"))
                for(auto& [name, value] : postprocess["uniforms"].items())
                    postprocess_uniforms[name] = value.get<float>();

            glGenVertexArrays(1, &fullscreen_vertex_array);
        }
    }
}

void ForwardRenderer::create_render_targets(glm::ivec2 size) {
    target_size = size;
    glGenFramebuffers(1, &postprocess_framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, postprocess_framebuffer);

    // Color image: what the scene looks like; the post shader reads it as a texture
    color_target.create(size.x, size.y, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    // No mipmaps here, so the texture's own min filter must not need them
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_target.texture, 0);

    // Depth image: the depth test needs one, exactly like the window's own depth buffer
    depth_target.create(size.x, size.y, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth_target.texture, 0);

    if(glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        printf("The post-processing framebuffer is incomplete\n");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    postprocess_material.texture = &color_target;
}

void ForwardRenderer::destroy_render_targets() {
    if(postprocess_framebuffer) glDeleteFramebuffers(1, &postprocess_framebuffer);
    postprocess_framebuffer = 0;
    color_target.destroy();
    depth_target.destroy();
    target_size = glm::ivec2(0);
}

void ForwardRenderer::render(World* world, glm::ivec2 framebuffer_size) {
    // 1. Find the camera and every drawable entity
    CameraComponent* camera = nullptr;
    opaque_commands.clear();
    transparent_commands.clear();
    for(Entity* entity : world->entities) {
        if(!camera) camera = entity->get_component<CameraComponent>();

        MeshRendererComponent* renderer = entity->get_component<MeshRendererComponent>();
        if(!renderer || !renderer->mesh || !renderer->material) continue; // group nodes are not drawn
        RenderCommand command;
        command.local_to_world = entity->get_model_matrix();
        command.center = glm::vec3(command.local_to_world * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
        command.mesh = renderer->mesh;
        command.material = renderer->material;
        if(command.material->transparent) transparent_commands.push_back(command);
        else opaque_commands.push_back(command);
    }
    if(!camera) return; // no camera, nothing to see

    // 2. Sort the transparent objects from far to near. "Far" is measured along the direction
    //    the camera looks (not straight-line distance), which matches what the depth buffer sees.
    glm::mat4 camera_matrix = camera->owner->get_model_matrix();
    glm::vec3 camera_position = glm::vec3(camera_matrix * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
    glm::vec3 camera_forward = glm::normalize(glm::vec3(camera_matrix * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f)));
    std::sort(transparent_commands.begin(), transparent_commands.end(),
              [&](const RenderCommand& first, const RenderCommand& second) {
                  float first_depth = glm::dot(first.center - camera_position, camera_forward);
                  float second_depth = glm::dot(second.center - camera_position, camera_forward);
                  return first_depth > second_depth; // farther first
              });

    glm::mat4 VP = camera->get_view_projection_matrix(glm::vec2(framebuffer_size));

    // 3. With post-processing, draw into the offscreen framebuffer (made to match the window)
    if(postprocess_enabled) {
        if(target_size != framebuffer_size) {
            destroy_render_targets();
            create_render_targets(framebuffer_size);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, postprocess_framebuffer);
    }
    glViewport(0, 0, framebuffer_size.x, framebuffer_size.y);

    // 4. Clear. The masks also control glClear: a transparent material leaves the depth mask off,
    //    and without turning it back on the depth buffer would never be cleared again
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glClearColor(clear_color.r, clear_color.g, clear_color.b, clear_color.a);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 5. Opaque objects
    for(const RenderCommand& command : opaque_commands) {
        command.material->setup();
        glm::mat4 MVP = VP * command.local_to_world;
        glUniformMatrix4fv(command.material->get_uniform_location("MVP"), 1, GL_FALSE, &MVP[0][0]);
        command.mesh->draw();
    }

    // 6. Sky: a sphere that follows the camera (so it can never be reached), drawn after the
    //    opaque objects so the depth test skips every pixel they already cover.
    //    Its material sets the pipeline state: depth GL_LEQUAL (the sky sits exactly at depth 1.0)
    //    and front-face culling (we see the sphere from the inside).
    if(sky_mesh && sky_material) {
        sky_material->setup();
        glm::mat4 M = glm::translate(glm::mat4(1.0f), camera_position);
        glm::mat4 MVP = VP * M;
        glUniformMatrix4fv(sky_material->get_uniform_location("MVP"), 1, GL_FALSE, &MVP[0][0]);
        sky_mesh->draw();
    }

    // 7. Transparent objects, far to near (their materials turn blending on and depth writing off)
    for(const RenderCommand& command : transparent_commands) {
        command.material->setup();
        glm::mat4 MVP = VP * command.local_to_world;
        glUniformMatrix4fv(command.material->get_uniform_location("MVP"), 1, GL_FALSE, &MVP[0][0]);
        command.mesh->draw();
    }

    // 8. Post-process: back to the window, and run the post shader once per screen pixel,
    //    reading the scene we just drew as a texture
    if(postprocess_enabled) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, framebuffer_size.x, framebuffer_size.y);
        postprocess_material.setup();
        for(auto& [name, value] : postprocess_uniforms)
            glUniform1f(postprocess_material.get_uniform_location(name.c_str()), value);
        glBindVertexArray(fullscreen_vertex_array);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
    }
}

void ForwardRenderer::destroy() {
    destroy_render_targets();
    postprocess_sampler.destroy();
    if(fullscreen_vertex_array) glDeleteVertexArrays(1, &fullscreen_vertex_array);
    fullscreen_vertex_array = 0;
    postprocess_enabled = false;
    // Back to the defaults, so initialize() can be called again (live reload) without
    // keeping settings that were removed from the file
    postprocess_material.shader = nullptr;
    postprocess_uniforms.clear();
    clear_color = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    sky_mesh = nullptr;
    sky_material = nullptr;
}
