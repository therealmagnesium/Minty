
#include "Graphics/Framebuffer.h"
#include "Graphics/Internal.h"
#include "Core/Log.h"

constexpr u32 k_FramebufferMaxSize = 16384;

__internal__ SDL_GPUTextureFormat render_format_to_sdl(render_format_t format);
__internal__ SDL_GPUSampleCount sample_count_to_sdl(u32 samples);
__internal__ u32 framebuffer_scaled_size(u32 window_size, float scale);

/* ------------------------------------------------------------------------------------------------ */
/* Render target textures: ordinary pool entries, so a texture_t can name them. */

texture_t texture_make_target(renderer_t* renderer, u32 width, u32 height, SDL_GPUTextureFormat format,
                              SDL_GPUSampleCount samples, SDL_GPUTextureUsageFlags usage,
                              texture_filter_t filter, float window_scale)
{
    const SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = format,
        .usage = usage,
        .width = width,
        .height = height,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = samples,
    };
    SDL_GPUTexture* const handle = SDL_CreateGPUTexture(renderer->handle_device, &info);
    if (handle == nullptr)
    {
        log_error("'SDL_CreateGPUTexture' failed for a %ux%u render target: '%s'", width, height, SDL_GetError());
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
        .sampler = renderer->samplers[filter][TextureWrap_Clamp],
        .width = width,
        .height = height,
        .format = format,
        .usage = usage,
        .samples = samples,
        .window_scale = window_scale,
    };
    return (texture_t){ .id = id };
}

/* The new image goes into the same pool slot, so every texture_t / framebuffer_t copy stays valid. */
bool texture_recreate_target(renderer_t* renderer, struct texture_i* item, u32 width, u32 height)
{
    const SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = item->format,
        .usage = item->usage,
        .width = width,
        .height = height,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = item->samples,
    };
    SDL_GPUTexture* const handle = SDL_CreateGPUTexture(renderer->handle_device, &info);
    if (handle == nullptr)
    {
        log_error("'SDL_CreateGPUTexture' failed while resizing a render target to %ux%u: '%s'", width, height, SDL_GetError());
        return false;
    }

    SDL_ReleaseGPUTexture(renderer->handle_device, item->handle); /* deferred by SDL until the GPU is done with it */
    item->handle = handle;
    item->width = width;
    item->height = height;
    return true;
}

SDL_GPUTexture* texture_resolve(const renderer_t* renderer, texture_t texture)
{
    const struct texture_i* const item = pool_get(&renderer->textures, texture.id);
    return item != nullptr ? item->handle : nullptr;
}

void framebuffer_follow_window(renderer_t* renderer)
{
    for (u32 i = 0; i < renderer->textures.capacity; i++)
    {
        struct texture_i* const item = pool_at(&renderer->textures, i);
        if (item == nullptr || item->window_scale <= 0.f)
            continue;

        const u32 width = framebuffer_scaled_size(renderer->frame_width, item->window_scale);
        const u32 height = framebuffer_scaled_size(renderer->frame_height, item->window_scale);
        if (width != item->width || height != item->height)
        {
            log_info("Window-sized render target resized: %ux%u -> %ux%u", item->width, item->height, width, height);
            (void)texture_recreate_target(renderer, item, width, height);
        }
    }
}

/* ------------------------------------------------------------------------------------------------ */

