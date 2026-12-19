#version 450

/*
 * One triangle that covers the screen, made from gl_VertexIndex alone: draw it with 3 vertices and no
 * vertex buffer (renderer_draw_fullscreen). uv (0, 0) is the top-left of a texture.
 */

layout (location = 0) out vec2 v_uv;

void main()
{
    const vec2 corner = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2); // (0,0) (2,0) (0,2)
    v_uv = vec2(corner.x, 1.0 - corner.y);
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}

