#version 330 core

// Draws one triangle big enough to cover the whole screen, with no vertex buffer:
// gl_VertexID (0, 1, 2) picks the corner. The part outside the screen is clipped away.
//   corner 0: (-1, -1)   corner 1: (3, -1)   corner 2: (-1, 3)

out Varyings {
    vec2 tex_coord; // (0,0) bottom-left of the screen, (1,1) top-right
} vs_out;

void main() {
    vec2 corners[3] = vec2[3](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
    vec2 position = corners[gl_VertexID];
    gl_Position = vec4(position, 0.0, 1.0);
    vs_out.tex_coord = position * 0.5 + 0.5;
}
