#version 450

layout (location = 2) in vec2 v_uv;
layout (location = 0) out vec4 o_result;

void main()
{
    // Flat albedo with a fixed directional term, so the shape is readable.
    const vec3 albedo = vec3(v_uv, 1.f);
    o_result = vec4(albedo, 1.f);
}

