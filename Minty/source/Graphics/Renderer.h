#pragma once
#include "Core/Arena.h"
#include "Graphics/Window.h"

typedef struct renderer_i renderer_t;

[[nodiscard]] renderer_t* renderer_make(arena_t* arena, window_t* window);
void renderer_free(renderer_t* renderer);

/* Call once per frame. frame_begin returns false when nothing can be drawn this frame
 * (e.g. the window is minimized); in that case skip drawing and do NOT call frame_end.
 * Between the two, draw calls only record commands; frame_end uploads, renders and submits. */
[[nodiscard]] bool renderer_frame_begin(renderer_t* renderer);
void renderer_frame_end(renderer_t* renderer);
