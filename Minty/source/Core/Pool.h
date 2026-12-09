#pragma once
#include "Core/Arena.h"

/*
 * A fixed-capacity pool of equally sized items, addressed by 64-bit ids instead of pointers.
 *
 * An id is (generation << 32) | slot_index. Releasing a slot bumps its generation, so an id that
 * outlives its item simply stops resolving (pool_get returns nullptr) instead of pointing at
 * whatever reused the slot. Id 0 is never valid, so a zero-initialised handle is "null".
 *
 * All memory comes from the arena once, in pool_make. Nothing is allocated afterwards.
 */
typedef struct
{
    u8* items;
    u32* generations;
    u32* free_list; /* stack of free slot indices */
    u8* is_live;
    u32 capacity;
    u32 stride;
    u32 free_count;
} pool_t;

constexpr u64 k_InvalidPoolID = 0;

[[nodiscard]] bool pool_make(pool_t* pool, arena_t* arena, u32 capacity, u32 item_size);

/* Returns the new id and a zeroed item in *out_item, or k_PoolInvalidId when the pool is full. */
[[nodiscard]] u64 pool_acquire(pool_t* pool, void** out_item);

/* nullptr when the id is zero, stale, or out of range. */
[[nodiscard]] void* pool_get(const pool_t* pool, u64 id);
bool pool_release(pool_t* pool, u64 id);

/* Iteration: pool_at returns the item in a slot only if it is alive. */
[[nodiscard]] void* pool_at(const pool_t* pool, u32 index);
bool pool_release_at(pool_t* pool, u32 index);

[[nodiscard]] u32 pool_live_count(const pool_t* pool);
