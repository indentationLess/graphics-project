#version 330 core

// inputs: one value per vertex, read from the VBO (locations match Mesh::create)
layout(location = 0) in vec3 position;
layout(location = 1) in vec4 color;
layout(location = 2) in vec2 tex_coord;
layout(location = 3) in vec3 normal;

// outputs: sent on to the fragment shader
out Varyings {
    vec4 color;
    vec2 tex_coord;
    vec3 normal;
} vs_out;

// Model-View-Projection: object space -> clip space
uniform mat4 MVP;

void main() {
    gl_Position = MVP * vec4(position, 1.0);
    vs_out.color = color;
    vs_out.tex_coord = tex_coord;
    vs_out.normal = normal;
}
