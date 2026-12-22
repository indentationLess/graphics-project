#version 330 core

// Vertex shader for lit materials. Lighting is done per pixel in lit.frag, in world space,
// so this shader hands it the world position, the world normal and the direction to the camera.

// inputs: one value per vertex, read from the VBO (locations match Mesh::create)
layout(location = 0) in vec3 position;
layout(location = 1) in vec4 color;
layout(location = 2) in vec2 tex_coord;
layout(location = 3) in vec3 normal;

// outputs: sent on to the fragment shader (interpolated across the triangle)
out Varyings {
    vec4 color;
    vec2 tex_coord;
    vec3 world;  // this point in world space
    vec3 normal; // its normal in world space (not normalized yet: interpolation shortens it)
    vec3 view;   // from this point toward the camera, in world space
} vs_out;

uniform mat4 MVP;  // object space -> clip space, as in every other shader
uniform mat4 M;    // object space -> world space (the entity's model matrix)
uniform mat4 M_IT; // transpose(inverse(M)), computed on the CPU: keeps normals perpendicular
                   // to the surface even when the object is scaled unevenly
uniform vec3 camera_position; // in world space
uniform vec2 uv_scale; // how many times the textures repeat over the mesh

void main() {
    gl_Position = MVP * vec4(position, 1.0);
    vs_out.color = color;
    vs_out.tex_coord = tex_coord * uv_scale;
    vs_out.world = (M * vec4(position, 1.0)).xyz;  // a point: w = 1
    vs_out.normal = mat3(M_IT) * normal;            // a direction: no translation
    vs_out.view = camera_position - vs_out.world;
}
