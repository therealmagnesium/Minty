#version 450

layout (location = 0) in vec3 a_position;
layout (location = 1) in vec3 a_normal;
layout (location = 2) in vec2 a_uv;
layout (location = 3) in vec3 a_tangent;

layout (location = 0) out vec3 v_normal;

layout (set = 1, binding = 0) uniform uniforms_t
{
    mat4 model;
    mat4 view_projection;
} uniforms;

void main()
{
    v_normal = mat3(uniforms.model) * a_normal;
    gl_Position = uniforms.view_projection * uniforms.model * vec4(a_position, 1.f);
}
