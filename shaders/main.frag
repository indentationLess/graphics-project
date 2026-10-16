#version 330 core

in Varyings {
    vec4 color;
} fs_in;

out vec4 fragColor;

void main() {
    fragColor = fs_in.color;
}
