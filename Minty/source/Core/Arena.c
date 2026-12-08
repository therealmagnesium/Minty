#include "Core/Arena.h"

#include <stdlib.h>
#include <string.h>

bool arena_make(arena_t* arena, u64 capacity)
{
    arena->base = malloc(capacity);
    arena->capacity = arena->base != nullptr ? capacity : 0;
    arena->offset = 0;
    return arena->base != nullptr;
}

void arena_free(arena_t* arena)
{
    free(arena->base);
    *arena = (arena_t){};
}

void* arena_push(arena_t* arena, u64 size, u64 align)
{
    const uintptr_t current = (uintptr_t)arena->base + arena->offset;
    const u64 padding = (u64)(-current & (uintptr_t)(align - 1));
    const u64 remaining = arena->capacity - arena->offset;

    if (padding > remaining || size > remaining - padding)
        return nullptr;

    void* const pointer = arena->base + arena->offset + padding;
    arena->offset += padding + size;
    memset(pointer, 0, size);
    return pointer;
}

void arena_reset(arena_t* arena) { arena->offset = 0; }

scratch_t scratch_begin(arena_t* arena) { return (scratch_t){ arena, arena->offset }; }
void scratch_end(scratch_t temp_arena) { temp_arena.arena->offset = temp_arena.offset; }
