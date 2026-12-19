#version 450

/*
 * HDR -> display. Slot 0 is the HDR colour; material.albedo.x is the exposure (0 is treated as 1).
 * Output is linear: the sRGB swapchain converts it.
 */

layout (location = 0) in vec2 v_uv;
layout (location = 0) out vec4 o_result;

layout (set = 2, binding = 0) uniform sampler2D u_hdr;

layout (set = 3, binding = 0) uniform fragment_uniforms_t
{
    vec4 sun_direction_intensity;
    vec4 sun_color;
    vec4 albedo;
    vec3 camera_position;
    float texture_tiling;
} uniforms;

// Narkowicz's fit of the ACES filmic curve.
vec3 aces(vec3 x)
{
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main()
{
    const float exposure = uniforms.albedo.x > 0.0 ? uniforms.albedo.x : 1.0;
    const vec3 hdr = texture(u_hdr, v_uv).rgb * exposure;
    o_result = vec4(aces(hdr), 1.0);
}

