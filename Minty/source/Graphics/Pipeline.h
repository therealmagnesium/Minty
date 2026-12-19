#pragma once
#include "Graphics/Framebuffer.h"
#include "Graphics/Types.h"

typedef enum : u8
{
    VertexFormat_Float1 = 0,
    VertexFormat_Float2,
    VertexFormat_Float3,
    VertexFormat_Float4,
    VertexFormat_Color8, /* 4 bytes, read by the shader as a float4 in 0..1 */
} vertex_format_t;

typedef struct
{
    vertex_format_t format;
    u32 offset;
} vertex_attribute_t;

/* One interleaved vertex buffer. Attribute i is read by the shader at layout(location = i). */
constexpr u32 k_MaxVertexAttributes = 8;
typedef struct
{
    u32 stride;
    u32 attribute_count; /* 0 = no vertex buffer (fullscreen triangles, vertex pulling) */
    vertex_attribute_t attributes[k_MaxVertexAttributes];
} vertex_layout_t;

/* Builds one attribute from a struct member:  vertex_attribute_of(vertex3d_t, normal, VertexFormat_Float3) */
#define vertex_attribute_of(T, member, vertex_format) \
    ((vertex_attribute_t){ .format = (vertex_format), .offset = (u32)offsetof(T, member) })

typedef enum : u8
{
    Topology_TriangleList = 0,
    Topology_TriangleStrip,
    Topology_LineList,
    Topology_PointList,
} primitive_topology_t;

typedef enum : u8
{
    CullMode_None = 0, /* safest default: nothing disappears because of winding order */
    CullMode_Back,     /* what closed 3D meshes want */
    CullMode_Front,
} cull_mode_t;

typedef enum : u8
{
    FrontFace_CounterClockwise = 0,
    FrontFace_Clockwise,
} front_face_t;

typedef enum : u8
{
    FillMode_Solid = 0,
    FillMode_Wireframe,
} fill_mode_t;

/*
 * A pipeline is baked for one kind of render target, so this is not just "depth test on/off":
 * None means the pipeline has NO depth attachment (2D / UI pass); the other two attach a depth
 * buffer, so they can only be used in a pass that has one (the 3D scene pass).
 */
typedef enum : u8
{
    DepthMode_None = 0,
    DepthMode_ReadWrite, /* opaque 3D geometry */
    DepthMode_ReadOnly,  /* transparent 3D geometry: tested against depth, doesn't write it */
} depth_mode_t;

typedef enum : u8
{
    BlendMode_Opaque = 0,
    BlendMode_Alpha,
    BlendMode_Additive,
    BlendMode_Premultiplied,
} blend_mode_t;

/* Every field's zero value is a sensible default: triangle list, no culling, counter-clockwise
 * front faces, solid fill, no depth attachment, opaque, drawing to the window. Color and depth formats
 * are not here on purpose: the renderer takes them from the window or from `target`. */
typedef struct
{
    shader_t vertex_shader;
    shader_t fragment_shader;
    vertex_layout_t vertex_layout;
    primitive_topology_t topology;
    cull_mode_t cull_mode;
    front_face_t front_face;
    fill_mode_t fill_mode;
    depth_mode_t depth_mode;
    blend_mode_t blend_mode;

    /* What the pipeline draws into: nullptr is the window, otherwise a framebuffer, whose formats, sample
     * count and depth attachment are baked in. Only read during pipeline_make. A pipeline can then only
     * be drawn in passes that target a framebuffer made the same way (it need not be the same one):
     * mixing them is skipped with an error. DepthMode_None needs a pass with no_depth set if the
     * framebuffer has a depth attachment. */
    const framebuffer_t* target;
} pipeline_desc_t;

constexpr pipeline_t Stub_Pipeline = {};

/* The shaders may be freed after this returns. */
[[nodiscard]] pipeline_t pipeline_make(renderer_t* renderer, const pipeline_desc_t* desc);

/* Optional: every pipeline still alive is released by renderer_free. Safe to call mid-frame. */
void pipeline_free(renderer_t* renderer, pipeline_t pipeline);

[[nodiscard]] bool pipeline_is_valid(const renderer_t* renderer, pipeline_t pipeline);
