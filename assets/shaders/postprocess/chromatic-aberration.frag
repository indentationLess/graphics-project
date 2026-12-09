#version 330 core

// Splits the red and blue channels apart toward the screen edges, like a cheap lens
// that bends each color by a slightly different amount.

in Varyings {
    vec2 tex_coord;
} fs_in;

out vec4 fragColor;

uniform sampler2D tex;  // the rendered scene
uniform float strength; // how far apart the colors are at the edges, in screen fractions (e.g. 0.01)

void main() {
    // Push each channel outward from the center by a different amount
    vec2 offset = (fs_in.tex_coord - vec2(0.5)) * strength;
    float r = texture(tex, fs_in.tex_coord + offset).r;
    float g = texture(tex, fs_in.tex_coord).g;
    float b = texture(tex, fs_in.tex_coord - offset).b;
    fragColor = vec4(r, g, b, 1.0);
}
