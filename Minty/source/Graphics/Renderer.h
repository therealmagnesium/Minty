#pragma once
#include "Core/Arena.h"
#include "Graphics/Window.h"

typedef struct renderer_i renderer_t;

[[nodiscard]] renderer_t* renderer_make(arena_t* arena, window_t* window);
void renderer_free(renderer_t* renderer);
void* renderer_frame_begin(renderer_t* renderer);
void renderer_frame_end(renderer_t* renderer, void* render_pass);
