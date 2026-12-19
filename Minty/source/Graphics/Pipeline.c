#include "Graphics/Pipeline.h"
#include "Graphics/Internal.h"
#include "Core/Log.h"

__internal__ SDL_GPUVertexElementFormat vertex_format_to_sdl(vertex_format_t format);
__internal__ SDL_GPUPrimitiveType topology_to_sdl(primitive_topology_t topology);
__internal__ SDL_GPUCullMode cull_mode_to_sdl(cull_mode_t mode);
__internal__ SDL_GPUColorTargetBlendState blend_mode_to_sdl(blend_mode_t mode);

pipeline_t pipeline_make(renderer_t* renderer, const pipeline_desc_t* desc)
{
    if (renderer == nullptr || desc == nullptr)
    {
        log_error("'pipeline_make' needs a renderer and a description");
        return Stub_Pipeline;
    }

    const struct shader_i* const vertex_shader = pool_get(&renderer->shaders, desc->vertex_shader.id);
    const struct shader_i* const fragment_shader = pool_get(&renderer->shaders, desc->fragment_shader.id);
    if (vertex_shader == nullptr || vertex_shader->stage != ShaderStage_Vertex)
    {
        log_error("'pipeline_make': 'vertex_shader' is not a valid vertex shader handle");
        return Stub_Pipeline;
    }
    if (fragment_shader == nullptr || fragment_shader->stage != ShaderStage_Fragment)
    {
        log_error("'pipeline_make': 'fragment_shader' is not a valid fragment shader handle");
        return Stub_Pipeline;
    }

    if (vertex_shader->sampler_count > 0 || fragment_shader->sampler_count > k_MaxTextureSlots)
    {
        log_error("'pipeline_make': textures are fragment-only, at most %u samplers", k_MaxTextureSlots);
        return Stub_Pipeline;
    }

    const vertex_layout_t* const layout = &desc->vertex_layout;
    if (layout->attribute_count > k_MaxVertexAttributes || (layout->attribute_count > 0 && layout->stride == 0))
    {
        log_error("'pipeline_make': invalid vertex layout (at most %u attributes, and a non-zero stride)", k_MaxVertexAttributes);
        return Stub_Pipeline;
    }

    SDL_GPUVertexAttribute attributes[k_MaxVertexAttributes] = {};
    for (u32 i = 0; i < layout->attribute_count; i++)
    {
        attributes[i] = (SDL_GPUVertexAttribute){
            .location = i,
            .buffer_slot = 0,
            .format = vertex_format_to_sdl(layout->attributes[i].format),
            .offset = layout->attributes[i].offset,
        };
    }

    const SDL_GPUVertexBufferDescription vertex_buffer = {
        .slot = 0,
        .pitch = layout->stride,
        .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
    };

    const bool has_depth = desc->depth_mode != DepthMode_None;

    /* The target decides the colour formats, the sample count and whether a depth attachment exists. */
    render_target_signature_t target = {};
    if (!render_target_signature_of(renderer, desc->target, has_depth, &target))
    {
        log_error("'pipeline_make': 'target' is not a valid framebuffer");
        return Stub_Pipeline;
    }
    if (has_depth && target.depth_format == SDL_GPU_TEXTUREFORMAT_INVALID)
    {
        log_error("'pipeline_make': a depth mode other than DepthMode_None needs a target with a depth attachment");
        return Stub_Pipeline;
    }

    SDL_GPUColorTargetDescription color_targets[k_MaxColorAttachments] = {};
    for (u32 i = 0; i < target.color_count; i++)
    {
        color_targets[i] = (SDL_GPUColorTargetDescription){
            .format = target.color_formats[i],
            .blend_state = blend_mode_to_sdl(desc->blend_mode),
        };
    }

    const SDL_GPUGraphicsPipelineCreateInfo info = {
        .vertex_shader = vertex_shader->handle,
        .fragment_shader = fragment_shader->handle,
        .vertex_input_state = {
            .vertex_buffer_descriptions = layout->attribute_count > 0 ? &vertex_buffer : nullptr,
            .num_vertex_buffers = layout->attribute_count > 0 ? 1u : 0u,
            .vertex_attributes = attributes,
            .num_vertex_attributes = layout->attribute_count,
        },
        .primitive_type = topology_to_sdl(desc->topology),
        .rasterizer_state = {
            .fill_mode = desc->fill_mode == FillMode_Wireframe ? SDL_GPU_FILLMODE_LINE : SDL_GPU_FILLMODE_FILL,
            .cull_mode = cull_mode_to_sdl(desc->cull_mode),
            .front_face = desc->front_face == FrontFace_Clockwise ? SDL_GPU_FRONTFACE_CLOCKWISE : SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE,
        },
        .multisample_state = { .sample_count = target.samples },
        .depth_stencil_state = {
            .compare_op = SDL_GPU_COMPAREOP_LESS,
            .enable_depth_test = has_depth,
            .enable_depth_write = desc->depth_mode == DepthMode_ReadWrite,
        },
        .target_info = {
            .color_target_descriptions = target.color_count > 0 ? color_targets : nullptr,
            .num_color_targets = target.color_count,
            .depth_stencil_format = has_depth ? target.depth_format : SDL_GPU_TEXTUREFORMAT_INVALID,
            .has_depth_stencil_target = has_depth,
        },
    };

    SDL_GPUGraphicsPipeline* const handle = SDL_CreateGPUGraphicsPipeline(renderer->handle_device, &info);
    if (handle == nullptr)
    {
        log_error("'SDL_CreateGPUGraphicsPipeline' failed: '%s'", SDL_GetError());
        return Stub_Pipeline;
    }

    void* slot = nullptr;
    const u64 id = pool_acquire(&renderer->pipelines, &slot);
    if (id == k_InvalidPoolID)
    {
        log_error("Out of pipeline slots (%u)! Raise 'k_RendererMaxPipelines' in Graphics/Internal.h", k_RendererMaxPipelines);
        SDL_ReleaseGPUGraphicsPipeline(renderer->handle_device, handle);
        return Stub_Pipeline;
    }

    struct pipeline_i* const pipeline = slot;
    pipeline->handle = handle;
    pipeline->depth_mode = desc->depth_mode;
    pipeline->sampler_count = fragment_shader->sampler_count;
    pipeline->target = target;
    return (pipeline_t){ .id = id };
}

