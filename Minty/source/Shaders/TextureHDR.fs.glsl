#version 450

/*
 * The same lighting and texturing as Texture.fs.glsl, written to a floating point framebuffer, so that the
 * HDR path starts out looking like the normal one. material.albedo is a colour multiplier that may go above
 * 1 (a brighter surface), and the tonemap pass turns the result into something the screen can show.
 */

struct sun_data_t
{
    vec4 direction_intensity;
    vec4 color;
};

layout (location = 1) in vec3 v_normal;
layout (location = 2) in vec2 v_uv;
layout (location = 0) out vec4 o_result;

layout (set = 2, binding = 0) uniform sampler2D u_albedo;

layout (set = 3, binding = 0) uniform fragment_uniforms_t
{
    sun_data_t sun;
    vec4 albedo;
    vec3 camera_position;
    float texture_tiling;
} uniforms;

void main()
{
    const vec4 albedo = texture(u_albedo, v_uv * uniforms.texture_tiling) * uniforms.albedo;
    const float diffuse = max(dot(normalize(v_normal), normalize(vec3(0.4, 0.7, 0.6))), 0.0);
    o_result = vec4(albedo.rgb * (0.2 + diffuse), 1.0);
}

