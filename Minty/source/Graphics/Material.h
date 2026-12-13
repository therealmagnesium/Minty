#pragma once
#include "Core/Math.h"
#include "Core/Types.h"
#include "Graphics/Types.h"

typedef enum : u8
{
    MaterialMap_Albedo = 0,
    MaterialMap_Normal,
    MaterialMap_Metallic,
    MaterialMap_Roughness,
    MaterialMap_Count
} material_map_t;

typedef struct
{
    texture_t maps[MaterialMap_Count];
    vec4 albedo;
    float texture_tiling;
    pipeline_t pipeline;
} material_t;

constexpr material_t Stub_Material = {
    .albedo = k_Vec4One,
    .maps = {},
    .texture_tiling = 1.f
};

material_t material_make(renderer_t* renderer, pipeline_t pipeline);
void material_free(renderer_t* renderer, material_t* material);
void material_set_texture(material_t* material, const material_map_t map, const texture_t texture);
void material_remove_texture(material_t* material, const material_map_t map);
