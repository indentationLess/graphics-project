#version 330 core

// The sky is a sphere around the camera. Only its positions are used: the fragment shader
// turns them into a direction, and the direction into a spot on the sky texture.
layout(location = 0) in vec3 position;

out Varyings {
    vec3 direction; // from the sphere's center (the camera) toward this vertex
} vs_out;

uniform mat4 MVP;

void main() {
    vs_out.direction = position;
    vec4 clip_position = MVP * vec4(position, 1.0);
    // z = w means that after the divide by w the depth is exactly 1.0 (the far plane),
    // so the sky is behind everything, whatever the sphere's size.
    // It is drawn with depth function GL_LEQUAL, so it only fills pixels where nothing was drawn.
    gl_Position = clip_position.xyww;
}
