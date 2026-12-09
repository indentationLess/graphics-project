#version 330 core

in Varyings {
    vec3 direction;
} fs_in;

out vec4 fragColor;

uniform vec4 tint;
uniform sampler2D tex; // equirectangular sky: u goes once around the horizon, v from straight down to straight up

const float PI = 3.14159265359;

void main() {
    vec3 direction = normalize(fs_in.direction);
    // u = 0.5 straight ahead (-Z) and grows toward +X (to the right); v = 0 down, 0.5 horizon, 1 up
    vec2 uv = vec2(0.5 + atan(direction.x, -direction.z) / (2.0 * PI),
                   0.5 + asin(clamp(direction.y, -1.0, 1.0)) / PI);
    // Mipmap level 0 on purpose: u jumps from 1 back to 0 behind the camera, and with automatic
    // mipmaps that jump would make the GPU pick a tiny mipmap there and draw a visible line.
    fragColor = tint * textureLod(tex, uv, 0.0);
}
