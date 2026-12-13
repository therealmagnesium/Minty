#pragma once
#include "Core/Arena.h"
#include "Core/Input.h"
#include "Core/Math.h"
#include "Core/Pool.h"
#include "Core/Types.h"

#include "Graphics/Material.h"
#include "Graphics/Pipeline.h"
#include "Graphics/Shader.h"
#include "Graphics/Texture.h"

#include <SDL3/SDL.h>

/* Everything in here is private to the library: SDL types must never appear in a public header. */

/* The device is created for this one format. */
#define MINTY_SHADER_FORMAT SDL_GPU_SHADERFORMAT_SPIRV

struct window_i
{
    SDL_Window* handle;
    u32 width;
    u32 height;
    bool should_close;
};

struct shader_i
{
    SDL_GPUShader* handle;
    shader_stage_t stage;
    u32 sampler_count;
};

struct buffer_i
{
    SDL_GPUBuffer* handle;
    u32 size;
    u32 usage; /* buffer_usage_t flags */
};

struct pipeline_i
{
    SDL_GPUGraphicsPipeline* handle;
    depth_mode_t depth_mode;
    u32 sampler_count; /* of the fragment shader: how many slots to bind */
};

struct texture_i
{
    SDL_GPUTexture* handle;
    SDL_GPUSampler* sampler; /* borrowed from renderer_i::samplers */
    u32 width;
    u32 height;
};

/* Vertex uniform slot 0. Must match the block in the vertex shaders (std140). */
typedef struct
{
    mat4 model;
    mat4 view_projection;
} vertex_uniforms_t;

/* Fragment uniform slot 2. Must match the block in the fragment shaders (std140). */
typedef struct
{
    vec4 sun_direction_intensity;
    vec4 sun_color;
    vec4 material_albedo;
    vec3 camera_position;
    float texture_tiling;
} fragment_uniforms_t;

typedef struct
{
    vertex_uniforms_t vertex;
    fragment_uniforms_t fragment;
} uniforms_t;

/* One recorded renderer_draw_indexed call. Handles are resolved again when it is replayed, so freeing
 * something mid-frame drops the draw instead of using a dead pointer. */
typedef struct
{
    uniforms_t uniforms;
    material_t material;
    buffer_t buffer_vertex;
    buffer_t buffer_index;
    u32 index_count;
    texture_t textures[k_MaxTextureSlots];
} draw_command_t;

struct renderer_i
{
    arena_t* arena; /* the app's arena: only used for short scratch allocations */
    SDL_GPUDevice* handle_device;
    SDL_Window* handle_window;
    SDL_GPUCommandBuffer* command_buffer;
    SDL_GPUTexture* swapchain_texture;
    SDL_GPUTexture* depth_texture;     /* matches the swapchain size, recreated on resize */
    SDL_GPUTextureFormat color_format; /* swapchain format, baked into every pipeline */
    SDL_GPUTextureFormat depth_format; /* format of the scene depth buffer */
    pool_t buffers;                    /* items are struct buffer_i */
    pool_t shaders;                    /* items are struct shader_i */
    pool_t pipelines;                  /* items are struct pipeline_i */
    pool_t textures;                   /* items are struct texture_i */
    SDL_GPUSampler* samplers[2][2];    /* [texture_filter_t][texture_wrap_t] */
    texture_t texture_white;
    texture_t texture_flat_normal;
    texture_t current_textures[k_MaxTextureSlots]; /* set by renderer_set_texture */
    vec4 clear_color;
    mat4 view_projection;
    draw_command_t* draws; /* k_RendererMaxDraws entries, reused every frame */
    u32 draw_count;
    u32 depth_width;
    u32 depth_height;
    u32 frame_width; /* size of this frame's swapchain texture */
    u32 frame_height;
    bool is_frame_active;
};

/* Pool capacities. Creating more than this logs an error naming the constant to raise. */
constexpr u32 k_RendererMaxBuffers = 1024;
constexpr u32 k_RendererMaxShaders = 128;
constexpr u32 k_RendererMaxPipelines = 64;
constexpr u32 k_RendererMaxTextures = 256;
constexpr u32 k_RendererMaxDrawsPerFrame = 4096;

/* Called by window_poll_events: begin_frame first, then once per event. */
void input_begin_frame(input_t* input);
void input_process_event(input_t* input, const SDL_Event* event);

/* Used by the renderer when it draws recorded commands. nullptr if the handle is stale. */
[[nodiscard]] SDL_GPUGraphicsPipeline* pipeline_resolve(const renderer_t* renderer, pipeline_t pipeline);

/* nullptr if the handle is stale. */
[[nodiscard]] SDL_GPUBuffer* buffer_resolve(const renderer_t* renderer, buffer_t buffer);

/* Samplers and default textures. The pool must exist first; free also releases all textures. */
[[nodiscard]] bool texture_system_make(renderer_t* renderer);
void texture_system_free(renderer_t* renderer);

/* Called by renderer_free, pipelines first. */
void buffer_release_all(renderer_t* renderer);
void pipeline_release_all(renderer_t* renderer);
void shader_release_all(renderer_t* renderer);
