#include "Graphics/Renderer.h"
#include "Graphics/Internal.h"
#include "Graphics/Buffer.h"

#include "Core/Log.h"

#ifdef MINTY_DEBUG
#define DEVICE_DEBUG_MODE true
#else
#define DEVICE_DEBUG_MODE false
#endif

__internal__ SDL_GPUTextureFormat renderer_pick_depth_format(SDL_GPUDevice* device);
__internal__ bool renderer_ensure_depth_texture(renderer_t* renderer);
__internal__ void renderer_replay(renderer_t* renderer, SDL_GPURenderPass* pass, bool is_depth_pass);

renderer_t* renderer_make(arena_t* arena, window_t* window)
{
    scratch_t checkpoint = scratch_begin(arena);

    renderer_t* renderer = array_push(arena, renderer_t, 1);
    if (renderer == nullptr)
    {
        log_error("Failed to allocate memory for 'renderer_t' from the app's arena!");
        scratch_end(checkpoint);
        return nullptr;
    }

    renderer->arena = arena;
    renderer->handle_device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, DEVICE_DEBUG_MODE, nullptr);
    if (renderer->handle_device == nullptr)
    {
        log_error("'SDL_CreateGPUDevice' failed: '%s'", SDL_GetError());
        scratch_end(checkpoint);
        return nullptr;
    }

    if (!SDL_ClaimWindowForGPUDevice(renderer->handle_device, window->handle))
    {
        log_error("'SDL_ClaimWindowForGPUDevice' failed: '%s'", SDL_GetError());
        SDL_DestroyGPUDevice(renderer->handle_device);
        scratch_end(checkpoint);
        return nullptr;
    }

    renderer->handle_window = window->handle;

    /* An sRGB swapchain: shaders output linear colour and the GPU encodes it. This has to happen
     * before the format is read, because every pipeline is built for it. */
    renderer->clear_color = vec4_make(0.08f, 0.09f, 0.12f, 1.0f);
    if (SDL_WindowSupportsGPUSwapchainComposition(renderer->handle_device, window->handle, SDL_GPU_SWAPCHAINCOMPOSITION_SDR_LINEAR) &&
        SDL_SetGPUSwapchainParameters(renderer->handle_device, window->handle, SDL_GPU_SWAPCHAINCOMPOSITION_SDR_LINEAR, SDL_GPU_PRESENTMODE_VSYNC))
        renderer->clear_color = vec4_make(0.0072f, 0.0086f, 0.0134f, 1.0f); /* the same colour, in linear */
    else
        log_warn("No sRGB swapchain available: colours will look too dark");

    renderer->color_format = SDL_GetGPUSwapchainTextureFormat(renderer->handle_device, renderer->handle_window);
    renderer->depth_format = renderer_pick_depth_format(renderer->handle_device);

    if (!pool_make(&renderer->buffers, arena, k_RendererMaxBuffers, sizeof(struct buffer_i)) ||
        !pool_make(&renderer->shaders, arena, k_RendererMaxShaders, sizeof(struct shader_i)) ||
        !pool_make(&renderer->pipelines, arena, k_RendererMaxPipelines, sizeof(struct pipeline_i)))
    {
        log_error("Failed to allocate the renderer's buffer, shader and pipeline pools from the app's arena!");
        SDL_ReleaseWindowFromGPUDevice(renderer->handle_device, renderer->handle_window);
        SDL_DestroyGPUDevice(renderer->handle_device);
        scratch_end(checkpoint);
        return nullptr;
    }

    renderer->draws = array_push(arena, draw_command_t, k_RendererMaxDrawsPerFrame);
    if (renderer->draws == nullptr)
    {
        log_error("Failed to allocate the renderer's draw list from the app's arena!");
        SDL_ReleaseWindowFromGPUDevice(renderer->handle_device, renderer->handle_window);
        SDL_DestroyGPUDevice(renderer->handle_device);
        scratch_end(checkpoint);
        return nullptr;
    }

    if (!pool_make(&renderer->textures, arena, k_RendererMaxTextures, sizeof(struct texture_i)) ||
        !texture_system_make(renderer))
    {
        log_error("Failed to set up the renderer's textures!");
        texture_system_free(renderer);
        SDL_ReleaseWindowFromGPUDevice(renderer->handle_device, renderer->handle_window);
        SDL_DestroyGPUDevice(renderer->handle_device);
        scratch_end(checkpoint);
        return nullptr;
    }

    log_info("The renderer was created successfully");
    return renderer;
}

