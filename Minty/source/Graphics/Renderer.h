#pragma once
#include "Graphics/Material.h"
#include "Graphics/Mesh.h"
#include "Graphics/Types.h"
#include "Graphics/Camera.h"
#include "Graphics/Window.h"
#include "Core/Arena.h"

typedef struct
{
    material_t material;
    buffer_t vertex_buffer;
    buffer_t index_buffer;
    u32 index_count;
    mat4 matrix_model;
} indexed_draw_desc_t;

[[nodiscard]] renderer_t* renderer_make(arena_t* arena, window_t* window);
void renderer_free(renderer_t* renderer);

/* Call once per frame. frame_begin returns false when nothing can be drawn this frame
 * (e.g. the window is minimized); in that case skip drawing and do NOT call frame_end.
 * Between the two, draw calls only record commands; frame_end uploads, renders and submits. */
[[nodiscard]] bool renderer_frame_begin(renderer_t* renderer);
void renderer_frame_end(renderer_t* renderer);

/*
 * Choose the camera for the draws that follow, between frame_begin and frame_end. Every frame starts
 * in screen space (pixels, origin top-left); end_camera returns to it.
 */
void renderer_begin_camera2D(renderer_t* renderer, const camera2D_t* camera);
void renderer_begin_camera3D(renderer_t* renderer, const camera3D_t* camera);
void renderer_end_camera(renderer_t* renderer);

/*
 * The texture for fragment sampler `slot` in the draws that follow. Every frame starts with all slots
 * null, and a null slot samples as white.
 */
void renderer_set_texture(renderer_t* renderer, u32 slot, texture_t texture);

/*
 * Records one indexed draw of the first `index_count` indices. Indices are 32 bit.
 * Only valid between frame_begin and frame_end. Pipelines with a depth mode draw first (the 3D scene
 * pass), then DepthMode_None pipelines on top; call order is kept within each group.
 */
void renderer_draw_indexed(renderer_t* renderer, const indexed_draw_desc_t* desc);

void renderer_draw_mesh(renderer_t* renderer, const material_t* material, const mesh_t* mesh, const mat4 matrix_model);
