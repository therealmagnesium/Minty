#include "Graphics/Texture.h"
#include "Graphics/Internal.h"
#include "Core/Log.h"

#include <stb_image.h>

#include <limits.h>
#include <string.h>

constexpr u32 k_TextureMaxSize = 16384;

__internal__ u32 texture_mip_count(u32 width, u32 height);
__internal__ bool texture_upload(renderer_t* renderer, SDL_GPUTexture* destination, const void* pixels, u32 width, u32 height, u32 mip_count);

texture_t texture_make(renderer_t* renderer, const texture_desc_t* desc, const void* pixels)
{
    if (renderer == nullptr || desc == nullptr || pixels == nullptr)
    {
        log_error("'texture_make' needs a renderer, a description and pixels");
        return Stub_Texture;
    }

    if (desc->width == 0 || desc->height == 0 || desc->width > k_TextureMaxSize || desc->height > k_TextureMaxSize ||
        desc->filter > TextureFilter_Nearest || desc->wrap > TextureWrap_Clamp)
    {
        log_error("'texture_make': invalid description (%ux%u, each side must be 1..%u)", desc->width, desc->height, k_TextureMaxSize);
        return Stub_Texture;
    }

    const u32 mip_count = desc->no_mipmaps ? 1 : texture_mip_count(desc->width, desc->height);
    const SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = desc->color_space == TextureColorSpace_SRGB ? SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB
                                                              : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        /* SDL builds mipmaps by rendering into them, hence COLOR_TARGET. */
        .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | (mip_count > 1 ? SDL_GPU_TEXTUREUSAGE_COLOR_TARGET : 0),
        .width = desc->width,
        .height = desc->height,
        .layer_count_or_depth = 1,
        .num_levels = mip_count,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    SDL_GPUTexture* const handle = SDL_CreateGPUTexture(renderer->handle_device, &info);
    if (handle == nullptr)
    {
        log_error("'SDL_CreateGPUTexture' failed: '%s'", SDL_GetError());
        return Stub_Texture;
    }

    if (!texture_upload(renderer, handle, pixels, desc->width, desc->height, mip_count))
    {
        SDL_ReleaseGPUTexture(renderer->handle_device, handle);
        return Stub_Texture;
    }

    void* slot = nullptr;
    const u64 id = pool_acquire(&renderer->textures, &slot);
    if (id == k_InvalidPoolID)
    {
        log_error("Out of texture slots (%u)! Raise 'k_RendererMaxTextures' in Graphics/Internal.h", k_RendererMaxTextures);
        SDL_ReleaseGPUTexture(renderer->handle_device, handle);
        return Stub_Texture;
    }

    struct texture_i* const texture = slot;
    *texture = (struct texture_i){
        .handle = handle,
        .sampler = renderer->samplers[desc->filter][desc->wrap],
        .width = desc->width,
        .height = desc->height,
        .format = info.format,
        .usage = info.usage,
        .samples = SDL_GPU_SAMPLECOUNT_1,
    };
    return (texture_t){ .id = id };
}

texture_t texture_load(renderer_t* renderer, string_t path, const texture_desc_t* desc)
{
    if (renderer == nullptr)
        return Stub_Texture;

    size_t size = 0;
    scratch_t scratch = scratch_begin(renderer->arena);
    const string_t path_resolved = path_resolve(renderer->arena, path);
    const char* const path_cstr = string_to_cstr(renderer->arena, path_resolved);
    void* const file = path_cstr != nullptr ? SDL_LoadFile(path_cstr, &size) : nullptr;
    scratch_end(scratch);

    if (file == nullptr)
    {
        log_error("Failed to load the texture file '%.*s': '%s'", string_arg(path), SDL_GetError());
        return Stub_Texture;
    }

    int width = 0;
    int height = 0;
    int channels = 0;
    stbi_uc* const pixels = size <= INT_MAX ? stbi_load_from_memory(file, (int)size, &width, &height, &channels, 4) : nullptr;
    SDL_free(file);

    if (pixels == nullptr)
    {
        log_error("Failed to decode the texture '%.*s': '%s'", string_arg(path), size <= INT_MAX ? stbi_failure_reason() : "file too large");
        return Stub_Texture;
    }

    texture_desc_t loaded = desc != nullptr ? *desc : (texture_desc_t){};
    loaded.width = (u32)width;
    loaded.height = (u32)height;

    const texture_t texture = texture_make(renderer, &loaded, pixels);
    stbi_image_free(pixels);
    return texture;
}

void texture_free(renderer_t* renderer, texture_t texture)
{
    if (renderer == nullptr)
        return;

    if (texture.id != 0 && (texture.id == renderer->texture_white.id || texture.id == renderer->texture_flat_normal.id))
    {
        log_warn("'texture_free': the default textures belong to the renderer");
        return;
    }

    struct texture_i* const item = pool_get(&renderer->textures, texture.id);
    if (item == nullptr)
        return;

    SDL_ReleaseGPUTexture(renderer->handle_device, item->handle); /* deferred by SDL until the GPU is done with it */
    (void)pool_release(&renderer->textures, texture.id);
}

