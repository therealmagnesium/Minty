#include "Sandbox.h"
#include <Minty.h>

int main(void)
{
    arena_t arena_main;
    if (!arena_make(&arena_main, MB(4)))
        return 1;

    const app_desc_t desc_app = {
        .callbacks[AppCallback_OnCreate] = sandbox_on_create,
        .callbacks[AppCallback_OnShutdown] = sandbox_on_shutdown,
        .callbacks[AppCallback_OnUpdate] = sandbox_on_update,
        .callbacks[AppCallback_OnRender] = sandbox_on_render,
        .callbacks[AppCallback_OnRenderUI] = sandbox_on_render_ui,

        .name = string_make("Minty Sandbox"),
        .author = string_make("Magnus Ahlstromer V"),
        .startup_window_width = 1280,
        .startup_window_height = 768,
        .type = AppType_3D,
    };

    app_t* const app = app_make(&arena_main, &desc_app);
    if (app == nullptr)
    {
        log_error("Failed to initialize the app!");
        arena_free(&arena_main);
        return 1;
    }

    app_run(app);
    app_free(app);

    arena_free(&arena_main);

    return 0;
}