framebuffer_t framebuffer_make(renderer_t* renderer, const framebuffer_desc_t* desc)
{
    if (renderer == nullptr || desc == nullptr)
    {
        log_error("'framebuffer_make' needs a renderer and a description");
        return Stub_Framebuffer;
    }

    SDL_GPUDevice* const device = renderer->handle_device;

    /* Resolve the description's defaults. */
    const bool is_window_sized = desc->window_scale > 0.f;
    int window_width = (int)renderer->frame_width; /* before the first frame this is still 0 */
    int window_height = (int)renderer->frame_height;
    if (is_window_sized && (window_width == 0 || window_height == 0))
        SDL_GetWindowSizeInPixels(renderer->handle_window, &window_width, &window_height);

    const u32 width = is_window_sized ? framebuffer_scaled_size((u32)window_width, desc->window_scale) : desc->width;
    const u32 height = is_window_sized ? framebuffer_scaled_size((u32)window_height, desc->window_scale) : desc->height;
    const u32 color_count = desc->depth_only ? 0 : (desc->color_count == 0 ? 1 : desc->color_count);

    if (width == 0 || height == 0 || width > k_FramebufferMaxSize || height > k_FramebufferMaxSize)
    {
        log_error("'framebuffer_make': invalid size %ux%u (each side must be 1..%u)", width, height, k_FramebufferMaxSize);
        return Stub_Framebuffer;
    }
    if (color_count > k_MaxColorAttachments)
    {
        log_error("'framebuffer_make': at most %u colour attachments", k_MaxColorAttachments);
        return Stub_Framebuffer;
    }
    if (desc->depth_only && !desc->has_depth)
    {
        log_error("'framebuffer_make': 'depth_only' needs 'has_depth'");
        return Stub_Framebuffer;
    }
    if (desc->filter > TextureFilter_Nearest)
    {
        log_error("'framebuffer_make': invalid filter");
        return Stub_Framebuffer;
    }
    if (desc->samples != 0 && desc->samples != 1 && desc->samples != 2 && desc->samples != 4 && desc->samples != 8)
    {
        log_error("'framebuffer_make': 'samples' must be 1, 2, 4 or 8 (got %u)", desc->samples);
        return Stub_Framebuffer;
    }

    SDL_GPUTextureFormat formats[k_MaxColorAttachments] = {};
    for (u32 i = 0; i < color_count; i++)
    {
        if (desc->color_formats[i] >= RenderFormat_Count)
        {
            log_error("'framebuffer_make': invalid colour format for attachment %u", i);
            return Stub_Framebuffer;
        }

        formats[i] = render_format_to_sdl(desc->color_formats[i]);
        if (!SDL_GPUTextureSupportsFormat(device, formats[i], SDL_GPU_TEXTURETYPE_2D,
                                          SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER))
        {
            log_error("'framebuffer_make': this GPU cannot render to and sample from colour format %u (attachment %u)",
                      (u32)desc->color_formats[i], i);
            return Stub_Framebuffer;
        }
    }

    /* The sample count has to be supported by every format involved, including depth. */
    u32 samples = desc->samples == 0 ? 1 : desc->samples;
    if (samples > 1 && desc->has_depth && desc->sample_depth)
    {
        log_error("'framebuffer_make': a multisampled depth buffer cannot be sampled (no depth resolve in SDL_GPU). "
                  "Use samples = 1 with 'sample_depth', or render depth to a colour attachment");
        return Stub_Framebuffer;
    }

    const u32 requested_samples = samples;
    while (samples > 1)
    {
        bool is_supported = !desc->has_depth || SDL_GPUTextureSupportsSampleCount(device, renderer->depth_format, sample_count_to_sdl(samples));
        for (u32 i = 0; i < color_count && is_supported; i++)
            is_supported = SDL_GPUTextureSupportsSampleCount(device, formats[i], sample_count_to_sdl(samples));
        if (is_supported)
            break;
        samples /= 2;
    }
    if (samples != requested_samples)
        log_warn("'framebuffer_make': %ux multisampling is not supported by this GPU here, using %ux", requested_samples, samples);

    const SDL_GPUSampleCount sdl_samples = sample_count_to_sdl(samples);
    const float window_scale = is_window_sized ? desc->window_scale : 0.f;

    if (desc->has_depth && desc->sample_depth &&
        !SDL_GPUTextureSupportsFormat(device, renderer->depth_format, SDL_GPU_TEXTURETYPE_2D,
                                      SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER))
    {
        log_error("'framebuffer_make': this GPU cannot sample its depth format");
        return Stub_Framebuffer;
    }

    framebuffer_t framebuffer = { .color_count = (u8)color_count, .samples = (u8)samples };
    bool is_ok = true;

    for (u32 i = 0; i < color_count && is_ok; i++)
    {
        framebuffer.color[i] = texture_make_target(renderer, width, height, formats[i], SDL_GPU_SAMPLECOUNT_1,
                                                   SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
                                                   desc->filter, window_scale);
        is_ok = framebuffer.color[i].id != 0;

        if (is_ok && samples > 1)
        {
            framebuffer.color_multisampled[i] = texture_make_target(renderer, width, height, formats[i], sdl_samples,
                                                                    SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
                                                                    desc->filter, window_scale);
            is_ok = framebuffer.color_multisampled[i].id != 0;
        }
    }

    if (is_ok && desc->has_depth)
    {
        const SDL_GPUTextureUsageFlags usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET |
                                               (desc->sample_depth ? SDL_GPU_TEXTUREUSAGE_SAMPLER : 0);
        framebuffer.depth = texture_make_target(renderer, width, height, renderer->depth_format, sdl_samples, usage,
                                                TextureFilter_Nearest, window_scale);
        is_ok = framebuffer.depth.id != 0;
    }

    if (!is_ok)
    {
        framebuffer_free(renderer, &framebuffer);
        return Stub_Framebuffer;
    }

    return framebuffer;
}

