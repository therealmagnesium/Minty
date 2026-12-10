#include "Graphics/Mesh.h"
#include "Graphics/Internal.h"
#include "Graphics/Buffer.h"
#include "Core/Log.h"

constexpr float k_PI = 3.14159265358979323846f;
constexpr u32 k_MaxSegments = 1024; /* keeps every size below comfortably inside 32 bits */

__internal__ u32 clamp_segments(u32 count, u32 minimum);
__internal__ void push_triangle(u32* indices, u32* count, u32 a, u32 b, u32 c);
__internal__ void write_face(vertex_mesh_t* vertices, u32* indices, u32 face, vec3 center, vec3 right, vec3 up);
__internal__ void write_grid_indices(u32* indices, u32* count, u32 columns, u32 rows);

vertex_layout_t mesh_vertex_layout(void)
{
    return (vertex_layout_t){
        .stride = sizeof(vertex_mesh_t),
        .attribute_count = 4,
        .attributes = {
            vertex_attribute_of(vertex_mesh_t, position, VertexFormat_Float3),
            vertex_attribute_of(vertex_mesh_t, normal, VertexFormat_Float3),
            vertex_attribute_of(vertex_mesh_t, uv, VertexFormat_Float2),
            vertex_attribute_of(vertex_mesh_t, tangent, VertexFormat_Float3),
        },
    };
}

mesh_t mesh_make(renderer_t* renderer, const vertex_mesh_t* vertices, u32 vertex_count, const u32* indices, u32 index_count)
{
    if (renderer == nullptr || vertices == nullptr || indices == nullptr || vertex_count == 0 || index_count == 0)
    {
        log_error("'mesh_make' needs a renderer, vertices and indices");
        return (mesh_t){};
    }

    if (vertex_count > UINT32_MAX / sizeof(vertex_mesh_t) || index_count > UINT32_MAX / sizeof(u32))
    {
        log_error("'mesh_make': the mesh is too large for one buffer");
        return (mesh_t){};
    }

    mesh_t mesh = {
        .buffer_vertex = buffer_make_vertex(renderer, vertices, vertex_count * (u32)sizeof(vertex_mesh_t)),
        .buffer_index = buffer_make_index(renderer, indices, index_count * (u32)sizeof(u32)),
        .vertex_count = vertex_count,
        .index_count = index_count,
    };

    if (!mesh_is_valid(renderer, &mesh))
        mesh_free(renderer, &mesh); /* releases whichever buffer did succeed */

    return mesh;
}

void mesh_free(renderer_t* renderer, mesh_t* mesh)
{
    if (renderer == nullptr || mesh == nullptr)
        return;

    if (buffer_is_valid(renderer, mesh->buffer_vertex))
        buffer_free(renderer, mesh->buffer_vertex);
    if (buffer_is_valid(renderer, mesh->buffer_index))
        buffer_free(renderer, mesh->buffer_index);

    *mesh = (mesh_t){};
}

bool mesh_is_valid(const renderer_t* renderer, const mesh_t* mesh)
{
    return mesh != nullptr &&
           buffer_is_valid(renderer, mesh->buffer_vertex) &&
           buffer_is_valid(renderer, mesh->buffer_index);
}

mat4 mesh_transform(vec3 position, vec3 rotation, vec3 scale)
{
    mat4 transform = k_Mat4Identity;

    if (!vec3_is_equal(position, k_Vec3Zero))
        transform = mat4_translate(transform, position);

    if (!vec3_is_equal(rotation, k_Vec3Zero))
    {
        transform = mat4_rotate(transform, radians(rotation.z), k_Vec3Forward);
        transform = mat4_rotate(transform, radians(rotation.y), k_Vec3Up);
        transform = mat4_rotate(transform, radians(rotation.x), k_Vec3Right);
    }

    if (!vec3_is_equal(scale, k_Vec3One))
        transform = mat4_scale(transform, scale);

    return transform;
}

//-----Flat primitives---------------------------------------------------------------------------------------------------
mesh_t mesh_generate_quad(renderer_t* renderer)
{
    vertex_mesh_t vertices[4];
    u32 indices[6];
    write_face(vertices, indices, 0, k_Vec3Zero, vec3_make(1, 0, 0), vec3_make(0, 1, 0));
    return mesh_make(renderer, vertices, 4, indices, 6);
}
mesh_t mesh_generate_plane(renderer_t* renderer)
{
    vertex_mesh_t vertices[4];
    u32 indices[6];
    write_face(vertices, indices, 0, k_Vec3Zero, vec3_make(1, 0, 0), vec3_make(0, 0, -1));
    return mesh_make(renderer, vertices, 4, indices, 6);
}

