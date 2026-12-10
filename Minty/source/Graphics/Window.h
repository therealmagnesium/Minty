#pragma once
#include "Core/Arena.h"
#include "Core/String.h"

typedef struct window_i window_t;
typedef struct input_i input_t;

typedef struct
{
    string_t title;
    s32 width;
    s32 height;
} window_desc_t;

window_t* window_make(arena_t* arena, const window_desc_t* desc);
void window_free(window_t* window);
void window_poll_events(window_t* window, input_t* input);

bool window_should_close(const window_t* window);
u32 window_get_width(const window_t* window);
u32 window_get_height(const window_t* window);