void framebuffer_free(renderer_t* renderer, framebuffer_t* framebuffer)
{
    if (renderer == nullptr || framebuffer == nullptr)
        return;

    for (u32 i = 0; i < k_MaxColorAttachments; i++)
    {
        texture_free(renderer, framebuffer->color[i]);
        texture_free(renderer, framebuffer->color_multisampled[i]);
    }
    texture_free(renderer, framebuffer->depth);

    *framebuffer = Stub_Framebuffer;
}

bool framebuffer_is_valid(const renderer_t* renderer, framebuffer_t framebuffer)
{
    if (renderer == nullptr || framebuffer.color_count > k_MaxColorAttachments)
        return false;

    if (framebuffer.color_count == 0 && framebuffer.depth.id == 0)
        return false; /* a zeroed framebuffer: nothing to render into */

    for (u32 i = 0; i < framebuffer.color_count; i++)
    {
        if (!texture_is_valid(renderer, framebuffer.color[i]))
            return false;
        if (framebuffer.samples > 1 && !texture_is_valid(renderer, framebuffer.color_multisampled[i]))
            return false;
    }

    return framebuffer.depth.id == 0 || texture_is_valid(renderer, framebuffer.depth);
}

bool framebuffer_resize(renderer_t* renderer, framebuffer_t framebuffer, u32 width, u32 height)
{
    if (!framebuffer_is_valid(renderer, framebuffer))
    {
        log_warn("'framebuffer_resize' called with a null or already freed framebuffer");
        return false;
    }
    if (width == 0 || height == 0 || width > k_FramebufferMaxSize || height > k_FramebufferMaxSize)
    {
        log_error("'framebuffer_resize': invalid size %ux%u (each side must be 1..%u)", width, height, k_FramebufferMaxSize);
        return false;
    }

    texture_t attachments[2 * k_MaxColorAttachments + 1];
    u32 count = 0;
    for (u32 i = 0; i < framebuffer.color_count; i++)
    {
        attachments[count++] = framebuffer.color[i];
        if (framebuffer.samples > 1)
            attachments[count++] = framebuffer.color_multisampled[i];
    }
    if (framebuffer.depth.id != 0)
        attachments[count++] = framebuffer.depth;

    struct texture_i* const first = pool_get(&renderer->textures, attachments[0].id);
    if (first->window_scale > 0.f)
        return true; /* follows the window: resized at the start of every frame */
    if (first->width == width && first->height == height)
        return true;

    bool is_ok = true;
    for (u32 i = 0; i < count; i++)
        is_ok = texture_recreate_target(renderer, pool_get(&renderer->textures, attachments[i].id), width, height) && is_ok;
    return is_ok;
}

