#include "Graphics/Buffer.h"
#include "Graphics/Renderer.h"
#include "Graphics/Internal.h"
#include "Core/Log.h"

#include <string.h>

constexpr u32 k_BufferUsageMask = BufferUsage_Vertex | BufferUsage_Index | BufferUsage_Storage;

__internal__ SDL_GPUBufferUsageFlags buffer_usage_to_sdl(u32 usage);
__internal__ bool buffer_upload(renderer_t* renderer, SDL_GPUBuffer* destination, u32 offset, const void* data, u32 size, bool cycle);

buffer_t buffer_make(renderer_t* renderer, const buffer_desc_t* desc, const void* data)
{
    if (renderer == nullptr || desc == nullptr)
    {
        log_error("'buffer_make' needs a renderer and a description");
        return Stub_Buffer;
    }

    if (desc->size == 0 || desc->usage == 0 || (desc->usage & ~k_BufferUsageMask) != 0)
    {
        log_error("'buffer_make' needs a non-zero size and at least one valid 'BufferUsage_*' flag");
        return Stub_Buffer;
    }

    void* slot = nullptr;
    const u64 id = pool_acquire(&renderer->buffers, &slot);
    if (id == k_InvalidPoolID)
    {
        log_error("Out of buffer slots (%u)! Raise 'k_RendererMaxBuffers' in Graphics/Internal.h", k_RendererMaxBuffers);
        return Stub_Buffer;
    }

    /* The name is only a debug label: if copying it fails the buffer is still created. */
    SDL_PropertiesID props = 0;
    scratch_t scratch = scratch_begin(renderer->arena);
    if (desc->name.size > 0)
    {
        const char* const name = string_to_cstr(renderer->arena, desc->name);
        if (name != nullptr)
        {
            props = SDL_CreateProperties();
            if (props != 0)
                SDL_SetStringProperty(props, SDL_PROP_GPU_BUFFER_CREATE_NAME_STRING, name); /* SDL copies it */
        }
    }

    const SDL_GPUBufferCreateInfo info = {
        .usage = buffer_usage_to_sdl(desc->usage),
        .size = desc->size,
        .props = props,
    };
    SDL_GPUBuffer* const handle = SDL_CreateGPUBuffer(renderer->handle_device, &info);

    if (props != 0)
        SDL_DestroyProperties(props);
    scratch_end(scratch);

    if (handle == nullptr)
    {
        log_error("'SDL_CreateGPUBuffer' failed: '%s'", SDL_GetError());
        (void)pool_release(&renderer->buffers, id);
        return Stub_Buffer;
    }

    if (data != nullptr && !buffer_upload(renderer, handle, 0, data, desc->size, false))
    {
        SDL_ReleaseGPUBuffer(renderer->handle_device, handle);
        (void)pool_release(&renderer->buffers, id);
        return Stub_Buffer;
    }

    struct buffer_i* const buffer = slot;
    buffer->handle = handle;
    buffer->size = desc->size;
    buffer->usage = desc->usage;
    return (buffer_t){ .id = id };
}

buffer_t buffer_make_vertex(renderer_t* renderer, const void* data, u32 size)
{
    return buffer_make(renderer, &(buffer_desc_t){ .usage = BufferUsage_Vertex, .size = size }, data);
}

buffer_t buffer_make_index(renderer_t* renderer, const void* data, u32 size)
{
    return buffer_make(renderer, &(buffer_desc_t){ .usage = BufferUsage_Index, .size = size }, data);
}

buffer_t buffer_make_storage(renderer_t* renderer, const void* data, u32 size)
{
    return buffer_make(renderer, &(buffer_desc_t){ .usage = BufferUsage_Storage, .size = size }, data);
}

bool buffer_update(renderer_t* renderer, buffer_t buffer, u32 offset, const void* data, u32 size)
{
    if (renderer == nullptr || data == nullptr || size == 0)
    {
        log_error("'buffer_update' needs a renderer, data, and a non-zero size");
        return false;
    }

    const struct buffer_i* const item = pool_get(&renderer->buffers, buffer.id);
    if (item == nullptr)
    {
        log_error("'buffer_update' called with a null or freed buffer handle");
        return false;
    }

    if ((u64)offset + size > item->size)
    {
        log_error("'buffer_update': writing %u bytes at offset %u overflows a %u byte buffer", size, offset, item->size);
        return false;
    }

    /* Replacing every byte lets SDL hand the buffer a fresh backing store if the GPU is still reading
     * the old one, so we never stall. A partial write must keep the other bytes, so it cannot cycle. */
    const bool replaces_everything = offset == 0 && size == item->size;
    return buffer_upload(renderer, item->handle, offset, data, size, replaces_everything);
}

