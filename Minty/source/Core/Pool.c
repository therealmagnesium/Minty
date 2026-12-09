#include "Core/Pool.h"

#include <string.h>

__internal__ u64 pool_make_id(u32 generation, u32 index) { return ((u64)generation << 32) | index; }

bool pool_make(pool_t* pool, arena_t* arena, u32 capacity, u32 item_size)
{
    if (pool == nullptr || arena == nullptr || capacity == 0 || item_size == 0)
        return false;

    const u64 stride = ((u64)item_size + 15u) & ~(u64)15u; /* keep every item 16-byte aligned */
    if (stride > UINT32_MAX || stride > UINT64_MAX / capacity)
        return false;

    scratch_t checkpoint = scratch_begin(arena);

    u8* const items = arena_push(arena, stride * capacity, alignof(max_align_t));
    u32* const generations = array_push(arena, u32, capacity);
    u32* const free_list = array_push(arena, u32, capacity);
    u8* const is_live = array_push(arena, u8, capacity);
    if (items == nullptr || generations == nullptr || free_list == nullptr || is_live == nullptr)
    {
        scratch_end(checkpoint);
        return false;
    }

    for (u32 i = 0; i < capacity; i++)
    {
        generations[i] = 1;
        free_list[i] = capacity - 1 - i; /* slot 0 is handed out first */
    }

    *pool = (pool_t){
        .items = items,
        .generations = generations,
        .free_list = free_list,
        .is_live = is_live,
        .capacity = capacity,
        .stride = (u32)stride,
        .free_count = capacity,
    };
    return true;
}

u64 pool_acquire(pool_t* pool, void** out_item)
{
    if (out_item != nullptr)
        *out_item = nullptr;

    if (pool == nullptr || pool->free_count == 0)
        return k_InvalidPoolID;

    const u32 index = pool->free_list[--pool->free_count];
    pool->is_live[index] = 1;

    void* const item = pool->items + (u64)index * pool->stride;
    memset(item, 0, pool->stride);
    if (out_item != nullptr)
        *out_item = item;

    return pool_make_id(pool->generations[index], index);
}

void* pool_get(const pool_t* pool, u64 id)
{
    if (pool == nullptr || id == k_InvalidPoolID)
        return nullptr;

    const u32 index = (u32)id;
    const u32 generation = (u32)(id >> 32);
    if (index >= pool->capacity || !pool->is_live[index] || pool->generations[index] != generation)
        return nullptr;

    return pool->items + (u64)index * pool->stride;
}

bool pool_release(pool_t* pool, u64 id)
{
    if (pool_get(pool, id) == nullptr)
        return false;

    return pool_release_at(pool, (u32)id);
}

void* pool_at(const pool_t* pool, u32 index)
{
    if (pool == nullptr || index >= pool->capacity || !pool->is_live[index])
        return nullptr;

    return pool->items + (u64)index * pool->stride;
}

bool pool_release_at(pool_t* pool, u32 index)
{
    if (pool == nullptr || index >= pool->capacity || !pool->is_live[index])
        return false;

    pool->is_live[index] = 0;
    if (++pool->generations[index] == 0) /* wrapped: 0 must stay invalid */
        pool->generations[index] = 1;

    pool->free_list[pool->free_count++] = index;
    return true;
}

u32 pool_live_count(const pool_t* pool) { return pool->capacity - pool->free_count; }
