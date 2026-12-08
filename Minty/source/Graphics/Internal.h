#pragma once
#include "Core/Types.h"
#include <SDL3/SDL.h>

struct window_i
{
    SDL_Window* handle;
    u32 width;
    u32 height;
    bool should_close;
};

struct renderer_i
{
    SDL_GPUDevice* handle_device;
    SDL_Window* handle_window;
    SDL_GPUCommandBuffer* command_buffer;
};
