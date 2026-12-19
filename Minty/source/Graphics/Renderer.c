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
__internal__ void renderer_replay(renderer_t* renderer, SDL_GPURenderPass* pass, u32 pass_tag,
                                  const render_target_signature_t* signature, const render_target_signature_t* also_valid_in);
__internal__ void renderer_run_pass(renderer_t* renderer, u32 index, bool has_swapchain_depth, bool* is_swapchain_written);
__internal__ void renderer_record_draw(renderer_t* renderer, const material_t* material, buffer_t vertices, buffer_t indices,
                                       u32 index_count, mat4 model, bool is_fullscreen);
__internal__ SDL_GPULoadOp load_op_to_sdl(load_op_t op);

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

    const char* const workarounds = SDL_getenv("MINTY_GPU_WORKAROUNDS");
    if (workarounds != nullptr)
    {
        if (strstr(workarounds, "split_idle") != nullptr)
            renderer->workarounds |= Workaround_SplitCommandBuffer | Workaround_SplitWaitIdle;
        else if (strstr(workarounds, "split") != nullptr)
            renderer->workarounds |= Workaround_SplitCommandBuffer;
        if (strstr(workarounds, "store") != nullptr)
            renderer->workarounds |= Workaround_StoreEverything;
        if (strstr(workarounds, "no_cycle") != nullptr)
            renderer->workarounds |= Workaround_NoDepthCycle;
        log_warn("GPU workarounds enabled from MINTY_GPU_WORKAROUNDS='%s' (flags 0x%x)", workarounds, renderer->workarounds);
    }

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
    renderer->pass_count = 0;
    renderer->current_pass = 0;
    renderer->target_width = renderer->frame_width;
    renderer->target_height = renderer->frame_height;
    framebuffer_follow_window(renderer);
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

    if (renderer->current_pass != 0)
    {
        log_warn("'renderer_frame_end': a render pass is still open, closing it");
        renderer_end_pass(renderer);
    }

    /* Later: a copy pass goes here to upload this frame's batched vertex/instance data.
     * Copy passes cannot happen inside a render pass, which is why the pass is not exposed. */

    const bool has_depth = renderer_ensure_depth_texture(renderer);

    /* Explicit passes, in the order they were begun. */
    bool is_swapchain_written = false;
    SDL_GPUCommandBuffer* const main_buffer = renderer->command_buffer;
    bool is_split = false;
    if ((renderer->workarounds & Workaround_SplitCommandBuffer) != 0 && renderer->pass_count > 0)
    {
        /* The swapchain image belongs to the main command buffer, so only passes that stay offscreen can leave it. */
        bool is_any_swapchain = false;
        for (u32 i = 0; i < renderer->pass_count; i++)
            is_any_swapchain |= renderer->passes[i].is_swapchain;

        SDL_GPUCommandBuffer* const offscreen = is_any_swapchain ? nullptr : SDL_AcquireGPUCommandBuffer(renderer->handle_device);
        if (offscreen != nullptr)
        {
            renderer->command_buffer = offscreen;
            is_split = true;
        }
    }

    for (u32 i = 0; i < renderer->pass_count; i++)
        renderer_run_pass(renderer, i, has_depth, &is_swapchain_written);

    if (is_split)
    {
        SDL_SubmitGPUCommandBuffer(renderer->command_buffer);
        renderer->command_buffer = main_buffer;
        if ((renderer->workarounds & Workaround_SplitWaitIdle) != 0)
            SDL_WaitForGPUIdle(renderer->handle_device);
    }

    /* The window draws that are outside any pass. Pass 1: the 3D scene, with depth. It also clears the
     * screen, so it always runs, unless an explicit pass has already drawn to the window. */
    SDL_GPUColorTargetInfo color = {
        .texture = renderer->swapchain_texture,
        .clear_color = { renderer->clear_color.r, renderer->clear_color.g, renderer->clear_color.b, renderer->clear_color.a },
        .load_op = is_swapchain_written ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    const SDL_GPUDepthStencilTargetInfo depth = {
        .texture = renderer->depth_texture,
        .clear_depth = 1.0f,
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_DONT_CARE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
        .cycle = (renderer->workarounds & Workaround_NoDepthCycle) == 0,
    };

    render_target_signature_t with_depth_signature = {};
    render_target_signature_t no_depth_signature = {};
    (void)render_target_signature_of(renderer, nullptr, true, &with_depth_signature);
    (void)render_target_signature_of(renderer, nullptr, false, &no_depth_signature);

    /* Whether anything is drawn with depth in the window. If not, the pass is skipped: it would only clear the
     * screen, and on NVIDIA Pascal (driver 580) an empty 1x depth pass after a multisampled pass makes the next
     * window draw fault with Xid 13 "3D WIDTH ZT Violation" (device lost). The clear moves to the next pass. */
    bool is_scene_drawn = false;
    for (u32 i = 0; i < renderer->draw_count && !is_scene_drawn; i++)
    {
        const draw_command_t* const command = &renderer->draws[i];
        const struct pipeline_i* const pipeline = command->pass == 0 ? pool_get(&renderer->pipelines, command->material.pipeline.id) : nullptr;
        is_scene_drawn = pipeline != nullptr && render_target_signature_equal(&pipeline->target, &with_depth_signature);
    }

    SDL_GPURenderPass* pass = nullptr;
    if (!has_depth || is_scene_drawn)
    {
        pass = SDL_BeginGPURenderPass(renderer->command_buffer, &color, 1, has_depth ? &depth : nullptr);
        if (pass != nullptr)
        {
            if (has_depth)
                renderer_replay(renderer, pass, 0, &with_depth_signature, nullptr);

            SDL_EndGPURenderPass(pass);
        }
        else
            log_error("'SDL_BeginGPURenderPass' failed: '%s'", SDL_GetError());

        color.load_op = SDL_GPU_LOADOP_LOAD;
    }

    /* Pass 2: 2D / UI on top, without depth. */
    pass = SDL_BeginGPURenderPass(renderer->command_buffer, &color, 1, nullptr);
    if (pass != nullptr)
    {
        renderer_replay(renderer, pass, 0, &no_depth_signature, has_depth ? &with_depth_signature : nullptr);
        SDL_EndGPURenderPass(pass);
    }
    else
        log_error("'SDL_BeginGPURenderPass' failed: '%s'", SDL_GetError());

    SDL_SubmitGPUCommandBuffer(renderer->command_buffer);

    renderer->command_buffer = nullptr;
    renderer->swapchain_texture = nullptr;
    renderer->is_frame_active = false;
}

