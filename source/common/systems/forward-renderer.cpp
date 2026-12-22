#include "forward-renderer.hpp"

#include <stdio.h>
#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "../asset-loader.hpp"
#include "../components/camera.hpp"
#include "../components/light.hpp"
#include "../components/mesh-renderer.hpp"
#include "../deserialize-utils.hpp"

void ForwardRenderer::initialize(const nlohmann::json& config) {
    if(!config.is_object()) return;
    clear_color = read_vec4(config, "clearColor", clear_color);

    if(config.contains("ambient")) {
        const nlohmann::json& ambient = config["ambient"];
        sky_ambient = read_vec3(ambient, "sky", sky_ambient);
        ground_ambient = read_vec3(ambient, "ground", ground_ambient);
    }

    if(config.contains("sky")) {
        const nlohmann::json& sky = config["sky"];
        sky_mesh = AssetLoader<Mesh>::get(sky.value("mesh", ""));
        sky_material = AssetLoader<Material>::get(sky.value("material", ""));
        std::string mapping = sky.value("mapping", "equirectangular");
        sky_cylindrical = mapping == "cylindrical";
        if(!sky_cylindrical && mapping != "equirectangular")
            printf("Unknown sky mapping \"%s\", using \"equirectangular\"\n", mapping.c_str());
        sky_repeats = sky.value("repeats", sky_repeats);
        sky_horizon = sky.value("horizon", sky_horizon);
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

void ForwardRenderer::send_lights(const LitMaterial* material, glm::vec3 camera_position) {
    GLuint program = material->shader->program;
    for(GLuint done : programs_with_lights)
        if(done == program) return; // this shader already has this frame's lights
    programs_with_lights.push_back(program);

    glUniform3fv(material->get_uniform_location("camera_position"), 1, &camera_position[0]);
    glUniform3fv(material->get_uniform_location("sky_ambient"), 1, &sky_ambient[0]);
    glUniform3fv(material->get_uniform_location("ground_ambient"), 1, &ground_ambient[0]);
    glUniform1i(material->get_uniform_location("light_count"), (GLint)lights.size());

    // Each field of each array element is its own uniform: "lights[0].position", "lights[0].color"...
    char name[64];
    for(size_t i = 0; i < lights.size(); i++) {
        LightComponent* light = lights[i];
        glm::vec3 position = light->get_world_position();
        glm::vec3 direction = light->get_world_direction();
        glm::vec3 radiance = light->get_radiance();
        // The shader compares cosines (a dot product is a cosine), so it gets cos(angle), not the angle
        glm::vec2 cone_angles = glm::vec2(glm::cos(light->inner_cone_angle), glm::cos(light->outer_cone_angle));

        snprintf(name, sizeof(name), "lights[%zu].type", i);
        glUniform1i(material->get_uniform_location(name), (GLint)light->light_type);
        snprintf(name, sizeof(name), "lights[%zu].position", i);
        glUniform3fv(material->get_uniform_location(name), 1, &position[0]);
        snprintf(name, sizeof(name), "lights[%zu].direction", i);
        glUniform3fv(material->get_uniform_location(name), 1, &direction[0]);
        snprintf(name, sizeof(name), "lights[%zu].color", i);
        glUniform3fv(material->get_uniform_location(name), 1, &radiance[0]);
        snprintf(name, sizeof(name), "lights[%zu].attenuation", i);
        glUniform3fv(material->get_uniform_location(name), 1, &light->attenuation[0]);
        snprintf(name, sizeof(name), "lights[%zu].cone_angles", i);
        glUniform2fv(material->get_uniform_location(name), 1, &cone_angles[0]);
    }
}

void ForwardRenderer::draw_command(const RenderCommand& command, const glm::mat4& VP, glm::vec3 camera_position) {
    command.material->setup();
    glm::mat4 MVP = VP * command.local_to_world;
    glUniformMatrix4fv(command.material->get_uniform_location("MVP"), 1, GL_FALSE, &MVP[0][0]);

    glUniform2f(command.material->get_uniform_location("uv_scale"), command.uv_scale.x, command.uv_scale.y);

    // Lit materials light the object in world space, so they also need M on its own,
    // and the matrix that turns normals into world space
    const LitMaterial* lit = dynamic_cast<const LitMaterial*>(command.material);
    if(lit && lit->shader) {
        glm::mat4 M_IT = glm::transpose(glm::inverse(command.local_to_world));
        glUniformMatrix4fv(lit->get_uniform_location("M"), 1, GL_FALSE, &command.local_to_world[0][0]);
        glUniformMatrix4fv(lit->get_uniform_location("M_IT"), 1, GL_FALSE, &M_IT[0][0]);
        send_lights(lit, camera_position);
    }

    command.mesh->draw();
}

void ForwardRenderer::draw_sprite(const SpriteRendererComponent* sprite, const glm::mat4& VP, glm::vec3 camera_position, glm::vec3 camera_right) {
    if(!sprite->atlas || !sprite->material || !sprite->material->shader) return;

    // 1. Which side do we see? The angle from where the character looks (its -Z axis) to where the
    //    camera is, measured in the character's own space, counter-clockwise from above.
    glm::mat4 M = sprite->owner->get_model_matrix();
    glm::vec3 position = glm::vec3(M * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
    glm::vec3 to_camera = glm::vec3(glm::inverse(M) * glm::vec4(camera_position - position, 0.0f));
    float angle = std::atan2(-to_camera.x, -to_camera.z);
    // Eight sectors of 45 degrees, each centered on its view's direction. + 8 keeps it positive.
    int direction = ((int)std::round(angle / glm::quarter_pi<float>()) + 8) % 8;
    const SpriteView* view = sprite->atlas->get_view(sprite->get_frame(), direction);
    if(!view) return;

    // 2. The picture's edges around the origin. Many of Doom's pictures reach a few pixels below
    //    the floor, where the depth test would cut off the feet: move those up to stand on it.
    glm::vec2 low = -view->origin * sprite->pixel_size;
    glm::vec2 high = low + view->size * sprite->pixel_size;
    if(sprite->standing && low.y < 0.0f) {
        high.y -= low.y;
        low.y = 0.0f;
    }

    // 3. Draw the square, stretched to those edges by the vertex shader
    if(!sprite_square.vao) {
        std::vector<Vertex> vertices(4);
        const glm::vec2 corners[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        for(int i = 0; i < 4; i++) {
            vertices[i].position = glm::vec3(corners[i], 0.0f);
            vertices[i].color = {255, 255, 255, 255};
            vertices[i].tex_coord = corners[i];
            vertices[i].normal = glm::vec3(0.0f, 0.0f, 1.0f);
        }
        sprite_square.create(vertices, {0, 1, 2, 2, 3, 0});
    }
    const Material* material = sprite->material;
    material->setup();
    glUniformMatrix4fv(material->get_uniform_location("VP"), 1, GL_FALSE, &VP[0][0]);
    glUniform3fv(material->get_uniform_location("sprite_position"), 1, &position[0]);
    glUniform3fv(material->get_uniform_location("camera_right"), 1, &camera_right[0]);
    glUniform4f(material->get_uniform_location("sprite_rectangle"), low.x, low.y, high.x, high.y);
    glUniform4f(material->get_uniform_location("sprite_uv"), view->uv_min.x, view->uv_min.y, view->uv_max.x, view->uv_max.y);
    if(const LitMaterial* lit = dynamic_cast<const LitMaterial*>(material)) send_lights(lit, camera_position);
    sprite_square.draw();
}

void ForwardRenderer::render(World* world, glm::ivec2 framebuffer_size) {
    // 1. Find the camera, the lights and every drawable entity
    CameraComponent* camera = nullptr;
    opaque_commands.clear();
    transparent_commands.clear();
    sprites.clear();
    lights.clear();
    programs_with_lights.clear();
    for(Entity* entity : world->entities) {
        if(!camera) camera = entity->get_component<CameraComponent>();

        LightComponent* light = entity->get_component<LightComponent>();
        if(light && light->enabled) lights.push_back(light);

        SpriteRendererComponent* sprite = entity->get_component<SpriteRendererComponent>();
        if(sprite) sprites.push_back(sprite);

        MeshRendererComponent* renderer = entity->get_component<MeshRendererComponent>();
        if(!renderer || !renderer->visible || !renderer->mesh || !renderer->material) continue; // group nodes are not drawn
        RenderCommand command;
        command.local_to_world = entity->get_model_matrix();
        command.center = glm::vec3(command.local_to_world * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
        command.mesh = renderer->mesh;
        command.material = renderer->material;
        command.uv_scale = renderer->uv_scale;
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

    // The shader takes at most MAX_LIGHTS lights: keep the ones nearest to the camera.
    // A directional light is everywhere, so it always comes first.
    if((int)lights.size() > MAX_LIGHTS) {
        auto get_distance = [&](const LightComponent* light) {
            if(light->light_type == LightComponent::LightType::DIRECTIONAL) return 0.0f;
            return glm::distance(light->get_world_position(), camera_position);
        };
        std::sort(lights.begin(), lights.end(), [&](const LightComponent* first, const LightComponent* second) {
            return get_distance(first) < get_distance(second);
        });
        lights.resize(MAX_LIGHTS);
    }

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
    for(const RenderCommand& command : opaque_commands)
        draw_command(command, VP, camera_position);
    // The camera never rolls, so its right is horizontal. Normalized in case the camera is scaled.
    glm::vec3 camera_right = glm::normalize(glm::vec3(camera_matrix * glm::vec4(1.0f, 0.0f, 0.0f, 0.0f)));
    for(const SpriteRendererComponent* sprite : sprites)
        draw_sprite(sprite, VP, camera_position, camera_right);

    // 6. Sky: a sphere that follows the camera (so it can never be reached), drawn after the
    //    opaque objects so the depth test skips every pixel they already cover.
    //    Its material sets the pipeline state: depth GL_LEQUAL (the sky sits exactly at depth 1.0)
    //    and front-face culling (we see the sphere from the inside).
    if(sky_mesh && sky_material) {
        sky_material->setup();
        glm::mat4 M = glm::translate(glm::mat4(1.0f), camera_position);
        glm::mat4 MVP = VP * M;
        glUniformMatrix4fv(sky_material->get_uniform_location("MVP"), 1, GL_FALSE, &MVP[0][0]);
        glUniform1i(sky_material->get_uniform_location("sky_cylindrical"), sky_cylindrical);
        glUniform1f(sky_material->get_uniform_location("sky_repeats"), sky_repeats);
        glUniform1f(sky_material->get_uniform_location("sky_horizon"), sky_horizon);
        sky_mesh->draw();
    }

    // 7. Transparent objects, far to near (their materials turn blending on and depth writing off)
    for(const RenderCommand& command : transparent_commands)
        draw_command(command, VP, camera_position);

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
    sprite_square.destroy();
    if(fullscreen_vertex_array) glDeleteVertexArrays(1, &fullscreen_vertex_array);
    fullscreen_vertex_array = 0;
    postprocess_enabled = false;
    // Back to the defaults, so initialize() can be called again (live reload) without
    // keeping settings that were removed from the file
    postprocess_material.shader = nullptr;
    postprocess_uniforms.clear();
    clear_color = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    sky_ambient = ground_ambient = glm::vec3(0.0f);
    lights.clear();
    programs_with_lights.clear();
    sky_mesh = nullptr;
    sky_material = nullptr;
    sky_cylindrical = false;
    sky_repeats = 4.0f;
    sky_horizon = 0.22f;
}
