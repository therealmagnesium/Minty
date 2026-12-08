#pragma once
#include "Core/Types.h"

#include <stdalign.h>
#include <stddef.h>

typedef struct
{
    unsigned char* base;
    u64 capacity;
    u64 offset;
} arena_t;

/* A saved position, used to free everything allocated after it. */
typedef struct
{
    arena_t* arena;
    u64 offset;
} scratch_t;

bool arena_make(arena_t* arena, u64 capacity); /* 1 on success, 0 on failure */
void arena_free(arena_t* arena);
void* arena_push(arena_t* arena, u64 size, u64 align); /* zeroed; NULL if full */
void arena_reset(arena_t* arena);

scratch_t scratch_begin(arena_t* a);
void scratch_end(scratch_t scratch);

#define array_push(a, T, n) \
    ((T*)arena_push((a), sizeof(T) * (u64)(n), alignof(T)))
