#pragma once
#include "Core/String.h"
#include "Graphics/Types.h"

/* A texture is referred to by a handle: copy it freely, free it once. A zeroed handle is "null". */

/* Fragment shader samplers a pipeline can use: layout(set = 2, binding = slot). */
constexpr u32 k_MaxTextureSlots = 4;

typedef enum : u8
{
    TextureColorSpace_SRGB = 0, /* color images: albedo, UI. Converted to linear when sampled */
    TextureColorSpace_Linear,   /* data: normal, roughness, metallic, masks */
} texture_color_space_t;

typedef enum : u8
{
    TextureFilter_Linear = 0,
    TextureFilter_Nearest, /* pixel art */
} texture_filter_t;

typedef enum : u8
{
    TextureWrap_Repeat = 0,
    TextureWrap_Clamp,
} texture_wrap_t;

/* All zeroes (apart from the size) is a sensible default: sRGB, linear filtering, repeat, mipmaps. */
typedef struct
{
    u32 width;  /* texture_make only; texture_load takes the size from the file */
    u32 height; /* texture_make only */
    texture_color_space_t color_space;
    texture_filter_t filter;
    texture_wrap_t wrap;
    bool no_mipmaps;
} texture_desc_t;

constexpr texture_t Stub_Texture = {};

/* pixels: width * height * 4 bytes of RGBA, top row first. The caller keeps ownership. */
[[nodiscard]] texture_t texture_make(renderer_t* renderer, const texture_desc_t* desc, const void* pixels);

/* PNG, JPG, TGA, BMP...  The path is relative to the executable. desc may be null for the defaults. */
[[nodiscard]] texture_t texture_load(renderer_t* renderer, string_t path, const texture_desc_t* desc);

/* Optional: every texture still alive is released by renderer_free. Safe to call mid-frame. */
void texture_free(renderer_t* renderer, texture_t texture);

[[nodiscard]] bool texture_is_valid(const renderer_t* renderer, texture_t texture);

/* 0 for a null or freed handle. */
[[nodiscard]] u32 texture_get_width(const renderer_t* renderer, texture_t texture);
[[nodiscard]] u32 texture_get_height(const renderer_t* renderer, texture_t texture);

/* 1x1 textures owned by the renderer, for materials with an empty slot. Do not free them. */
[[nodiscard]] texture_t texture_get_white(const renderer_t* renderer);
[[nodiscard]] texture_t texture_get_flat_normal(const renderer_t* renderer);
