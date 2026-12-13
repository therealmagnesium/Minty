#version 450

layout(location = 1) in vec3 v_normal;
layout(location = 0) out vec4 o_result;

void main()
{
    // Flat albedo with a fixed directional term, so the shape is readable.
    const vec3 albedo = vec3(0.8f);
    const float diffuse = max(dot(normalize(v_normal), normalize(vec3(0.4, 0.7, 0.6))), 0.0);
    o_result = vec4(albedo * (0.05f + 0.5 * diffuse), 1.0);
}