mesh_t mesh_generate_cube(renderer_t* renderer)
{
    /* 4 vertices per face, not 8 shared corners: each face needs its own normal, uv and tangent. */
    __persist__ const struct
    {
        vec3 normal, right, up;
    } faces[6] = {
        { { .x = 0, .y = 0, .z = 1 }, { .x = 1, .y = 0, .z = 0 }, { .x = 0, .y = 1, .z = 0 } },   /* front */
        { { .x = 0, .y = 0, .z = -1 }, { .x = -1, .y = 0, .z = 0 }, { .x = 0, .y = 1, .z = 0 } }, /* back */
        { { .x = 1, .y = 0, .z = 0 }, { .x = 0, .y = 0, .z = -1 }, { .x = 0, .y = 1, .z = 0 } },  /* right */
        { { .x = -1, .y = 0, .z = 0 }, { .x = 0, .y = 0, .z = 1 }, { .x = 0, .y = 1, .z = 0 } },  /* left */
        { { .x = 0, .y = 1, .z = 0 }, { .x = 1, .y = 0, .z = 0 }, { .x = 0, .y = 0, .z = -1 } },  /* top */
        { { .x = 0, .y = -1, .z = 0 }, { .x = 1, .y = 0, .z = 0 }, { .x = 0, .y = 0, .z = 1 } },  /* bottom */
    };

    vertex_mesh_t vertices[24];
    u32 indices[36];
    for (u32 i = 0; i < 6; i++)
        write_face(vertices, indices, i, vec3_scale(faces[i].normal, 0.5f), faces[i].right, faces[i].up);

    return mesh_make(renderer, vertices, 24, indices, 36);
}

mesh_t mesh_generate_pyramid(renderer_t* renderer)
{
    /* Square base (first 4 vertices) and four flat-shaded sides. */
    vertex_mesh_t vertices[16];
    u32 indices[18];
    write_face(vertices, indices, 0, vec3_make(0, -0.5f, 0), vec3_make(1, 0, 0), vec3_make(0, 0, 1));

    u32 vertex_count = 4;
    u32 index_count = 6;
    for (u32 side = 0; side < 4; side++)
    {
        const float angle = (float)side * k_PI * 0.5f;
        const vec3 outward = vec3_make(sinf(angle), 0, cosf(angle));
        const vec3 right = vec3_make(cosf(angle), 0, -sinf(angle));

        const vec3 base = vec3_add(vec3_scale(outward, 0.5f), vec3_make(0, -0.5f, 0));
        const vec3 left_corner = vec3_sub(base, vec3_scale(right, 0.5f));
        const vec3 right_corner = vec3_add(base, vec3_scale(right, 0.5f));
        const vec3 apex = vec3_make(0, 0.5f, 0);
        const vec3 normal = vec3_normalize(vec3_cross(vec3_sub(right_corner, left_corner), vec3_sub(apex, left_corner)));

        vertices[vertex_count + 0] = (vertex_mesh_t){ left_corner, normal, vec2_make(0, 1), right };
        vertices[vertex_count + 1] = (vertex_mesh_t){ right_corner, normal, vec2_make(1, 1), right };
        vertices[vertex_count + 2] = (vertex_mesh_t){ apex, normal, vec2_make(0.5f, 0), right };
        push_triangle(indices, &index_count, vertex_count, vertex_count + 1, vertex_count + 2);
        vertex_count += 3;
    }

    return mesh_make(renderer, vertices, vertex_count, indices, index_count);
}

//-----Curved primitives-------------------------------------------------------------------------------------------------
/* These are grids wrapped into a shape. The first and last column sit in the same place on purpose:
 * they need u = 0 and u = 1. */