void renderer_begin_pass(renderer_t* renderer, const render_pass_desc_t* desc)
{
    if (renderer == nullptr || desc == nullptr || !renderer->is_frame_active)
    {
        log_warn("'renderer_begin_pass' needs a description and an active frame");
        return;
    }

    if (renderer->current_pass != 0)
    {
        log_error("'renderer_begin_pass': passes cannot be nested, call 'renderer_end_pass' first");
        return;
    }

    /* Whatever goes wrong, the draws up to renderer_end_pass must not leak into the window. */
    renderer->current_pass = k_PassRejected;

    if (renderer->pass_count == k_RendererMaxPassesPerFrame)
    {
        log_error("Out of render passes (%u)! Raise 'k_RendererMaxPassesPerFrame' in Graphics/Internal.h", k_RendererMaxPassesPerFrame);
        return;
    }

    pass_record_t record = { .desc = *desc, .is_swapchain = desc->target == nullptr };
    record.desc.target = nullptr;
    if (desc->target != nullptr)
    {
        if (!framebuffer_is_valid(renderer, *desc->target))
        {
            log_error("'renderer_begin_pass': 'target' is not a valid framebuffer, the draws in this pass are dropped");
            return;
        }
        record.target = *desc->target;
        renderer->target_width = framebuffer_get_width(renderer, record.target);
        renderer->target_height = framebuffer_get_height(renderer, record.target);
    }
    else
    {
        renderer->target_width = renderer->frame_width;
        renderer->target_height = renderer->frame_height;
    }

    renderer->passes[renderer->pass_count++] = record;
    renderer->current_pass = renderer->pass_count; /* index + 1 */
}

