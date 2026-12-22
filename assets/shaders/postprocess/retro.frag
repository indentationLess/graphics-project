#version 330 core

// Makes the picture look like an old game: big square pixels and few colors.

in Varyings {
    vec2 tex_coord;
} fs_in;

out vec4 fragColor;

uniform sampler2D tex; // the picture so far
uniform float rows;    // how many pixels high the picture should look (e.g. 360)
uniform float levels;  // how many shades of red, green and blue there are (e.g. 24)

// A 4x4 Bayer matrix: which pixels round up first. Mixing the two nearest shades in this pattern
// ("ordered dithering") hides the visible steps in dark gradients.
const float BAYER[16] = float[16](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0,
                                  3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);

void main() {
    // Every screen pixel inside a big pixel reads the same point: the big pixel's middle
    vec2 screen = vec2(textureSize(tex, 0));
    vec2 grid = vec2(rows * screen.x / screen.y, rows);
    vec2 cell = floor(fs_in.tex_coord * grid);
    vec3 color = texture(tex, (cell + 0.5) / grid).rgb;

    // Round every channel to one of the shades. The square root puts more of them in the dark
    // colors, where the eye sees the steps best.
    ivec2 place = ivec2(cell) % 4;
    float threshold = (BAYER[place.y * 4 + place.x] + 0.5) / 16.0;
    vec3 shade = floor(sqrt(color) * (levels - 1.0) + threshold) / (levels - 1.0);
    fragColor = vec4(shade * shade, 1.0);
}
