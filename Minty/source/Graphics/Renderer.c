#include "Graphics/Renderer.h"
#include "Graphics/Internal.h"
#include "Core/Log.h"

#ifdef MINTY_DEBUG
#define DEVICE_DEBUG_MODE true
#else
#define DEVICE_DEBUG_MODE false
#endif

__internal__ SDL_GPUTextureFormat renderer_pick_depth_format(SDL_GPUDevice* device);

renderer_t* renderer_make(arena_t* arena, window_t* window)
{
    scratch_t checkpoint = scratch_begin(arena);

    renderer_t* renderer = array_push(arena, renderer_t, 1);
    if (renderer == nullptr)
    {
        log_error("Failed to allocate memory for 'renderer_t' from the app's arena!");
        return nullptr;
    }

    renderer->arena = arena;
    renderer->handle_device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, DEVICE_DEBUG_MODE, nullptr);
    if (renderer->handle_device == nullptr)
    {
        log_error("'SDL_CreateGPUDevice' failed: '%s'", SDL_GetError());
        scratch_end(checkpoint);
        return nullptr;
    }

    if (!SDL_ClaimWindowForGPUDevice(renderer->handle_device, window->handle))
    {
        log_error("'SDL_ClaimWindowForGPUDevice' failed: '%s'", SDL_GetError());
        SDL_DestroyGPUDevice(renderer->handle_device);
        scratch_end(checkpoint);
        return nullptr;
    }

    renderer->handle_window = window->handle;
    renderer->color_format = SDL_GetGPUSwapchainTextureFormat(renderer->handle_device, renderer->handle_window);
    renderer->depth_format = renderer_pick_depth_format(renderer->handle_device);

    if (!pool_make(&renderer->shaders, arena, k_RendererMaxShaders, sizeof(struct shader_i)) ||
        !pool_make(&renderer->pipelines, arena, k_RendererMaxPipelines, sizeof(struct pipeline_i)))
    {
        log_error("Failed to allocate the renderer's shader and pipeline pools from the app's arena!");
        SDL_ReleaseWindowFromGPUDevice(renderer->handle_device, renderer->handle_window);
        SDL_DestroyGPUDevice(renderer->handle_device);
        scratch_end(checkpoint);
        return nullptr;
    }

    log_info("The renderer was created successfully");
    return renderer;
}

void renderer_free(renderer_t* renderer)
{
    if (renderer == nullptr)
    {
        log_warn("Call to 'renderer_free' on a null pointer, maybe an accidental double free?");
        return;
    }

    log_info("Releasing the window from the renderer's GPU device, and destroying said device...");
    SDL_WaitForGPUIdle(renderer->handle_device);
    pipeline_release_all(renderer); /* pipelines before the shaders they were built from */
    shader_release_all(renderer);
    SDL_ReleaseWindowFromGPUDevice(renderer->handle_device, renderer->handle_window);
    SDL_DestroyGPUDevice(renderer->handle_device);

    renderer->handle_window = nullptr;
    renderer->handle_device = nullptr;
}

bool renderer_frame_begin(renderer_t* renderer)
{
    if (renderer == nullptr || renderer->is_frame_active)
    {
        log_warn("'renderer_frame_begin' called with a null renderer, or while a frame is already active");
        return false;
    }

    renderer->command_buffer = SDL_AcquireGPUCommandBuffer(renderer->handle_device);
    if (renderer->command_buffer == nullptr)
    {
        log_error("'SDL_AcquireGPUCommandBuffer' failed: '%s'", SDL_GetError());
        return false;
    }

    SDL_GPUTexture* swapchain = nullptr;
    const bool is_acquired = SDL_WaitAndAcquireGPUSwapchainTexture(renderer->command_buffer, renderer->handle_window, &swapchain, nullptr, nullptr);
    if (!is_acquired || swapchain == nullptr)
    {
        if (!is_acquired)
            log_error("'SDL_WaitAndAcquireGPUSwapchainTexture' failed: '%s'", SDL_GetError());

        /* A null texture without an error means the window is minimized or hidden. */
        SDL_SubmitGPUCommandBuffer(renderer->command_buffer);
        renderer->command_buffer = nullptr;
        return false;
    }

    renderer->swapchain_texture = swapchain;
    renderer->is_frame_active = true;
    return true;
}

void renderer_frame_end(renderer_t* renderer)
{
    if (renderer == nullptr || !renderer->is_frame_active)
    {
        log_warn("'renderer_frame_end' called without a matching successful 'renderer_frame_begin'");
        return;
    }

    /* Later: a copy pass goes here to upload this frame's batched vertex/instance data.
     * Copy passes cannot happen inside a render pass, which is why the pass is not exposed. */

    const SDL_GPUColorTargetInfo target = {
        .texture = renderer->swapchain_texture,
        .clear_color = { 0.08f, 0.09f, 0.12f, 1.0f },
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
    };

    SDL_GPURenderPass* const pass = SDL_BeginGPURenderPass(renderer->command_buffer, &target, 1, nullptr);

    /* Later: bind pipelines and issue the recorded draw commands here. */
    if (pass != nullptr)
        SDL_EndGPURenderPass(pass);
    else
        log_error("'SDL_BeginGPURenderPass' failed: '%s'", SDL_GetError());

    SDL_SubmitGPUCommandBuffer(renderer->command_buffer);
    renderer->command_buffer = nullptr;
    renderer->swapchain_texture = nullptr;
    renderer->is_frame_active = false;
}

__internal__ SDL_GPUTextureFormat
renderer_pick_depth_format(SDL_GPUDevice* device)
{
    __persist__ const SDL_GPUTextureFormat candidates[] = {
        SDL_GPU_TEXTUREFORMAT_D32_FLOAT,
        SDL_GPU_TEXTUREFORMAT_D24_UNORM,
        SDL_GPU_TEXTUREFORMAT_D16_UNORM,
    };

    for (u32 i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++)
        if (SDL_GPUTextureSupportsFormat(device, candidates[i], SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET))
            return candidates[i];

    return SDL_GPU_TEXTUREFORMAT_D16_UNORM; /* required by the spec to be supported */
}
