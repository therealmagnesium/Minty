#version 450

layout (location = 0) in vec3 a_position;
layout (location = 1) in vec3 a_normal;
layout (location = 2) in vec2 a_uv;
layout (location = 3) in vec3 a_tangent;

layout (location = 0) out vec3 v_position_world;
layout (location = 1) out vec3 v_normal;
layout (location = 2) out vec2 v_uv;
layout (location = 3) out vec3 v_tangent;

layout (set = 1, binding = 0) uniform vertex_uniforms_t
{
    mat4 model;
    mat4 view_projection;
} uniforms;

void main()
{
    const vec4 world_position = uniforms.model * vec4(a_position, 1.f);
    v_position_world = world_position.xyz;
    v_normal = mat3(uniforms.model) * a_normal;
    v_uv = a_uv;
    v_tangent = a_tangent;
    gl_Position = uniforms.view_projection * world_position;
}
