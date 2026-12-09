#version 330 core

// input: the interpolated vertex color for this pixel
in Varyings {
    vec4 color;
} fs_in;

// output: the final color of this pixel
out vec4 fragColor;

uniform vec4 tint;

void main() {
    fragColor = tint * fs_in.color;
}
