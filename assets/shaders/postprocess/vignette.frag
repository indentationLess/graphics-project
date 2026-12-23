#version 330 core

// Darkens the screen toward its edges, like an old camera lens.

in Varyings {
    vec2 tex_coord;
} fs_in;

out vec4 fragColor;

uniform sampler2D tex;  // the rendered scene
uniform float strength; // 0 = no effect, 1 = black corners
uniform float radius;   // how far from the center (0..1) the darkening starts

void main() {
    vec4 scene = texture(tex, fs_in.tex_coord);
    // Distance from the screen center: 0 in the middle, about 0.7 in the corners
    float distance_from_center = length(fs_in.tex_coord - vec2(0.5));
    float darkening = smoothstep(radius, 0.75, distance_from_center) * strength;
    fragColor = vec4(scene.rgb * (1.0 - darkening), 1.0);
}