mesh_t mesh_generate_sphere(renderer_t* renderer, u32 segment_count, u32 ring_count)
{
    if (renderer == nullptr)
        return (mesh_t){};

    const u32 segments = clamp_segments(segment_count, 3);
    const u32 rings = clamp_segments(ring_count, 2);
    const u32 vertex_count = (segments + 1) * (rings + 1);

    scratch_t scratch = scratch_begin(renderer->arena);
    vertex_mesh_t* const vertices = array_push(renderer->arena, vertex_mesh_t, vertex_count);
    u32* const indices = array_push(renderer->arena, u32, 6 * segments * (rings - 1));

    mesh_t mesh = {};
    if (vertices != nullptr && indices != nullptr)
    {
        for (u32 row = 0; row <= rings; row++) /* top to bottom */
        {
            const float v = (float)row / (float)rings;
            const float phi = v * k_PI;
            for (u32 column = 0; column <= segments; column++)
            {
                const float u = (float)column / (float)segments;
                const float theta = u * 2.0f * k_PI;
                const vec3 normal = vec3_make(sinf(phi) * sinf(theta), cosf(phi), sinf(phi) * cosf(theta));

                vertices[row * (segments + 1) + column] = (vertex_mesh_t){
                    .position = vec3_scale(normal, 0.5f),
                    .normal = normal,
                    .uv = vec2_make(u, v),
                    .tangent = vec3_make(cosf(theta), 0, -sinf(theta)),
                };
            }
        }

        /* Like write_grid_indices, but the rows touching a pole get one triangle, not two. */
        u32 index_count = 0;
        for (u32 row = 0; row < rings; row++)
        {
            for (u32 column = 0; column < segments; column++)
            {
                const u32 top = row * (segments + 1) + column;
                const u32 bottom = top + segments + 1;
                if (row != rings - 1)
                    push_triangle(indices, &index_count, top, bottom, bottom + 1);
                if (row != 0)
                    push_triangle(indices, &index_count, top, bottom + 1, top + 1);
            }
        }

        mesh = mesh_make(renderer, vertices, vertex_count, indices, index_count);
    }
    else
        log_error("'mesh_generate_sphere': the app's arena is too small for %u vertices", vertex_count);

    scratch_end(scratch);
    return mesh;
}

mesh_t mesh_generate_cone(renderer_t* renderer, u32 segment_count)
{
    if (renderer == nullptr)
        return (mesh_t){};

    const u32 segments = clamp_segments(segment_count, 3);
    /* side: a ring plus one apex per segment. base: a ring plus the centre. */
    const u32 vertex_count = (segments + 1) + segments + (segments + 1) + 1;

    scratch_t scratch = scratch_begin(renderer->arena);
    vertex_mesh_t* const vertices = array_push(renderer->arena, vertex_mesh_t, vertex_count);
    u32* const indices = array_push(renderer->arena, u32, 6 * segments);

    mesh_t mesh = {};
    if (vertices != nullptr && indices != nullptr)
    {
        const u32 side_ring = 0;
        const u32 apex = side_ring + segments + 1;
        const u32 base_ring = apex + segments;
        const u32 base_center = base_ring + segments + 1;

        /* Radius 0.5 and height 1, so the side normal leans up by radius / height. */
        for (u32 i = 0; i <= segments; i++)
        {
            const float u = (float)i / (float)segments;
            const float theta = u * 2.0f * k_PI;
            const vec3 radial = vec3_make(sinf(theta), 0, cosf(theta));
            const vec3 tangent = vec3_make(cosf(theta), 0, -sinf(theta));
            const vec3 position = vec3_make(radial.x * 0.5f, -0.5f, radial.z * 0.5f);

            vertices[side_ring + i] = (vertex_mesh_t){
                .position = position,
                .normal = vec3_normalize(vec3_make(radial.x, 0.5f, radial.z)),
                .uv = vec2_make(u, 1),
                .tangent = tangent,
            };
            vertices[base_ring + i] = (vertex_mesh_t){
                .position = position,
                .normal = vec3_make(0, -1, 0),
                .uv = vec2_make(0.5f + position.x, 0.5f - position.z),
                .tangent = vec3_make(1, 0, 0),
            };
        }

        u32 index_count = 0;
        for (u32 i = 0; i < segments; i++)
        {
            /* One apex per segment, each with the normal of the middle of its slice. */
            const float u = ((float)i + 0.5f) / (float)segments;
            const float theta = u * 2.0f * k_PI;
            vertices[apex + i] = (vertex_mesh_t){
                .position = vec3_make(0, 0.5f, 0),
                .normal = vec3_normalize(vec3_make(sinf(theta), 0.5f, cosf(theta))),
                .uv = vec2_make(u, 0),
                .tangent = vec3_make(cosf(theta), 0, -sinf(theta)),
            };

            push_triangle(indices, &index_count, side_ring + i, side_ring + i + 1, apex + i);
            push_triangle(indices, &index_count, base_center, base_ring + i + 1, base_ring + i);
        }

        vertices[base_center] = (vertex_mesh_t){
            .position = vec3_make(0, -0.5f, 0),
            .normal = vec3_make(0, -1, 0),
            .uv = vec2_make(0.5f, 0.5f),
            .tangent = vec3_make(1, 0, 0),
        };

        mesh = mesh_make(renderer, vertices, vertex_count, indices, index_count);
    }
    else
        log_error("'mesh_generate_cone': the app's arena is too small for %u vertices", vertex_count);

    scratch_end(scratch);
    return mesh;
}

