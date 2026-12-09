#pragma once
#include "Core/Arena.h"
#include "Core/Pool.h"
#include "Core/Types.h"
#include "Graphics/Pipeline.h"
#include "Graphics/Shader.h"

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
};

struct pipeline_i
{
    SDL_GPUGraphicsPipeline* handle;
    depth_mode_t depth_mode;
};

struct renderer_i
{
    arena_t* arena; /* the app's arena: only used for short scratch allocations */
    SDL_GPUDevice* handle_device;
    SDL_Window* handle_window;
    SDL_GPUCommandBuffer* command_buffer;
    SDL_GPUTexture* swapchain_texture;
    SDL_GPUTextureFormat color_format; /* swapchain format, baked into every pipeline */
    SDL_GPUTextureFormat depth_format; /* format of the scene depth buffer */
    pool_t shaders;                    /* items are struct shader_i */
    pool_t pipelines;                  /* items are struct pipeline_i */
    bool is_frame_active;
};

/* Pool capacities. Creating more than this logs an error naming the constant to raise. */
constexpr u32 k_RendererMaxShaders = 128;
constexpr u32 k_RendererMaxPipelines = 64;

/* Used by the renderer when it draws recorded commands. nullptr if the handle is stale. */
[[nodiscard]] SDL_GPUGraphicsPipeline* pipeline_resolve(const renderer_t* renderer, pipeline_t pipeline);

/* Called by renderer_free, pipelines first. */
void pipeline_release_all(renderer_t* renderer);
void shader_release_all(renderer_t* renderer);
