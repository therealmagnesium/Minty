#pragma once
#include "Graphics/Texture.h"
#include "Graphics/Types.h"

/*
 * A framebuffer is an off-screen render target: up to k_MaxColorAttachments colour textures and an
 * optional depth texture, optionally multisampled.
 *
 * It is a plain value, like mesh_t: a bundle of texture handles. The textures themselves live in the
 * renderer's texture pool, so copying a framebuffer_t is free and a stale copy is detected (and logged)
 * instead of crashing. The attachments you can sample (framebuffer_get_color) are ordinary texture_t
 * handles: put them in a material, bind them with renderer_set_texture, or free the whole thing with
 * framebuffer_free. Everything still alive is released by renderer_free.
 *
 * Resizing replaces the GPU image behind the same texture handles, so existing copies of the
 * framebuffer_t and any material holding one of its textures stay valid.
 *
 * Rendering into one: renderer_begin_pass / renderer_end_pass (Renderer.h), with pipelines made for it
 * (pipeline_desc_t::target).
 */

constexpr u32 k_MaxColorAttachments = 4;

/* Formats you can render into AND sample from. Check with framebuffer_make: it logs and fails when
 * the GPU lacks one. RGBA16F is the usual HDR format, R11G11B10F is half the size (no alpha, less
 * precise) and good for bloom chains. */
typedef enum : u8
{
    RenderFormat_RGBA8 = 0,
    RenderFormat_RGBA8_SRGB, /* shaders write linear values, the hardware converts */
    RenderFormat_RGB10A2,
    RenderFormat_R11G11B10F,
    RenderFormat_RGBA16F,
    RenderFormat_RGBA32F,
    RenderFormat_R8,
    RenderFormat_Count
} render_format_t;

/* Every zero value is a sensible default: one RGBA8 colour attachment, no depth, no multisampling,
 * linear filtering. */
typedef struct
{
    u32 width; /* ignored when window_scale > 0 */
    u32 height;
    float window_scale; /* > 0: always window size * window_scale (1 = full size, 0.5 = half). 0: fixed size */

    u32 color_count; /* 0 means 1 */
    render_format_t color_formats[k_MaxColorAttachments];
    bool depth_only; /* no colour attachments at all, e.g. a shadow map. Needs has_depth */

    bool has_depth;
    bool sample_depth; /* also usable as a texture (framebuffer_get_depth). Not available with samples > 1 */

    /* 0 or 1 = off, or 2 / 4 / 8. Rendering happens into hidden multisampled textures and is resolved into
     * the textures framebuffer_get_color returns, which always have one sample per pixel. The GPU may not
     * support the number you ask for: the nearest lower one is used (framebuffer_get_samples tells). */
    u32 samples;

    texture_filter_t filter; /* how the attachments are sampled. They always clamp at the edges */
} framebuffer_desc_t;

typedef struct
{
    texture_t color[k_MaxColorAttachments];              /* resolved, sampleable. These are what you read from */
    texture_t color_multisampled[k_MaxColorAttachments]; /* hidden: only when samples > 1 */
    texture_t depth;
    u8 color_count;
    u8 samples; /* actual, 1 when multisampling is off */
} framebuffer_t;

constexpr framebuffer_t Stub_Framebuffer = {};

/* Check with framebuffer_is_valid: on failure this logs the reason and returns Stub_Framebuffer. */
[[nodiscard]] framebuffer_t framebuffer_make(renderer_t* renderer, const framebuffer_desc_t* desc);

/* Frees the attachments and zeroes *framebuffer. Safe to call on a null or already freed one. */
void framebuffer_free(renderer_t* renderer, framebuffer_t* framebuffer);

/* True while every attachment is alive. */
[[nodiscard]] bool framebuffer_is_valid(const renderer_t* renderer, framebuffer_t framebuffer);

/* Changes the size of a fixed-size framebuffer (the contents are lost). Does nothing for one made with
 * window_scale, which follows the window by itself at the start of every frame. */
bool framebuffer_resize(renderer_t* renderer, framebuffer_t framebuffer, u32 width, u32 height);

[[nodiscard]] u32 framebuffer_get_width(const renderer_t* renderer, framebuffer_t framebuffer);
[[nodiscard]] u32 framebuffer_get_height(const renderer_t* renderer, framebuffer_t framebuffer);
[[nodiscard]] u32 framebuffer_get_samples(framebuffer_t framebuffer);

/* The resolved colour attachment, null if `index` is out of range. */
[[nodiscard]] texture_t framebuffer_get_color(framebuffer_t framebuffer, u32 index);

/* Only sampleable when the framebuffer was made with sample_depth, otherwise sampling it gives white. */
[[nodiscard]] texture_t framebuffer_get_depth(framebuffer_t framebuffer);