void renderer_free(renderer_t* renderer)
{
    if (renderer == nullptr)
    {
        log_warn("Call to 'renderer_free' on a null pointer, maybe an accidental double free?");
        return;
    }

    log_info("Releasing the window from the renderer's GPU device, and destroying said device...");
    SDL_WaitForGPUIdle(renderer->handle_device);
    pipeline_release_all(renderer); /* pipelines before the shaders they were built from */
    shader_release_all(renderer);
    buffer_release_all(renderer);
    texture_system_free(renderer);

    if (renderer->depth_texture != nullptr)
        SDL_ReleaseGPUTexture(renderer->handle_device, renderer->depth_texture);

    SDL_ReleaseWindowFromGPUDevice(renderer->handle_device, renderer->handle_window);
    SDL_DestroyGPUDevice(renderer->handle_device);

    renderer->depth_texture = nullptr;
    renderer->handle_window = nullptr;
    renderer->handle_device = nullptr;
}

bool renderer_frame_begin(renderer_t* renderer)
{
    if (renderer == nullptr || renderer->is_frame_active)
    {
        log_warn("'renderer_frame_begin' called with a null renderer, or while a frame is already active");
        return false;
    }

    renderer->command_buffer = SDL_AcquireGPUCommandBuffer(renderer->handle_device);
    if (renderer->command_buffer == nullptr)
    {
        log_error("'SDL_AcquireGPUCommandBuffer' failed: '%s'", SDL_GetError());
        return false;
    }

    SDL_GPUTexture* swapchain = nullptr;
    const bool is_acquired = SDL_WaitAndAcquireGPUSwapchainTexture(renderer->command_buffer, renderer->handle_window, &swapchain, &renderer->frame_width, &renderer->frame_height);
    if (!is_acquired || swapchain == nullptr)
    {
        if (!is_acquired)
            log_error("'SDL_WaitAndAcquireGPUSwapchainTexture' failed: '%s'", SDL_GetError());

        /* A null texture without an error means the window is minimized or hidden. */
        SDL_SubmitGPUCommandBuffer(renderer->command_buffer);
        renderer->command_buffer = nullptr;
        return false;
    }

    renderer->swapchain_texture = swapchain;
    renderer->draw_count = 0;
    memset(renderer->current_textures, 0, sizeof(renderer->current_textures));
    renderer->is_frame_active = true;
    renderer_end_camera(renderer); /* Start in screen-space */
    return true;
}

void renderer_frame_end(renderer_t* renderer)
{
    if (renderer == nullptr || !renderer->is_frame_active)
    {
        log_warn("'renderer_frame_end' called without a matching successful 'renderer_frame_begin'");
        return;
    }

    /* Later: a copy pass goes here to upload this frame's batched vertex/instance data.
     * Copy passes cannot happen inside a render pass, which is why the pass is not exposed. */

    SDL_GPUColorTargetInfo color = {
        .texture = renderer->swapchain_texture,
        .clear_color = { renderer->clear_color.r, renderer->clear_color.g, renderer->clear_color.b, renderer->clear_color.a },
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
    };

    /* Pass 1: the 3D scene, with depth. Always runs, because it also clears the screen. */
    const bool has_depth = renderer_ensure_depth_texture(renderer);
    const SDL_GPUDepthStencilTargetInfo depth = {
        .texture = renderer->depth_texture,
        .clear_depth = 1.0f,
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_DONT_CARE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
        .cycle = true,
    };

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(renderer->command_buffer, &color, 1, has_depth ? &depth : nullptr);

    if (pass != nullptr)
    {
        if (has_depth)
            renderer_replay(renderer, pass, true);

        SDL_EndGPURenderPass(pass);
    }
    else
        log_error("'SDL_BeginGPURenderPass' failed: '%s'", SDL_GetError());

    /* Pass 2: 2D / UI on top, without depth. */
    color.load_op = SDL_GPU_LOADOP_LOAD;
    pass = SDL_BeginGPURenderPass(renderer->command_buffer, &color, 1, nullptr);
    if (pass != nullptr)
    {
        renderer_replay(renderer, pass, false);
        SDL_EndGPURenderPass(pass);
    }
    else
        log_error("'SDL_BeginGPURenderPass' failed: '%s'", SDL_GetError());

    SDL_SubmitGPUCommandBuffer(renderer->command_buffer);

    renderer->command_buffer = nullptr;
    renderer->swapchain_texture = nullptr;
    renderer->is_frame_active = false;
}

