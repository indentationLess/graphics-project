#version 330 core

layout(location = 0) in vec3 position;
layout(location = 1) in vec4 color;

out Varyings {
    vec4 color;
} vs_out;

// Mouse position, added to every vertex so the shape follows the mouse
uniform vec2 offset;

void main() {
    gl_Position = vec4(position.xy + offset, position.z, 1.0);
    vs_out.color = color;
}
