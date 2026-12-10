#version 450

layout (location = 1) in vec3 v_normal;
layout (location = 0) out vec4 o_result;

void main()
{
    o_result = vec4(v_normal, 1.f);
}
