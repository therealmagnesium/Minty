#include "Graphics/Renderer.h"
#include "Graphics/Internal.h"
#include "Core/Log.h"

#ifdef MINTY_DEBUG
#define DEVICE_DEBUG_MODE true
#elifdef MINTY_RELEASE
#define DEVICE_DEBUG_MODE false
#endif

[[nodiscard]] renderer_t* renderer_make(arena_t* arena, window_t* window)
{
    scratch_t checkpoint = scratch_begin(arena);

    renderer_t* renderer = array_push(arena, renderer_t, 1);
    if (renderer == nullptr)
    {
        log_error("Failed to allocate memory for 'renderer_t' from the app's arena!");
        return nullptr;
    }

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

    log_info("The renderer was created successfully");
    renderer->handle_window = window->handle;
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
    SDL_ReleaseWindowFromGPUDevice(renderer->handle_device, renderer->handle_window);
    SDL_DestroyGPUDevice(renderer->handle_device);

    renderer->handle_window = nullptr;
    renderer->handle_device = nullptr;
}

void* renderer_frame_begin(renderer_t* renderer)
{
    renderer->command_buffer = SDL_AcquireGPUCommandBuffer(renderer->handle_device);
    if (renderer->command_buffer == nullptr)
        return nullptr;

    SDL_GPUTexture* swapchain = nullptr;
    if (SDL_WaitAndAcquireGPUSwapchainTexture(renderer->command_buffer, renderer->handle_window, &swapchain, nullptr, nullptr) && swapchain != nullptr)
    {
        const SDL_GPUColorTargetInfo target = {
            .texture = swapchain,
            .clear_color = { 0.08f, 0.09f, 0.12f, 1.0f },
            .load_op = SDL_GPU_LOADOP_CLEAR,
            .store_op = SDL_GPU_STOREOP_STORE,
        };

        return SDL_BeginGPURenderPass(renderer->command_buffer, &target, 1, nullptr);
    }

    return nullptr;
}

void renderer_frame_end(renderer_t* renderer, void* render_pass)
{
    if (render_pass != NULL)
        SDL_EndGPURenderPass(render_pass);

    SDL_SubmitGPUCommandBuffer(renderer->command_buffer);
}
