#pragma once
#include "Graphics/Framebuffer.h"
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

/*
 * Render passes
 *
 * Draws made outside renderer_begin_pass / renderer_end_pass go to the window, as before. A pass sends
 * the draws made inside it to a framebuffer instead (or to the window, with a different clear/load
 * behaviour). Passes run in the order they were begun, then the window draws that are outside any pass.
 * That makes the usual post-processing chain work without thinking about order:
 *
 *     renderer_begin_pass(renderer, &(render_pass_desc_t){ .target = &hdr });   // 1. scene into HDR
 *     renderer_begin_camera3D(renderer, &camera);
 *     renderer_draw_mesh(...);
 *     renderer_end_pass(renderer);
 *     renderer_draw_fullscreen(renderer, &tonemap);                              // 2. HDR -> window
 *
 * Only draws recorded in a pass whose pipelines were made for the same target are drawn; the others are
 * skipped with an error (pipeline_desc_t::target).
 */

typedef enum : u8
{
    LoadOp_Clear = 0,
    LoadOp_Load,     /* keep what the previous pass left */
    LoadOp_DontCare, /* contents undefined: the draws are going to cover everything */
} load_op_t;

typedef struct
{
    const framebuffer_t* target; /* nullptr: the window */
    load_op_t color_load;
    load_op_t depth_load;                     /* depth is cleared to 1, pipelines compare with "less" */
    vec4 clear_colors[k_MaxColorAttachments]; /* LINEAR values, one per colour attachment (zero: transparent black) */
    bool no_depth;                            /* ignore the depth attachment: pipelines with DepthMode_None only. For overlays */
    /* Optimisations: after the pass, the multisampled colour / the depth are undefined, so the next pass
     * must clear them instead of loading. Resolved colour (what you sample) is always kept. */
    bool discard_msaa;
    bool discard_depth;
} render_pass_desc_t;

/* Not nestable, at most k_RendererMaxPassesPerFrame per frame. frame_end closes a forgotten one. */
void renderer_begin_pass(renderer_t* renderer, const render_pass_desc_t* desc);
void renderer_end_pass(renderer_t* renderer);

/*
 * Draws one full-screen triangle with the material's pipeline and textures (no vertex buffer: the
 * pipeline needs an empty vertex layout). The material's maps feed the fragment samplers, and
 * material.albedo reaches the shader as the fragment uniform of the same name, which post-process
 * shaders can use for parameters such as the exposure.
 */
void renderer_draw_fullscreen(renderer_t* renderer, const material_t* material);
