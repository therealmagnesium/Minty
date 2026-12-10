#pragma once
#include "Core/Input.h"
#include "Core/Types.h"
#include "Core/String.h"
#include "Graphics/Window.h"
#include "Graphics/Renderer.h"

typedef struct app_i app_t;

typedef void (*app_callback_t)(app_t* app);
constexpr u8 k_AppCallbackCount = 5;

typedef enum : u8
{
    AppType_2D = 0,
    AppType_3D
} app_type_t;

typedef enum : u8
{
    AppCallback_OnCreate = 0,
    AppCallback_OnShutdown,
    AppCallback_OnUpdate,
    AppCallback_OnRender,
    AppCallback_OnRenderUI,
} app_callback_type_t;

typedef struct
{
    app_callback_t callbacks[k_AppCallbackCount];
    string_t name;
    string_t author;
    s32 startup_window_width;
    s32 startup_window_height;
    app_type_t type;
} app_desc_t;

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

[[nodiscard]] app_t* app_make(arena_t* arena, const app_desc_t* desc);
void app_free(app_t* app);
void app_run(app_t* app);

[[nodiscard]] bool app_is_running(const app_t* app);
[[nodiscard]] float app_get_delta_time(const app_t* app);
[[nodiscard]] app_type_t app_get_type(const app_t* app);
[[nodiscard]] arena_t* app_get_arena(const app_t* app);
[[nodiscard]] input_t* app_get_input(const app_t* app);
[[nodiscard]] renderer_t* app_get_renderer(const app_t* app);
[[nodiscard]] window_t* app_get_window(const app_t* app);
