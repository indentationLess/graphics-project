#version 330 core

// Colors the screen red, mostly at the edges, when the player is hurt.

in Varyings {
    vec2 tex_coord;
} fs_in;

out vec4 fragColor;

uniform sampler2D tex;  // the picture so far
uniform float strength; // 0 = no effect, 1 = just hit hard. Made to follow "player.damage_flash".

void main() {
    vec3 scene = texture(tex, fs_in.tex_coord).rgb;
    // 0 in the middle of the screen, about 0.7 in the corners
    float distance_from_center = length(fs_in.tex_coord - vec2(0.5));
    float amount = mix(0.2, 0.85, smoothstep(0.1, 0.7, distance_from_center)) * strength;
    fragColor = vec4(mix(scene, vec3(0.7, 0.0, 0.0), amount), 1.0);
}
