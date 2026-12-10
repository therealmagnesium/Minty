#pragma once
#include "Graphics/Pipeline.h"
#include "Core/Math.h"
#include "Core/Types.h"

typedef enum
{
    PrimitiveMesh_None = 0,
    PrimitiveMesh_Quad,
    PrimitiveMesh_Cube,
    PrimitiveMesh_Sphere,
    PrimitiveMesh_Plane,
    PrimitiveMesh_Cone,
    PrimitiveMesh_Pyramid,
    PrimitiveMesh_Torus
} primitive_mesh_t;

typedef enum
{
    MeshSource_None = 0,
    MeshSource_Primitve,
    MeshSource_Model
} mesh_source_t;

typedef struct
{
    vec3 position;
    vec3 normal;
    vec2 uv;      /* (0, 0) is the top-left of the texture */
    vec3 tangent; /* direction of +u; texture "up" is cross(normal, tangent) */
} vertex_mesh_t;

/* A small value type: the vertex data lives on the GPU, this only holds handles and counts.
 * Copy it freely, but free it once. A zero-initialised mesh is "null". */
typedef struct
{
    buffer_t buffer_vertex;
    buffer_t buffer_index;
    u32 vertex_count;
    u32 index_count;
    u32 material_index;
} mesh_t;

constexpr mesh_t Stub_Mesh = {};

/* The vertex layout matching vertex_mesh_t, for pipeline_desc_t:
 * location 0 = position, 1 = normal, 2 = uv, 3 = tangent. */
[[nodiscard]] vertex_layout_t mesh_vertex_layout(void);

/* Uploads the data; the caller may free the arrays right away. Returns a null mesh on failure. */
[[nodiscard]] mesh_t mesh_make(renderer_t* renderer, const vertex_mesh_t* vertices, u32 vertex_count, const u32* indices, u32 index_count);
void mesh_free(renderer_t* renderer, mesh_t* mesh);

[[nodiscard]] bool mesh_is_valid(const renderer_t* renderer, const mesh_t* mesh);
[[nodiscard]] mat4 mesh_transform(vec3 position, vec3 rotation, vec3 scale);

[[nodiscard]] mesh_t mesh_generate_quad(renderer_t* renderer);
[[nodiscard]] mesh_t mesh_generate_cube(renderer_t* renderer);
[[nodiscard]] mesh_t mesh_generate_sphere(renderer_t* renderer, u32 segment_count, u32 ring_count);
[[nodiscard]] mesh_t mesh_generate_plane(renderer_t* renderer);
[[nodiscard]] mesh_t mesh_generate_cone(renderer_t* renderer, u32 segment_count);
[[nodiscard]] mesh_t mesh_generate_pyramid(renderer_t* renderer);
[[nodiscard]] mesh_t mesh_generate_torus(renderer_t* renderer, u32 segment_count, u32 side_count);