void renderer_draw_indexed(renderer_t* renderer, const indexed_draw_desc_t* desc)
{
    if (renderer == nullptr || desc == nullptr || !renderer->is_frame_active)
    {
        log_warn("'renderer_draw_indexed' must be called between 'renderer_frame_begin' and 'renderer_frame_end'");
        return;
    }

    if (desc->index_count == 0)
        return;

    const struct buffer_i* const vertices = pool_get(&renderer->buffers, desc->vertex_buffer.id);
    const struct buffer_i* const indices = pool_get(&renderer->buffers, desc->index_buffer.id);
    if (!pipeline_is_valid(renderer, desc->material.pipeline) ||
        vertices == nullptr || !(vertices->usage & BufferUsage_Vertex) ||
        indices == nullptr || !(indices->usage & BufferUsage_Index))
    {
        log_error("'renderer_draw_indexed' needs a live pipeline, vertex buffer and index buffer");
        return;
    }

    if ((u64)desc->index_count * sizeof(u32) > indices->size)
    {
        log_error("'renderer_draw_indexed': %u indices do not fit in a %u byte index buffer", desc->index_count, indices->size);
        return;
    }

    if (renderer->draw_count == k_RendererMaxDrawsPerFrame)
    {
        log_error("Out of draw commands (%u)! Raise 'k_RendererMaxDrawsPerFrame' in Graphics/Internal.h", k_RendererMaxDrawsPerFrame);
        return;
    }

    renderer_set_texture(renderer, MaterialMap_Albedo, desc->material.maps[MaterialMap_Albedo]);
    renderer_set_texture(renderer, MaterialMap_Normal, desc->material.maps[MaterialMap_Normal]);
    renderer_set_texture(renderer, MaterialMap_Metallic, desc->material.maps[MaterialMap_Metallic]);
    renderer_set_texture(renderer, MaterialMap_Roughness, desc->material.maps[MaterialMap_Roughness]);

    draw_command_t* const recorded = &renderer->draws[renderer->draw_count++];
    *recorded = (draw_command_t){
        .uniforms = {
            .vertex = {
                .model = desc->matrix_model,
                .view_projection = renderer->view_projection,
            },
            .fragment = {
                .sun_direction_intensity = vec4_make(0.4f, 0.7f, 0.6f, 1.f),
                .sun_color = vec4_make(1.f, 0.96f, 0.92f, 1.f),
                .material_albedo = desc->material.albedo,
                .camera_position = k_Vec3Zero,
                .texture_tiling = desc->material.texture_tiling,
            },
        },
        .material = desc->material,
        .buffer_vertex = desc->vertex_buffer,
        .buffer_index = desc->index_buffer,
        .index_count = desc->index_count,
    };
    memcpy(recorded->textures, renderer->current_textures, sizeof(recorded->textures));
}

void renderer_set_texture(renderer_t* renderer, u32 slot, texture_t texture)
{
    if (renderer == nullptr || !renderer->is_frame_active || slot >= k_MaxTextureSlots)
    {
        log_warn("'renderer_set_texture' needs an active frame and a slot below %u", k_MaxTextureSlots);
        return;
    }

    if (texture.id != 0 && !texture_is_valid(renderer, texture))
        log_warn("'renderer_set_texture': that texture was freed, the slot will sample as white");

    renderer->current_textures[slot] = texture;
}

void renderer_begin_camera2D(renderer_t* renderer, const camera2D_t* camera)
{
    if (renderer == nullptr || camera == nullptr || !renderer->is_frame_active)
    {
        log_warn("'renderer_begin_camera_2d' needs a camera and an active frame");
        return;
    }

    renderer->view_projection = camera_view_projection_orthogonal(camera, (float)renderer->frame_width, (float)renderer->frame_height);
}

void renderer_begin_camera3D(renderer_t* renderer, const camera3D_t* camera)
{
    if (renderer == nullptr || camera == nullptr || !renderer->is_frame_active)
    {
        log_warn("'renderer_begin_camera_3d' needs a camera and an active frame");
        return;
    }

    renderer->view_projection = camera_view_projection_perspective(camera, (float)renderer->frame_width / (float)renderer->frame_height);
}

void renderer_end_camera(renderer_t* renderer)
{
    if (renderer == nullptr || !renderer->is_frame_active)
        return;

    const camera2D_t screen = { .zoom = 1.0f };
    renderer_begin_camera2D(renderer, &screen);
}

