#include "Graphics/Material.h"
#include "Graphics/Pipeline.h"
#include "Graphics/Texture.h"
#include "Core/Log.h"

material_t material_make(renderer_t* renderer, pipeline_t pipeline)
{
    material_t material = Stub_Material;

    if (renderer == nullptr)
        return material;

    if (!pipeline_is_valid(renderer, pipeline))
        log_warn("Material created with invalid pipeline ID: %lu", pipeline.id);

    material.pipeline = pipeline;
    return material;
}

void material_free(renderer_t* renderer, material_t* material)
{
    if (renderer == nullptr || material == nullptr)
        return;

    for (u8 i = 0; i < MaterialMap_Count; i++)
        if (material->maps[i].id != 0)
            texture_free(renderer, material->maps[i]);
}

void material_set_texture(material_t* material, const material_map_t map, const texture_t texture)
{
    if (material == nullptr)
        return;

    material->maps[map] = texture;
}

void material_remove_texture(material_t* material, const material_map_t map)
{
    if (material == nullptr)
        return;

    material->maps[map] = Stub_Texture;
}
