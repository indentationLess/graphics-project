#version 330 core

// Vertex shader for sprites: flat pictures that turn toward the camera but stay upright.
// Used with lit.frag, so sprites are lit exactly like the walls.
// The mesh is one square from (0, 0) to (1, 1), shared by all sprites; the rest are uniforms.

layout(location = 0) in vec3 position; // x: 0 = left edge, 1 = right. y: 0 = bottom, 1 = top

out Varyings {
    vec4 color;
    vec2 tex_coord;
    vec3 world;
    vec3 normal;
    vec3 view;
} vs_out;

uniform mat4 VP;              // world space -> clip space
uniform vec3 camera_position; // in world space
uniform vec3 sprite_position; // the entity's origin in world space (between the feet)
uniform vec3 camera_right;    // the camera's right, in world space. Always horizontal
uniform vec4 sprite_rectangle; // left, bottom, right, top in world units, relative to the origin
uniform vec4 sprite_uv;        // the picture in the atlas: left, bottom, right, top (left > right if mirrored)

void main() {
    const vec3 up = vec3(0.0, 1.0, 0.0);
    vec2 corner = mix(sprite_rectangle.xy, sprite_rectangle.zw, position.xy);
    vec3 world = sprite_position + camera_right * corner.x + up * corner.y;

    gl_Position = VP * vec4(world, 1.0);
    vs_out.color = vec4(1.0);
    vs_out.tex_coord = mix(sprite_uv.xy, sprite_uv.zw, position.xy);
    vs_out.world = world;
    vs_out.normal = cross(camera_right, up); // horizontal, toward the camera
    vs_out.view = camera_position - world;
}