bool texture_is_valid(const renderer_t* renderer, texture_t texture)
{
    return renderer != nullptr && pool_get(&renderer->textures, texture.id) != nullptr;
}

u32 texture_get_width(const renderer_t* renderer, texture_t texture)
{
    const struct texture_i* const item = renderer != nullptr ? pool_get(&renderer->textures, texture.id) : nullptr;
    return item != nullptr ? item->width : 0;
}

u32 texture_get_height(const renderer_t* renderer, texture_t texture)
{
    const struct texture_i* const item = renderer != nullptr ? pool_get(&renderer->textures, texture.id) : nullptr;
    return item != nullptr ? item->height : 0;
}

texture_t texture_get_white(const renderer_t* renderer) { return renderer->texture_white; }
texture_t texture_get_flat_normal(const renderer_t* renderer) { return renderer->texture_flat_normal; }

bool texture_system_make(renderer_t* renderer)
{
    for (u32 filter = 0; filter <= TextureFilter_Nearest; filter++)
    {
        for (u32 wrap = 0; wrap <= TextureWrap_Clamp; wrap++)
        {
            const SDL_GPUFilter sdl_filter = filter == TextureFilter_Linear ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
            const SDL_GPUSamplerAddressMode address = wrap == TextureWrap_Repeat ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT
                                                                                 : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
            const SDL_GPUSamplerCreateInfo info = {
                .min_filter = sdl_filter,
                .mag_filter = sdl_filter,
                .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR,
                .address_mode_u = address,
                .address_mode_v = address,
                .address_mode_w = address,
                .max_lod = 1000.0f, /* the default of 0 would never use the mipmaps */
            };
            renderer->samplers[filter][wrap] = SDL_CreateGPUSampler(renderer->handle_device, &info);
            if (renderer->samplers[filter][wrap] == nullptr)
            {
                log_error("'SDL_CreateGPUSampler' failed: '%s'", SDL_GetError());
                return false;
            }
        }
    }

    const texture_desc_t desc = { .width = 1, .height = 1, .color_space = TextureColorSpace_Linear };
    const u8 white[4] = { 255, 255, 255, 255 };
    const u8 flat_normal[4] = { 128, 128, 255, 255 }; /* (0, 0, 1) in tangent space */
    renderer->texture_white = texture_make(renderer, &desc, white);
    renderer->texture_flat_normal = texture_make(renderer, &desc, flat_normal);

    return texture_is_valid(renderer, renderer->texture_white) && texture_is_valid(renderer, renderer->texture_flat_normal);
}

void texture_system_free(renderer_t* renderer)
{
    for (u32 i = 0; i < renderer->textures.capacity; i++)
    {
        struct texture_i* const item = pool_at(&renderer->textures, i);
        if (item == nullptr)
            continue;

        SDL_ReleaseGPUTexture(renderer->handle_device, item->handle);
        (void)pool_release_at(&renderer->textures, i);
    }

    for (u32 filter = 0; filter <= TextureFilter_Nearest; filter++)
    {
        for (u32 wrap = 0; wrap <= TextureWrap_Clamp; wrap++)
        {
            if (renderer->samplers[filter][wrap] != nullptr)
                SDL_ReleaseGPUSampler(renderer->handle_device, renderer->samplers[filter][wrap]);
            renderer->samplers[filter][wrap] = nullptr;
        }
    }
}

__internal__ u32
texture_mip_count(u32 width, u32 height)
{
    u32 count = 1;
    for (u32 size = width > height ? width : height; size > 1; size /= 2)
        count++;
    return count;
}

/* Like buffer_upload: its own command buffer, so it works both in OnCreate and mid-frame. */
__internal__ bool
texture_upload(renderer_t* renderer, SDL_GPUTexture* destination, const void* pixels, u32 width, u32 height, u32 mip_count)
{
    SDL_GPUDevice* const device = renderer->handle_device;
    const u32 size = width * height * 4; /* at most 1 GiB, given k_TextureMaxSize */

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
    memcpy(mapped, pixels, size);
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

    const SDL_GPUTextureTransferInfo source = { .transfer_buffer = transfer, .pixels_per_row = width, .rows_per_layer = height };
    const SDL_GPUTextureRegion target = { .texture = destination, .w = width, .h = height, .d = 1 };
    SDL_UploadToGPUTexture(pass, &source, &target, false);
    SDL_EndGPUCopyPass(pass);

    if (mip_count > 1)
        SDL_GenerateMipmapsForGPUTexture(commands, destination); /* must be outside any pass */

    const bool is_submitted = SDL_SubmitGPUCommandBuffer(commands);
    if (!is_submitted)
        log_error("'SDL_SubmitGPUCommandBuffer' failed: '%s'", SDL_GetError());

    SDL_ReleaseGPUTransferBuffer(device, transfer);
    return is_submitted;
}
