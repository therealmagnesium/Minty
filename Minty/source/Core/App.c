#include "Core/App.h"
#include "Core/Log.h"
#include "Graphics/Window.h"

#include <SDL3/SDL.h>

app_t* app_make(arena_t* arena, const app_desc_t* desc)
{
    if (arena == nullptr || desc == nullptr)
        return nullptr;

    if (desc->callbacks[AppCallback_OnCreate] == nullptr ||
        desc->callbacks[AppCallback_OnShutdown] == nullptr ||
        desc->callbacks[AppCallback_OnUpdate] == nullptr)
    {
        log_error("Not all necessary app callbacks have been assigned to user-defined functions!");
        return nullptr;
    }

    scratch_t checkpoint = scratch_begin(arena);

    app_t* const app = array_push(arena, app_t, 1);
    if (app == nullptr)
    {
        log_error("Failed to allocate memory for 'app_t' from the app's arena!");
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
        app_free(app);
        scratch_end(checkpoint);
        return nullptr;
    }

    app->renderer = renderer_make(arena, app->window);
    if (app->renderer == nullptr)
    {
        log_error("Failed to initialize the renderer!");
        app_free(app);
        scratch_end(checkpoint);
        return nullptr;
    }

    log_info("Application '%.*s' was created successfully", string_arg(desc->name));
    app->is_running = true;
    app->arena = arena;
    app->desc = *desc;
    return app;
}

void app_free(app_t* app)
{
    if (app == nullptr)
        return;

    renderer_free(app->renderer);
    window_free(app->window);
    SDL_Quit();

    log_info("Shutting down the application '%.*s'...", string_arg(app->desc.name));
    app->is_running = false;
    app->window = nullptr;
    app->renderer = nullptr;
    app->desc = (app_desc_t){
        .name = (string_t){},
        .author = (string_t){},
        .startup_window_width = 0,
        .startup_window_height = 0,
        .type = AppType_2D
    };
}

void app_run(app_t* app)
{
    if (app == nullptr || app->arena == nullptr)
    {
        log_error("Cannot run an application with a null pointer reference!");
        return;
    }

    const app_callback_t callback_on_create = app->desc.callbacks[AppCallback_OnCreate];
    const app_callback_t callback_on_shutdown = app->desc.callbacks[AppCallback_OnShutdown];
    const app_callback_t callback_on_update = app->desc.callbacks[AppCallback_OnUpdate];
    const app_callback_t callback_on_render = app->desc.callbacks[AppCallback_OnRender];
    const app_callback_t callback_on_render_ui = app->desc.callbacks[AppCallback_OnRenderUI];

    callback_on_create();
    while (app->is_running)
    {
        window_poll_events(app->window);

        app->is_running = !window_should_close(app->window);
        if (!app->is_running)
            break;

        callback_on_update();

        void* render_pass = renderer_frame_begin(app->renderer);
        if (callback_on_render != NULL)
            callback_on_render();

        if (callback_on_render_ui != NULL)
            callback_on_render_ui();
        renderer_frame_end(app->renderer, render_pass);
    }
    callback_on_shutdown();
}

bool app_is_running(const app_t* app) { return app->is_running; }
app_type_t app_get_type(const app_t* app) { return app->desc.type; }
arena_t* app_get_arena(const app_t* app) { return app->arena; }