void pipeline_free(renderer_t* renderer, pipeline_t pipeline)
{
    if (renderer == nullptr)
        return;

    struct pipeline_i* const item = pool_get(&renderer->pipelines, pipeline.id);
    if (item == nullptr)
    {
        log_warn("'pipeline_free' called with a null or already freed pipeline handle");
        return;
    }

    SDL_ReleaseGPUGraphicsPipeline(renderer->handle_device, item->handle); /* deferred by SDL until the GPU is done with it */
    (void)pool_release(&renderer->pipelines, pipeline.id);
}

bool pipeline_is_valid(const renderer_t* renderer, pipeline_t pipeline)
{
    return renderer != nullptr && pool_get(&renderer->pipelines, pipeline.id) != nullptr;
}

SDL_GPUGraphicsPipeline* pipeline_resolve(const renderer_t* renderer, pipeline_t pipeline)
{
    const struct pipeline_i* const item = pool_get(&renderer->pipelines, pipeline.id);
    return item != nullptr ? item->handle : nullptr;
}

void pipeline_release_all(renderer_t* renderer)
{
    for (u32 i = 0; i < renderer->pipelines.capacity; i++)
    {
        struct pipeline_i* const item = pool_at(&renderer->pipelines, i);
        if (item == nullptr)
            continue;

        SDL_ReleaseGPUGraphicsPipeline(renderer->handle_device, item->handle);
        (void)pool_release_at(&renderer->pipelines, i);
    }
}

__internal__ SDL_GPUVertexElementFormat
vertex_format_to_sdl(vertex_format_t format)
{
    switch (format)
    {
        case VertexFormat_Float1: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT;
        case VertexFormat_Float2: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
        case VertexFormat_Float3: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
        case VertexFormat_Float4: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
        case VertexFormat_Color8: return SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM;
    }
    return SDL_GPU_VERTEXELEMENTFORMAT_INVALID;
}

__internal__ SDL_GPUPrimitiveType
topology_to_sdl(primitive_topology_t topology)
{
    switch (topology)
    {
        case Topology_TriangleList: return SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        case Topology_TriangleStrip: return SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
        case Topology_LineList: return SDL_GPU_PRIMITIVETYPE_LINELIST;
        case Topology_PointList: return SDL_GPU_PRIMITIVETYPE_POINTLIST;
    }
    return SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
}

__internal__ SDL_GPUCullMode
cull_mode_to_sdl(cull_mode_t mode)
{
    switch (mode)
    {
        case CullMode_None: return SDL_GPU_CULLMODE_NONE;
        case CullMode_Back: return SDL_GPU_CULLMODE_BACK;
        case CullMode_Front: return SDL_GPU_CULLMODE_FRONT;
    }
    return SDL_GPU_CULLMODE_NONE;
}

__internal__ SDL_GPUColorTargetBlendState
blend_mode_to_sdl(blend_mode_t mode)
{
    SDL_GPUColorTargetBlendState blend = {
        .color_blend_op = SDL_GPU_BLENDOP_ADD,
        .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
        .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
        .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
        .enable_blend = mode != BlendMode_Opaque,
    };

    switch (mode)
    {
        case BlendMode_Opaque:
            break;
        case BlendMode_Alpha:
            blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
            blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            break;
        case BlendMode_Additive:
            blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
            blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            break;
        case BlendMode_Premultiplied:
            blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            break;
    }
    return blend;
}
