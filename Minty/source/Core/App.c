#include "Core/App.h"
#include "Core/Log.h"
#include "Core/Types.h"
#include "Graphics/Window.h"

#include <SDL3/SDL.h>

struct app_i
{
    app_desc_t desc;
    arena_t* arena;
    input_t* input;
    window_t* window;
    renderer_t* renderer;
    u64 frame_ticks;
    float delta_time;
    bool is_running;
};

__internal__ void app_call(app_t* app, app_callback_type_t type);
__internal__ void app_quit(app_t* app);
__internal__ bool app_own_string(arena_t* arena, string_t source, string_t* destination);

app_t* app_make(arena_t* arena, const app_desc_t* desc)
{
    if (arena == nullptr || desc == nullptr)
        return nullptr;

    scratch_t checkpoint = scratch_begin(arena);

    app_t* const app = array_push(arena, app_t, 1);
    if (app == nullptr)
    {
        log_error("Failed to allocate memory for 'app_t' from the app's arena!");
        scratch_end(checkpoint);
        return nullptr;
    }

    app->desc = *desc;
    if (!app_own_string(arena, desc->name, &app->desc.name) ||
        !app_own_string(arena, desc->author, &app->desc.author))
    {
        log_error("Failed to copy the app's name and author into the app's arena!");
        scratch_end(checkpoint);
        return nullptr;
    }

    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        log_error("Failed to initialize SDL3!");
        scratch_end(checkpoint);
        return nullptr;
    }

    const window_desc_t desc_window = {
        .title = desc->name,
        .width = desc->startup_window_width,
        .height = desc->startup_window_height,
    };

    app->window = window_make(arena, &desc_window);
    if (app->window == nullptr)
    {
        log_error("Failed to initialize the window!");
        app_quit(app);
        scratch_end(checkpoint);
        return nullptr;
    }

    app->renderer = renderer_make(arena, app->window);
    if (app->renderer == nullptr)
    {
        log_error("Failed to initialize the renderer!");
        app_quit(app);
        scratch_end(checkpoint);
        return nullptr;
    }

    app->input = input_make(arena, app->window);
    if (app->input == nullptr)
    {
        log_error("Failed to initialize the input system!");
        app_quit(app);
        scratch_end(checkpoint);
        return nullptr;
    }

    log_info("Application '%.*s' was created successfully", string_arg(desc->name));
    app->is_running = true;
    app->arena = arena;
    return app;
}

void app_free(app_t* app)
{
    if (app == nullptr || app->arena == nullptr)
        return;

    log_info("Shutting down the application '%.*s'...", string_arg(app->desc.name));
    app_quit(app);
    app->desc = (app_desc_t){};
    app->arena = nullptr;
}

void app_run(app_t* app)
{
    if (app == nullptr || app->arena == nullptr)
    {
        log_error("Cannot run an application with a null pointer reference!");
        return;
    }

    app_call(app, AppCallback_OnCreate);
    app->frame_ticks = SDL_GetTicksNS();
    while (app->is_running)
    {
        const u64 now = SDL_GetTicksNS();
        app->delta_time = clampf((float)(now - app->frame_ticks) * 1e-9f, 0.f, 1.f);
        app->frame_ticks = now;
        window_poll_events(app->window, app->input);

        app->is_running = !window_should_close(app->window);
        if (!app->is_running)
            break;

        app_call(app, AppCallback_OnUpdate);

        if (renderer_frame_begin(app->renderer))
        {
            app_call(app, AppCallback_OnRender);
            app_call(app, AppCallback_OnRenderUI);

            renderer_frame_end(app->renderer);
        }
    }
    app_call(app, AppCallback_OnShutdown);
}

bool app_is_running(const app_t* app) { return app->is_running; }
float app_get_delta_time(const app_t* app) { return app->delta_time; }
app_type_t app_get_type(const app_t* app) { return app->desc.type; }
arena_t* app_get_arena(const app_t* app) { return app->arena; }
input_t* app_get_input(const app_t* app) { return app->input; }
renderer_t* app_get_renderer(const app_t* app) { return app->renderer; }
window_t* app_get_window(const app_t* app) { return app->window; }

__internal__ void
app_call(app_t* app, app_callback_type_t type)
{
    const app_callback_t callback = app->desc.callbacks[type];
    if (callback != nullptr)
        callback(app);
}

__internal__ void
app_quit(app_t* app)
{
    renderer_free(app->renderer);
    window_free(app->window);

    SDL_Quit();

    app->input = nullptr;
    app->renderer = nullptr;
    app->window = nullptr;
    app->is_running = false;
}

__internal__ bool
app_own_string(arena_t* arena, string_t source, string_t* destination)
{
    *destination = string_copy(arena, source);
    return source.size == 0 || destination->data != nullptr;
}
