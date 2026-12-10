#pragma once
#include "Core/String.h"
#include "Graphics/Types.h"

/*
 * What the buffer will be used for. Combine flags with '|'. At least one is required.
 *
 *   Vertex  : bound as per-vertex data for a pipeline's vertex layout.
 *   Index   : bound as indices. Whether they are 16 or 32 bit is chosen when you bind/draw, not here.
 *   Storage : read by vertex/fragment shaders as a `readonly buffer` (counts in shader_desc_t).
 *             Remember std430 packing: a vec3 inside an array or struct occupies 16 bytes.
 *
 * Add compute/indirect flags here once Minty has compute passes and indirect draws.
 */
typedef enum : u32
{
    BufferUsage_Vertex = 1u << 0,
    BufferUsage_Index = 1u << 1,
    BufferUsage_Storage = 1u << 2,
} buffer_usage_t;

typedef struct
{
    u32 usage;     /* buffer_usage_t flags, OR-ed together */
    u32 size;      /* bytes, must be > 0 */
    string_t name; /* optional: shown by RenderDoc and the validation layers */
} buffer_desc_t;

constexpr buffer_t Stub_Buffer = {};

/*
 * Creates a buffer of desc->size bytes. If `data` is not null, exactly desc->size bytes are read from
 * it and uploaded before this returns; otherwise the contents are undefined until buffer_update.
 * The caller keeps ownership of `data` and may free it right away.
 */
[[nodiscard]] buffer_t buffer_make(renderer_t* renderer, const buffer_desc_t* desc, const void* data);

/* One-liners for the common cases: `data` is `size` bytes (it may be null to create an empty buffer). */
[[nodiscard]] buffer_t buffer_make_vertex(renderer_t* renderer, const void* data, u32 size);
[[nodiscard]] buffer_t buffer_make_index(renderer_t* renderer, const void* data, u32 size);
[[nodiscard]] buffer_t buffer_make_storage(renderer_t* renderer, const void* data, u32 size);

/*
 * Overwrites `size` bytes starting at `offset`. Returns false (and logs why) on a stale handle or a
 * write past the end. Safe to call between frame_begin and frame_end: the data is on the GPU before
 * this frame's draws run. Each call is its own small GPU submission, so put per-frame data in as few
 * large updates as you can rather than many tiny ones.
 */
bool buffer_update(renderer_t* renderer, buffer_t buffer, u32 offset, const void* data, u32 size);

/* Optional: every buffer still alive is released by renderer_free. Safe to call mid-frame. */
void buffer_free(renderer_t* renderer, buffer_t buffer);

[[nodiscard]] bool buffer_is_valid(const renderer_t* renderer, buffer_t buffer);

/* 0 for a null or freed handle. */
[[nodiscard]] u32 buffer_get_size(const renderer_t* renderer, buffer_t buffer);
[[nodiscard]] u32 buffer_get_usage(const renderer_t* renderer, buffer_t buffer);
