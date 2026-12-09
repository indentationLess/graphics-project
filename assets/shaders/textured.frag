#version 330 core

// input: the interpolated values for this pixel
in Varyings {
    vec4 color;
    vec2 tex_coord;
    vec3 normal;
} fs_in;

// output: the final color of this pixel
out vec4 fragColor;

uniform vec4 tint;
uniform sampler2D tex;         // the texture bound to the unit set by glUniform1i
uniform float alpha_threshold; // pixels less opaque than this are thrown away (cut-outs)

void main() {
    fragColor = tint * fs_in.color * texture(tex, fs_in.tex_coord);
    // discard = this pixel writes nothing, not even depth, so no sorting is needed for cut-outs
    if(fragColor.a < alpha_threshold) discard;
}