void renderer_draw_mesh(renderer_t* renderer, const material_t* material, const mesh_t* mesh, mat4 matrix_model)
{
    if (mesh == nullptr || material == nullptr)
        return;

    const indexed_draw_desc_t desc = {
        .vertex_buffer = mesh->buffer_vertex,
        .index_buffer = mesh->buffer_index,
        .index_count = mesh->index_count,
        .material = *material,
        .matrix_model = matrix_model,
    };

    renderer_draw_indexed(renderer, &desc);
}

__internal__ SDL_GPUTextureFormat
renderer_pick_depth_format(SDL_GPUDevice* device)
{
    __persist__ const SDL_GPUTextureFormat candidates[] = {
        SDL_GPU_TEXTUREFORMAT_D32_FLOAT,
        SDL_GPU_TEXTUREFORMAT_D24_UNORM,
        SDL_GPU_TEXTUREFORMAT_D16_UNORM,
    };

    for (u32 i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++)
        if (SDL_GPUTextureSupportsFormat(device, candidates[i], SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET))
            return candidates[i];

    return SDL_GPU_TEXTUREFORMAT_D16_UNORM; /* required by the spec to be supported */
}

__internal__ bool
renderer_ensure_depth_texture(renderer_t* renderer)
{
    if (renderer->depth_texture != nullptr &&
        renderer->depth_width == renderer->frame_width && renderer->depth_height == renderer->frame_height)
        return true;

    if (renderer->depth_texture != nullptr)
        SDL_ReleaseGPUTexture(renderer->handle_device, renderer->depth_texture);

    const SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = renderer->depth_format,
        .usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET,
        .width = renderer->frame_width,
        .height = renderer->frame_height,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    renderer->depth_texture = SDL_CreateGPUTexture(renderer->handle_device, &info);
    if (renderer->depth_texture == nullptr)
    {
        log_error("Failed to create the depth buffer: '%s'", SDL_GetError());
        return false;
    }

    renderer->depth_width = renderer->frame_width;
    renderer->depth_height = renderer->frame_height;
    return true;
}

__internal__ void
renderer_replay(renderer_t* renderer, SDL_GPURenderPass* pass, bool is_depth_pass)
{
    for (u32 i = 0; i < renderer->draw_count; i++)
    {
        const draw_command_t* const command = &renderer->draws[i];

        const struct pipeline_i* const pipeline = pool_get(&renderer->pipelines, command->material.pipeline.id);
        SDL_GPUBuffer* const vertices = buffer_resolve(renderer, command->buffer_vertex);
        SDL_GPUBuffer* const indices = buffer_resolve(renderer, command->buffer_index);
        if (pipeline == nullptr || vertices == nullptr || indices == nullptr)
            continue; /* freed after it was recorded */

        if ((pipeline->depth_mode != DepthMode_None) != is_depth_pass)
            continue;

        SDL_BindGPUGraphicsPipeline(pass, pipeline->handle);
        SDL_BindGPUVertexBuffers(pass, 0, &(SDL_GPUBufferBinding){ .buffer = vertices }, 1);
        SDL_BindGPUIndexBuffer(pass, &(SDL_GPUBufferBinding){ .buffer = indices }, SDL_GPU_INDEXELEMENTSIZE_32BIT);

        /* Every sampler the shader declares must have something bound. */
        SDL_GPUTextureSamplerBinding bindings[k_MaxTextureSlots];
        for (u32 slot = 0; slot < pipeline->sampler_count; slot++)
        {
            const struct texture_i* texture = pool_get(&renderer->textures, command->textures[slot].id);
            if (texture == nullptr)
                texture = pool_get(&renderer->textures, renderer->texture_white.id);
            bindings[slot] = (SDL_GPUTextureSamplerBinding){ .texture = texture->handle, .sampler = texture->sampler };
        }
        if (pipeline->sampler_count > 0)
            SDL_BindGPUFragmentSamplers(pass, 0, bindings, pipeline->sampler_count);

        SDL_PushGPUVertexUniformData(renderer->command_buffer, 0, &command->uniforms.vertex, sizeof(command->uniforms.vertex));
        SDL_PushGPUFragmentUniformData(renderer->command_buffer, 0, &command->uniforms.fragment, sizeof(command->uniforms.fragment));
        SDL_DrawGPUIndexedPrimitives(pass, command->index_count, 1, 0, 0, 0);
    }
}
