#version 330 core

// Vertex shader for menus and the HUD: places a square on the screen. Used with textured.frag.
// The mesh is one square from (0, 0) to (1, 1), shared by all pictures; the rest are uniforms.

layout(location = 0) in vec3 position; // x: 0 = left edge, 1 = right. y: 0 = top, 1 = bottom

out Varyings {
    vec4 color;
    vec2 tex_coord;
    vec3 normal;
} vs_out;

uniform mat4 projection;   // canvas units -> clip space
uniform vec4 rectangle;    // left, top, right, bottom in canvas units
uniform vec4 uv_rectangle; // left, bottom, right, top in the texture

void main() {
    gl_Position = projection * vec4(mix(rectangle.xy, rectangle.zw, position.xy), 0.0, 1.0);
    vs_out.color = vec4(1.0);
    // The square's top (y = 0) shows the texture's top (v = uv_rectangle.w)
    vs_out.tex_coord = mix(uv_rectangle.xw, uv_rectangle.zy, position.xy);
    vs_out.normal = vec3(0.0, 0.0, 1.0);
}