void buffer_free(renderer_t* renderer, buffer_t buffer)
{
    if (renderer == nullptr)
        return;

    struct buffer_i* const item = pool_get(&renderer->buffers, buffer.id);
    if (item == nullptr)
    {
        log_warn("'buffer_free' called with a null or already freed buffer handle");
        return;
    }

    SDL_ReleaseGPUBuffer(renderer->handle_device, item->handle); /* deferred by SDL until the GPU is done with it */
    (void)pool_release(&renderer->buffers, buffer.id);
}

bool buffer_is_valid(const renderer_t* renderer, buffer_t buffer)
{
    return renderer != nullptr && pool_get(&renderer->buffers, buffer.id) != nullptr;
}

u32 buffer_get_size(const renderer_t* renderer, buffer_t buffer)
{
    const struct buffer_i* const item = renderer != nullptr ? pool_get(&renderer->buffers, buffer.id) : nullptr;
    return item != nullptr ? item->size : 0;
}

u32 buffer_get_usage(const renderer_t* renderer, buffer_t buffer)
{
    const struct buffer_i* const item = renderer != nullptr ? pool_get(&renderer->buffers, buffer.id) : nullptr;
    return item != nullptr ? item->usage : 0;
}

SDL_GPUBuffer* buffer_resolve(const renderer_t* renderer, buffer_t buffer)
{
    const struct buffer_i* const item = pool_get(&renderer->buffers, buffer.id);
    return item != nullptr ? item->handle : nullptr;
}

void buffer_release_all(renderer_t* renderer)
{
    for (u32 i = 0; i < renderer->buffers.capacity; i++)
    {
        struct buffer_i* const item = pool_at(&renderer->buffers, i);
        if (item == nullptr)
            continue;

        SDL_ReleaseGPUBuffer(renderer->handle_device, item->handle);
        (void)pool_release_at(&renderer->buffers, i);
    }
}

__internal__ SDL_GPUBufferUsageFlags
buffer_usage_to_sdl(u32 usage)
{
    SDL_GPUBufferUsageFlags flags = 0;
    if (usage & BufferUsage_Vertex)
        flags |= SDL_GPU_BUFFERUSAGE_VERTEX;
    if (usage & BufferUsage_Index)
        flags |= SDL_GPU_BUFFERUSAGE_INDEX;
    if (usage & BufferUsage_Storage)
        flags |= SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
    return flags;
}

/*
 * GPU buffers live in GPU-only memory, so every write goes through a CPU-visible transfer buffer and a
 * copy pass. This does that immediately on a command buffer of its own, which is why it works both
 * before the first frame (OnCreate) and in the middle of one: the frame's draws are only recorded in
 * renderer_frame_end, after this has been submitted.
 *
 * SDL keeps a released transfer buffer alive until the submitted copy has finished with it.
 */
__internal__ bool
buffer_upload(renderer_t* renderer, SDL_GPUBuffer* destination, u32 offset, const void* data, u32 size, bool cycle)
{
    SDL_GPUDevice* const device = renderer->handle_device;

    const SDL_GPUTransferBufferCreateInfo transfer_info = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
        .size = size,
    };
    SDL_GPUTransferBuffer* const transfer = SDL_CreateGPUTransferBuffer(device, &transfer_info);
    if (transfer == nullptr)
    {
        log_error("'SDL_CreateGPUTransferBuffer' failed: '%s'", SDL_GetError());
        return false;
    }

    void* const mapped = SDL_MapGPUTransferBuffer(device, transfer, false);
    if (mapped == nullptr)
    {
        log_error("'SDL_MapGPUTransferBuffer' failed: '%s'", SDL_GetError());
        SDL_ReleaseGPUTransferBuffer(device, transfer);
        return false;
    }
    memcpy(mapped, data, size);
    SDL_UnmapGPUTransferBuffer(device, transfer);

    SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(device);
    if (commands == nullptr)
    {
        log_error("'SDL_AcquireGPUCommandBuffer' failed: '%s'", SDL_GetError());
        SDL_ReleaseGPUTransferBuffer(device, transfer);
        return false;
    }

    SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands);
    if (pass == nullptr)
    {
        log_error("'SDL_BeginGPUCopyPass' failed: '%s'", SDL_GetError());
        SDL_CancelGPUCommandBuffer(commands);
        SDL_ReleaseGPUTransferBuffer(device, transfer);
        return false;
    }

    const SDL_GPUTransferBufferLocation source = { .transfer_buffer = transfer, .offset = 0 };
    const SDL_GPUBufferRegion target = { .buffer = destination, .offset = offset, .size = size };
    SDL_UploadToGPUBuffer(pass, &source, &target, cycle);
    SDL_EndGPUCopyPass(pass);

    const bool is_submitted = SDL_SubmitGPUCommandBuffer(commands);
    if (!is_submitted)
        log_error("'SDL_SubmitGPUCommandBuffer' failed: '%s'", SDL_GetError());

    SDL_ReleaseGPUTransferBuffer(device, transfer);
    return is_submitted;
}
