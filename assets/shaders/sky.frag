#version 330 core

in Varyings {
    vec3 direction;
} fs_in;

out vec4 fragColor;

uniform vec4 tint;
uniform sampler2D tex;

// How the image is wrapped around the camera (sent by the renderer, from the scene's "sky" settings):
//   equirectangular: the image covers every direction. u goes once around the horizon,
//                    v from straight down to straight up.
//   cylindrical:     the image is a strip around the horizon, like Doom's skies. It is repeated
//                    sky_repeats times around, and above and below it there is only a flat color.
uniform bool sky_cylindrical;
uniform float sky_repeats;
uniform float sky_horizon; // how high up in the strip the horizon is: 0 = bottom edge, 1 = top edge

const float PI = 3.14159265359;

// Mipmap level 0 on purpose: u jumps from 1 back to 0 behind the camera, and with automatic
// mipmaps that jump would make the GPU pick a tiny mipmap there and draw a visible line.
vec3 read_sky(vec2 uv) {
    return textureLod(tex, uv, 0.0).rgb;
}

// The average color of one row of the strip, from 16 evenly spaced pixels
vec3 average_row(float v) {
    vec3 sum = vec3(0.0);
    for(int i = 0; i < 16; i++) sum += read_sky(vec2((float(i) + 0.5) / 16.0, v));
    return sum / 16.0;
}

vec3 cylindrical_sky(vec3 direction, float around) {
    // Imagine a cylinder of radius 1 around the camera: this is how high up the view ray hits it.
    // (max: straight up or down never hits it, and would divide by zero)
    float height = direction.y / max(length(direction.xz), 0.0001);

    // One repeat covers 2*PI / repeats of the cylinder's circumference. Keeping the image's
    // proportions gives the strip's height.
    vec2 image_size = vec2(textureSize(tex, 0));
    float strip_height = 2.0 * PI / sky_repeats * image_size.y / image_size.x;
    float v = sky_horizon + height / strip_height;

    // Half a pixel in from the edges, so v never wraps around to the opposite edge
    float edge = 0.5 / image_size.y;
    vec3 color = read_sky(vec2(around * sky_repeats, clamp(v, edge, 1.0 - edge)));
    // Fade into the flat colors over the strip's last 20% at the top and 5% at the bottom
    color = mix(color, average_row(1.0 - edge), smoothstep(0.8, 1.0, v));
    color = mix(average_row(edge), color, smoothstep(0.0, 0.05, v));
    return color;
}

void main() {
    vec3 direction = normalize(fs_in.direction);
    // 0.5 straight ahead (-Z), growing toward +X (to the right)
    float around = 0.5 + atan(direction.x, -direction.z) / (2.0 * PI);

    vec3 color;
    if(sky_cylindrical) color = cylindrical_sky(direction, around);
    else color = read_sky(vec2(around, 0.5 + asin(clamp(direction.y, -1.0, 1.0)) / PI));
    fragColor = tint * vec4(color, 1.0);
}
