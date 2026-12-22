#include "postprocess.hpp"

#include <stdio.h>

#include "../asset-loader.hpp"

void PostprocessChain::initialize(const nlohmann::json& config) {
    // A single pass may be written without the list
    nlohmann::json list = config.is_array() ? config : nlohmann::json::array({config});
    for(const nlohmann::json& entry : list) {
        if(!entry.is_object()) continue;
        Shader* shader = AssetLoader<Shader>::get(entry.value("shader", ""));
        if(!shader) continue;
        // The default pipeline state (no depth test, no culling, no blending) is what a
        // full-screen copy needs. The texture is set when the pass runs.
        Pass pass;
        pass.material.shader = shader;
        pass.material.sampler = &sampler;
        if(entry.contains("uniforms")) {
            for(auto& [name, value] : entry["uniforms"].items()) {
                Uniform uniform;
                if(value.is_string()) uniform.source = value.get<std::string>();
                else uniform.value = value.get<float>();
                pass.uniforms[name] = uniform;
            }
        }
        passes.push_back(pass);
    }
    if(passes.empty()) return;

    // Linear filtering, and clamp so pixels near one edge never read the opposite edge
    sampler.create();
    sampler.set(GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    sampler.set(GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    sampler.set(GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    sampler.set(GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenVertexArrays(1, &vertex_array);
}

void PostprocessChain::create_targets(glm::ivec2 size) {
    target_size = size;
    int count = passes.size() > 1 ? 2 : 1;
    glGenFramebuffers(count, framebuffers);
    for(int i = 0; i < count; i++) {
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffers[i]);
        color_targets[i].create(size.x, size.y, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        // No mipmaps here, so the texture's own min filter must not need them
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_targets[i].texture, 0);
        if(i == 0) {
            // The depth test needs a depth image, exactly like the window's own depth buffer
            depth_target.create(size.x, size.y, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth_target.texture, 0);
        }
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            printf("A post-processing framebuffer is incomplete\n");
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void PostprocessChain::destroy_targets() {
    glDeleteFramebuffers(2, framebuffers); // ignores zeros
    framebuffers[0] = framebuffers[1] = 0;
    for(Texture2D& target : color_targets) target.destroy();
    depth_target.destroy();
    target_size = glm::ivec2(0);
}

void PostprocessChain::begin(glm::ivec2 framebuffer_size) {
    if(target_size != framebuffer_size) {
        destroy_targets();
        create_targets(framebuffer_size);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffers[0]);
}

void PostprocessChain::finish(const GameValues& values) {
    glViewport(0, 0, target_size.x, target_size.y);
    glBindVertexArray(vertex_array);
    int source = 0; // the image with the picture so far
    for(size_t i = 0; i < passes.size(); i++) {
        Pass& pass = passes[i];
        bool is_last = i + 1 == passes.size();
        glBindFramebuffer(GL_FRAMEBUFFER, is_last ? 0 : framebuffers[1 - source]);

        pass.material.texture = &color_targets[source];
        pass.material.setup();
        for(auto& [name, uniform] : pass.uniforms)
            glUniform1f(pass.material.get_uniform_location(name.c_str()), uniform.source.empty() ? uniform.value : values.get(uniform.source));
        glDrawArrays(GL_TRIANGLES, 0, 3);
        source = 1 - source;
    }
    glBindVertexArray(0);
}

void PostprocessChain::destroy() {
    destroy_targets();
    sampler.destroy();
    if(vertex_array) glDeleteVertexArrays(1, &vertex_array);
    vertex_array = 0;
    passes.clear();
}