void renderer_end_pass(renderer_t* renderer)
{
    if (renderer == nullptr || !renderer->is_frame_active || renderer->current_pass == 0)
    {
        log_warn("'renderer_end_pass' called without a matching 'renderer_begin_pass'");
        return;
    }

    renderer->current_pass = 0;
    renderer->target_width = renderer->frame_width;
    renderer->target_height = renderer->frame_height;
    renderer_end_camera(renderer);
}

void renderer_draw_indexed(renderer_t* renderer, const indexed_draw_desc_t* desc)
{
    if (renderer == nullptr || desc == nullptr || !renderer->is_frame_active)
    {
        log_warn("'renderer_draw_indexed' must be called between 'renderer_frame_begin' and 'renderer_frame_end'");
        return;
    }

    if (desc->index_count == 0 || renderer->current_pass == k_PassRejected)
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

    renderer_record_draw(renderer, &desc->material, desc->vertex_buffer, desc->index_buffer, desc->index_count,
                         desc->matrix_model, false);
}

void renderer_draw_fullscreen(renderer_t* renderer, const material_t* material)
{
    if (renderer == nullptr || material == nullptr || !renderer->is_frame_active)
    {
        log_warn("'renderer_draw_fullscreen' must be called between 'renderer_frame_begin' and 'renderer_frame_end'");
        return;
    }

    if (renderer->current_pass == k_PassRejected)
        return;

    if (!pipeline_is_valid(renderer, material->pipeline))
    {
        log_error("'renderer_draw_fullscreen' needs a material with a live pipeline");
        return;
    }

    renderer_record_draw(renderer, material, Stub_Buffer, Stub_Buffer, 3, k_Mat4Identity, true);
}