u32 framebuffer_get_width(const renderer_t* renderer, framebuffer_t framebuffer)
{
    return texture_get_width(renderer, framebuffer.color_count > 0 ? framebuffer.color[0] : framebuffer.depth);
}

u32 framebuffer_get_height(const renderer_t* renderer, framebuffer_t framebuffer)
{
    return texture_get_height(renderer, framebuffer.color_count > 0 ? framebuffer.color[0] : framebuffer.depth);
}

u32 framebuffer_get_samples(framebuffer_t framebuffer) { return framebuffer.samples; }

texture_t framebuffer_get_color(framebuffer_t framebuffer, u32 index)
{
    return index < framebuffer.color_count ? framebuffer.color[index] : Stub_Texture;
}

texture_t framebuffer_get_depth(framebuffer_t framebuffer) { return framebuffer.depth; }

/* ------------------------------------------------------------------------------------------------ */
/* Pipeline / pass compatibility. */

bool render_target_signature_of(const renderer_t* renderer, const framebuffer_t* framebuffer, bool with_depth,
                                render_target_signature_t* out)
{
    *out = (render_target_signature_t){ .samples = SDL_GPU_SAMPLECOUNT_1, .depth_format = SDL_GPU_TEXTUREFORMAT_INVALID };

    if (framebuffer == nullptr)
    {
        out->color_count = 1;
        out->color_formats[0] = renderer->color_format;
        if (with_depth)
            out->depth_format = renderer->depth_format;
        return true;
    }

    if (!framebuffer_is_valid(renderer, *framebuffer))
        return false;

    out->color_count = framebuffer->color_count;
    for (u32 i = 0; i < framebuffer->color_count; i++)
    {
        const struct texture_i* const texture = pool_get(&renderer->textures, framebuffer->color[i].id);
        out->color_formats[i] = texture->format;
    }

    out->samples = sample_count_to_sdl(framebuffer->samples);
    if (with_depth && framebuffer->depth.id != 0)
        out->depth_format = ((const struct texture_i*)pool_get(&renderer->textures, framebuffer->depth.id))->format;
    return true;
}

bool render_target_signature_equal(const render_target_signature_t* a, const render_target_signature_t* b)
{
    if (a->color_count != b->color_count || a->samples != b->samples || a->depth_format != b->depth_format)
        return false;

    for (u32 i = 0; i < a->color_count; i++)
        if (a->color_formats[i] != b->color_formats[i])
            return false;
    return true;
}

/* ------------------------------------------------------------------------------------------------ */

__internal__ SDL_GPUTextureFormat
render_format_to_sdl(render_format_t format)
{
    switch (format)
    {
        case RenderFormat_RGBA8: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        case RenderFormat_RGBA8_SRGB: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
        case RenderFormat_RGB10A2: return SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM;
        case RenderFormat_R11G11B10F: return SDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT;
        case RenderFormat_RGBA16F: return SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
        case RenderFormat_RGBA32F: return SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
        case RenderFormat_R8: return SDL_GPU_TEXTUREFORMAT_R8_UNORM;
        case RenderFormat_Count: break;
    }
    return SDL_GPU_TEXTUREFORMAT_INVALID;
}

__internal__ SDL_GPUSampleCount
sample_count_to_sdl(u32 samples)
{
    switch (samples)
    {
        case 2: return SDL_GPU_SAMPLECOUNT_2;
        case 4: return SDL_GPU_SAMPLECOUNT_4;
        case 8: return SDL_GPU_SAMPLECOUNT_8;
        default: return SDL_GPU_SAMPLECOUNT_1;
    }
}

__internal__ u32
framebuffer_scaled_size(u32 window_size, float scale)
{
    const u32 size = (u32)((float)window_size * scale + 0.5f);
    return size == 0 ? 1 : size;
}
