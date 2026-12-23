#version 330 core

// Fragment shader for lit materials: Blinn-Phong lighting from up to MAX_LIGHTS lights,
// driven by five texture maps (albedo, specular, roughness, ambient occlusion, emissive).
//
// final color = emissive
//             + ambient * albedo * ao
//             + sum over lights of (diffuse * albedo + specular * specular_map) * light radiance

// input: the interpolated values for this pixel (see lit.vert)
in Varyings {
    vec4 color;
    vec2 tex_coord;
    vec3 world;
    vec3 normal;
    vec3 view;
} fs_in;

// output: the final color of this pixel
out vec4 fragColor;

// Light types: the same numbers as LightComponent::LightType in C++
#define DIRECTIONAL 0
#define POINT       1
#define SPOT        2

#define MAX_LIGHTS 16
#define PI 3.14159265

// One light, as the renderer uploads it ("lights[i].position", ...).
// Position and direction are already in world space (taken from the light's entity).
struct Light {
    int type;
    vec3 position;    // point and spot: where the light is
    vec3 direction;   // directional and spot: the way the light travels (normalized)
    vec3 color;       // color * intensity
    vec3 attenuation; // point and spot: (constant, linear, quadratic)
    vec2 cone_angles; // spot only: (cos(inner), cos(outer))
};

uniform Light lights[MAX_LIGHTS];
uniform int light_count; // how many entries of lights[] are in use

// The material's maps. A material can skip any of them: it then gets a 1x1 default texture
// (white albedo, specular and AO, mid-gray roughness, black emissive).
struct Material {
    sampler2D albedo;            // base color (rgb) and opacity (a)
    sampler2D specular;          // color and strength of the highlight (rgb)
    sampler2D roughness;         // r: 0 = mirror-like (small sharp highlight), 1 = matte (wide dull highlight)
    sampler2D ambient_occlusion; // r: 1 = fully open, 0 = a crevice the ambient light can't reach
    sampler2D emissive;          // light the surface gives off by itself (rgb), not affected by lights
};
uniform Material material;

uniform vec4 tint;             // multiplies the albedo, as in the tinted and textured shaders
uniform float alpha_threshold; // pixels less opaque than this are thrown away (cut-outs)

// Hemisphere ambient: surfaces facing up get the sky color, facing down the ground color
uniform vec3 sky_ambient;
uniform vec3 ground_ambient;

// Blinn-Phong has no roughness, only a shininess exponent: this maps one to the other.
// roughness 0.5 -> 30, roughness near 0 -> a very large exponent (a tiny sharp highlight).
float roughness_to_shininess(float roughness) {
    roughness = max(roughness, 0.05); // 0 would divide by zero
    // The formula gives 0 at roughness 1, which would light the whole side evenly (and pow(0, 0)
    // is undefined), so keep at least 1: the widest highlight that still has a shape.
    return max(2.0 / pow(roughness, 4.0) - 2.0, 1.0);
}

void main() {
    // 1. Read the maps
    vec4 albedo_sample = tint * fs_in.color * texture(material.albedo, fs_in.tex_coord);
    if(albedo_sample.a < alpha_threshold) discard; // cut-outs write nothing, not even depth
    vec3 albedo = albedo_sample.rgb;
    vec3 specular = texture(material.specular, fs_in.tex_coord).rgb;
    float roughness = texture(material.roughness, fs_in.tex_coord).r;
    float ao = texture(material.ambient_occlusion, fs_in.tex_coord).r;
    vec3 emissive = texture(material.emissive, fs_in.tex_coord).rgb;
    float shininess = roughness_to_shininess(roughness);

    // 2. Normalize after interpolation: N = surface normal, V = toward the camera
    vec3 N = normalize(fs_in.normal);
    vec3 V = normalize(fs_in.view);

    // 3. Ambient: blend the two hemisphere colors by how much the normal points up
    vec3 ambient = mix(ground_ambient, sky_ambient, N.y * 0.5 + 0.5);
    vec3 color = emissive + ambient * albedo * ao;

    // 4. Add each light's diffuse and specular contribution
    int count = min(light_count, MAX_LIGHTS);
    for(int i = 0; i < count; i++) {
        Light light = lights[i];

        // L = from the surface toward the light; attenuation = how much of the light arrives
        vec3 L;
        float attenuation = 1.0;
        if(light.type == DIRECTIONAL) {
            L = -light.direction; // same direction everywhere, no fading (like the sun)
        } else {
            vec3 to_light = light.position - fs_in.world;
            float d = length(to_light);
            L = to_light / d;
            attenuation = 1.0 / (light.attenuation.x + light.attenuation.y * d + light.attenuation.z * d * d);
            if(light.type == SPOT) {
                // cos of the angle between the spot's axis and the ray to this point:
                // 1 inside the inner cone, 0 outside the outer cone, smooth in between
                float cos_angle = dot(-L, light.direction);
                attenuation *= smoothstep(light.cone_angles.y, light.cone_angles.x, cos_angle);
            }
        }

        // Lambert diffuse: brightest when the surface faces the light
        float n_dot_l = max(dot(N, L), 0.0);
        // Blinn-Phong specular: H is halfway between the light and the camera directions,
        // the highlight is strongest where H lines up with the normal.
        // Only lit sides get a highlight (n_dot_l > 0), so no light leaks through the back.
        // The (shininess + 8) / (8 * PI) factor keeps the highlight's total energy the same:
        // a rough surface gets a wide but dim highlight, a smooth one a small but bright one.
        // Without it a rough surface would be wide AND bright, and look wet instead of matte.
        vec3 H = normalize(L + V);
        float normalization = (shininess + 8.0) / (8.0 * PI);
        float highlight = n_dot_l > 0.0 ? normalization * pow(max(dot(N, H), 0.0), shininess) * n_dot_l : 0.0;

        vec3 radiance = light.color * attenuation;
        color += (albedo * n_dot_l + specular * highlight) * radiance;
    }

    fragColor = vec4(color, albedo_sample.a);
}