__internal__ void
renderer_record_draw(renderer_t* renderer, const material_t* material, buffer_t vertices, buffer_t indices,
                     u32 index_count, mat4 model, bool is_fullscreen)
{
    if (renderer->draw_count == k_RendererMaxDrawsPerFrame)
    {
        log_error("Out of draw commands (%u)! Raise 'k_RendererMaxDrawsPerFrame' in Graphics/Internal.h", k_RendererMaxDrawsPerFrame);
        return;
    }

    renderer_set_texture(renderer, MaterialMap_Albedo, material->maps[MaterialMap_Albedo]);
    renderer_set_texture(renderer, MaterialMap_Normal, material->maps[MaterialMap_Normal]);
    renderer_set_texture(renderer, MaterialMap_Metallic, material->maps[MaterialMap_Metallic]);
    renderer_set_texture(renderer, MaterialMap_Roughness, material->maps[MaterialMap_Roughness]);

    draw_command_t* const recorded = &renderer->draws[renderer->draw_count++];
    *recorded = (draw_command_t){
        .uniforms = {
            .vertex = {
                .model = model,
                .view_projection = renderer->view_projection,
            },
            .fragment = {
                .sun_direction_intensity = vec4_make(0.4f, 0.7f, 0.6f, 1.f),
                .sun_color = vec4_make(1.f, 0.96f, 0.92f, 1.f),
                .material_albedo = material->albedo,
                .camera_position = k_Vec3Zero,
                .texture_tiling = material->texture_tiling,
            },
        },
        .material = *material,
        .buffer_vertex = vertices,
        .buffer_index = indices,
        .index_count = index_count,
        .pass = renderer->current_pass,
        .is_fullscreen = is_fullscreen,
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

    renderer->view_projection = camera_view_projection_orthogonal(camera, (float)renderer->target_width, (float)renderer->target_height);
}

void renderer_begin_camera3D(renderer_t* renderer, const camera3D_t* camera)
{
    if (renderer == nullptr || camera == nullptr || !renderer->is_frame_active)
    {
        log_warn("'renderer_begin_camera_3d' needs a camera and an active frame");
        return;
    }

    renderer->view_projection = camera_view_projection_perspective(camera, (float)renderer->target_width / (float)renderer->target_height);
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

__internal__ SDL_GPULoadOp
load_op_to_sdl(load_op_t op)
{
    switch (op)
    {
        case LoadOp_Clear: return SDL_GPU_LOADOP_CLEAR;
        case LoadOp_Load: return SDL_GPU_LOADOP_LOAD;
        case LoadOp_DontCare: return SDL_GPU_LOADOP_DONT_CARE;
    }
    return SDL_GPU_LOADOP_CLEAR;
}

__internal__ void
renderer_run_pass(renderer_t* renderer, u32 index, bool has_swapchain_depth, bool* is_swapchain_written)
{
    const pass_record_t* const record = &renderer->passes[index];
    const render_pass_desc_t* const desc = &record->desc;

    SDL_GPUColorTargetInfo colors[k_MaxColorAttachments] = {};
    SDL_GPUDepthStencilTargetInfo depth = {
        .clear_depth = 1.0f,
        .load_op = load_op_to_sdl(desc->depth_load),
        .store_op = desc->discard_depth && (renderer->workarounds & Workaround_StoreEverything) == 0 ? SDL_GPU_STOREOP_DONT_CARE : SDL_GPU_STOREOP_STORE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
        .cycle = desc->depth_load != LoadOp_Load && (renderer->workarounds & Workaround_NoDepthCycle) == 0,
    };
    u32 color_count = 0;
    bool use_depth = false;

    if (record->is_swapchain)
    {
        color_count = 1;
        colors[0] = (SDL_GPUColorTargetInfo){
            .texture = renderer->swapchain_texture,
            .clear_color = { desc->clear_colors[0].r, desc->clear_colors[0].g, desc->clear_colors[0].b, desc->clear_colors[0].a },
            .load_op = load_op_to_sdl(desc->color_load),
            .store_op = SDL_GPU_STOREOP_STORE,
        };
        use_depth = !desc->no_depth && has_swapchain_depth;
        depth.texture = renderer->depth_texture;
        *is_swapchain_written = true;
    }
    else
    {
        const framebuffer_t* const target = &record->target;
        const bool is_multisampled = target->samples > 1;

        color_count = target->color_count;
        for (u32 i = 0; i < color_count; i++)
        {
            SDL_GPUTexture* const resolved = texture_resolve(renderer, target->color[i]);
            SDL_GPUTexture* const multisampled = is_multisampled ? texture_resolve(renderer, target->color_multisampled[i]) : nullptr;
            if (resolved == nullptr || (is_multisampled && multisampled == nullptr))
            {
                log_error("A framebuffer was freed after 'renderer_begin_pass' used it, its pass is skipped");
                return;
            }

            colors[i] = (SDL_GPUColorTargetInfo){
                .texture = is_multisampled ? multisampled : resolved,
                .clear_color = { desc->clear_colors[i].r, desc->clear_colors[i].g, desc->clear_colors[i].b, desc->clear_colors[i].a },
                .load_op = load_op_to_sdl(desc->color_load),
                .store_op = !is_multisampled                                                                  ? SDL_GPU_STOREOP_STORE
                            : desc->discard_msaa && (renderer->workarounds & Workaround_StoreEverything) == 0 ? SDL_GPU_STOREOP_RESOLVE
                                                                                                              : SDL_GPU_STOREOP_RESOLVE_AND_STORE,
                .resolve_texture = is_multisampled ? resolved : nullptr,
                .cycle = false,
                .cycle_resolve_texture = false, /* the resolve overwrites every pixel */
            };
        }

        use_depth = !desc->no_depth && target->depth.id != 0;
        if (use_depth)
        {
            depth.texture = texture_resolve(renderer, target->depth);
            if (depth.texture == nullptr)
            {
                log_error("A framebuffer was freed after 'renderer_begin_pass' used it, its pass is skipped");
                return;
            }
        }
    }

    render_target_signature_t signature = {};
    if (!render_target_signature_of(renderer, record->is_swapchain ? nullptr : &record->target, use_depth, &signature))
    {
        log_error("A framebuffer was freed after 'renderer_begin_pass' used it, its pass is skipped");
        return;
    }

    SDL_GPURenderPass* const pass = SDL_BeginGPURenderPass(renderer->command_buffer, color_count > 0 ? colors : nullptr,
                                                           color_count, use_depth ? &depth : nullptr);
    if (pass == nullptr)
    {
        log_error("'SDL_BeginGPURenderPass' failed: '%s'", SDL_GetError());
        return;
    }

    renderer_replay(renderer, pass, index + 1, &signature, nullptr);
    SDL_EndGPURenderPass(pass);
}

/* Draws the commands recorded for `pass_tag` whose pipelines were made for `signature`. A command that
 * matches neither `signature` nor `also_valid_in` can never be drawn: that is a mistake worth an error. */
__internal__ void
renderer_replay(renderer_t* renderer, SDL_GPURenderPass* pass, u32 pass_tag,
                const render_target_signature_t* signature, const render_target_signature_t* also_valid_in)
{
    bool is_reported = false;
    const bool is_reporting = pass_tag != 0 || also_valid_in != nullptr;

    for (u32 i = 0; i < renderer->draw_count; i++)
    {
        const draw_command_t* const command = &renderer->draws[i];
        if (command->pass != pass_tag)
            continue;

        const struct pipeline_i* const pipeline = pool_get(&renderer->pipelines, command->material.pipeline.id);
        SDL_GPUBuffer* const vertices = command->is_fullscreen ? nullptr : buffer_resolve(renderer, command->buffer_vertex);
        SDL_GPUBuffer* const indices = command->is_fullscreen ? nullptr : buffer_resolve(renderer, command->buffer_index);
        if (pipeline == nullptr || (!command->is_fullscreen && (vertices == nullptr || indices == nullptr)))
            continue; /* freed after it was recorded */

        if (!render_target_signature_equal(&pipeline->target, signature))
        {
            const bool is_valid_elsewhere = also_valid_in != nullptr && render_target_signature_equal(&pipeline->target, also_valid_in);
            if (is_reporting && !is_valid_elsewhere && !is_reported)
            {
                log_error("A draw was skipped: its pipeline was made for a different target (formats, multisampling or depth) "
                          "than the pass it was recorded in. Set 'pipeline_desc_t::target' to the pass's framebuffer, "
                          "and use 'no_depth' for DepthMode_None pipelines on a framebuffer with depth");
                is_reported = true;
            }
            continue;
        }

        SDL_BindGPUGraphicsPipeline(pass, pipeline->handle);
        if (!command->is_fullscreen)
        {
            SDL_BindGPUVertexBuffers(pass, 0, &(SDL_GPUBufferBinding){ .buffer = vertices }, 1);
            SDL_BindGPUIndexBuffer(pass, &(SDL_GPUBufferBinding){ .buffer = indices }, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        }

        /* Every sampler the shader declares must have something bound. */
        SDL_GPUTextureSamplerBinding bindings[k_MaxTextureSlots];
        for (u32 slot = 0; slot < pipeline->sampler_count; slot++)
        {
            const struct texture_i* texture = pool_get(&renderer->textures, command->textures[slot].id);
            if (texture == nullptr || !(texture->usage & SDL_GPU_TEXTUREUSAGE_SAMPLER))
                texture = pool_get(&renderer->textures, renderer->texture_white.id); /* freed, null, or a depth buffer that is not sampleable */
            bindings[slot] = (SDL_GPUTextureSamplerBinding){ .texture = texture->handle, .sampler = texture->sampler };
        }
        if (pipeline->sampler_count > 0)
            SDL_BindGPUFragmentSamplers(pass, 0, bindings, pipeline->sampler_count);

        SDL_PushGPUVertexUniformData(renderer->command_buffer, 0, &command->uniforms.vertex, sizeof(command->uniforms.vertex));
        SDL_PushGPUFragmentUniformData(renderer->command_buffer, 0, &command->uniforms.fragment, sizeof(command->uniforms.fragment));

        if (command->is_fullscreen)
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        else
            SDL_DrawGPUIndexedPrimitives(pass, command->index_count, 1, 0, 0, 0);
    }
}
