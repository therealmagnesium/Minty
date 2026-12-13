#pragma once
#include "Core/Types.h"

typedef struct renderer_i renderer_t;

/*
 * A GPU buffer is referred to by a handle, never by a pointer. A zero-initialised handle is "null".
 * Handles are cheap to copy and safe to keep: using one after buffer_free is detected and logged
 * instead of touching whatever reused the slot.
 */
typedef struct
{
    u64 id;
} buffer_t;

/* A shader is referred to by a handle, never by a pointer. A zero-initialised handle is "null".
 * Handles are cheap to copy and safe to keep: using one after shader_free is detected and logged. */
typedef struct
{
    u64 id;
} shader_t;

typedef struct
{
    u64 id;
} pipeline_t;

typedef struct
{
    u64 id;
} texture_t;
