#include "Graphics/Window.h"
#include "Graphics/Internal.h"
#include "Core/Input.h"
#include "Core/Log.h"

#include <SDL3/SDL.h>

window_t* window_make(arena_t* arena, const window_desc_t* desc)
{
    if (arena == nullptr || desc == nullptr || desc->width <= 0 || desc->height <= 0)
    {
        log_error("'window_make' needs an arena, a description, and a positive width and height");
        return nullptr;
    }

    scratch_t checkpoint = scratch_begin(arena);

    window_t* window = array_push(arena, window_t, 1);
    if (window == nullptr)
    {
        log_error("Failed to allocate memory for 'window_t' from the app's arena!");
        scratch_end(checkpoint);
        return nullptr;
    }

    scratch_t scratch = scratch_begin(arena);
    {
        const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
        const char* title = string_to_cstr(arena, desc->title);

        if (title != nullptr)
            window->handle = SDL_CreateWindow(title, desc->width, desc->height, flags);
    }
    scratch_end(scratch);

    if (window->handle == nullptr)
    {
        log_error("Failed to create the SDL window handle!");
        scratch_end(checkpoint);
        return nullptr;
    }

    log_info("Window '%.*s' created successfully with dimensions [%dx%d]px", string_arg(desc->title), desc->width, desc->height);
    window->width = desc->width;
    window->height = desc->height;
    window->should_close = false;
    return window;
}

void window_free(window_t* window)
{
    if (window == nullptr)
    {
        log_warn("Call to 'window_free' on a null pointer, maybe an accidental double free?");
        return;
    }

    log_info("Destroying the window...");
    SDL_DestroyWindow(window->handle);

    window->handle = nullptr;
    window->width = 0;
    window->height = 0;
    window->should_close = true;
}

void window_poll_events(window_t* window, input_t* input)
{
    const bool input_is_valid = input != nullptr;
    if (input_is_valid)
        input_begin_frame(input);

    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        if (input_is_valid)
            input_process_event(input, &event);

        switch (event.type)
        {
            case SDL_EVENT_WINDOW_RESIZED:
                window->width = event.window.data1;
                window->height = event.window.data2;
                log_info("Window resized to [%ux%u]px", window->width, window->height);
                break;

            case SDL_EVENT_QUIT:
                log_info("Event 'SDL_EVENT_QUIT' fired, closing the window...");
                window->should_close = true;
                break;

            default:
                break;
        }
    }
}

bool window_should_close(const window_t* window) { return window->should_close; }
u32 window_get_width(const window_t* window) { return window->width; }
u32 window_get_height(const window_t* window) { return window->height; }