mesh_t mesh_generate_torus(renderer_t* renderer, u32 segment_count, u32 side_count)
{
    if (renderer == nullptr)
        return (mesh_t){};

    const u32 segments = clamp_segments(segment_count, 3); /* around the hole */
    const u32 sides = clamp_segments(side_count, 3);       /* around the tube */
    const u32 vertex_count = (segments + 1) * (sides + 1);
    constexpr float major_radius = 0.35f;
    constexpr float minor_radius = 0.15f; /* outer diameter = 2 * (0.35 + 0.15) = 1 */

    scratch_t scratch = scratch_begin(renderer->arena);
    vertex_mesh_t* const vertices = array_push(renderer->arena, vertex_mesh_t, vertex_count);
    u32* const indices = array_push(renderer->arena, u32, 6 * segments * sides);

    mesh_t mesh = {};
    if (vertices != nullptr && indices != nullptr)
    {
        for (u32 row = 0; row <= sides; row++)
        {
            const float v = (float)row / (float)sides;
            const float phi = v * 2.0f * k_PI; /* starts on top of the tube, goes outwards then under */
            for (u32 column = 0; column <= segments; column++)
            {
                const float u = (float)column / (float)segments;
                const float theta = u * 2.0f * k_PI;
                const vec3 radial = vec3_make(sinf(theta), 0, cosf(theta));
                const vec3 normal = vec3_make(radial.x * sinf(phi), cosf(phi), radial.z * sinf(phi));

                vertices[row * (segments + 1) + column] = (vertex_mesh_t){
                    .position = vec3_add(vec3_scale(radial, major_radius), vec3_scale(normal, minor_radius)),
                    .normal = normal,
                    .uv = vec2_make(u, v),
                    .tangent = vec3_make(cosf(theta), 0, -sinf(theta)),
                };
            }
        }

        u32 index_count = 0;
        write_grid_indices(indices, &index_count, segments, sides);
        mesh = mesh_make(renderer, vertices, vertex_count, indices, index_count);
    }
    else
        log_error("'mesh_generate_torus': the app's arena is too small for %u vertices", vertex_count);

    scratch_end(scratch);
    return mesh;
}

//-----Helpers-----------------------------------------------------------------------------------------------------------

__internal__ u32
clamp_segments(u32 count, u32 minimum)
{
    if (count < minimum)
        return minimum;
    return count > k_MaxSegments ? k_MaxSegments : count;
}

__internal__ void
push_triangle(u32* indices, u32* count, u32 a, u32 b, u32 c)
{
    indices[(*count)++] = a;
    indices[(*count)++] = b;
    indices[(*count)++] = c;
}

/* A 1x1 square facing cross(right, up), written into slot `face` (4 vertices, 6 indices). */
__internal__ void
write_face(vertex_mesh_t* vertices, u32* indices, u32 face, vec3 center, vec3 right, vec3 up)
{
    const vec3 normal = vec3_cross(right, up);
    const vec3 x = vec3_scale(right, 0.5f);
    const vec3 y = vec3_scale(up, 0.5f);
    const u32 first = face * 4;

    vertices[first + 0] = (vertex_mesh_t){ vec3_sub(vec3_sub(center, x), y), normal, vec2_make(0, 1), right }; /* bottom left */
    vertices[first + 1] = (vertex_mesh_t){ vec3_sub(vec3_add(center, x), y), normal, vec2_make(1, 1), right }; /* bottom right */
    vertices[first + 2] = (vertex_mesh_t){ vec3_add(vec3_add(center, x), y), normal, vec2_make(1, 0), right }; /* top right */
    vertices[first + 3] = (vertex_mesh_t){ vec3_add(vec3_sub(center, x), y), normal, vec2_make(0, 0), right }; /* top left */

    u32 count = face * 6;
    push_triangle(indices, &count, first, first + 1, first + 2);
    push_triangle(indices, &count, first, first + 2, first + 3);
}

/* Two triangles per cell of a (columns + 1) x (rows + 1) vertex grid whose rows go "downwards". */
__internal__ void
write_grid_indices(u32* indices, u32* count, u32 columns, u32 rows)
{
    for (u32 row = 0; row < rows; row++)
    {
        for (u32 column = 0; column < columns; column++)
        {
            const u32 top = row * (columns + 1) + column;
            const u32 bottom = top + columns + 1;
            push_triangle(indices, count, top, bottom, bottom + 1);
            push_triangle(indices, count, top, bottom + 1, top + 1);
        }
    }
}
