#include "Sandbox.h"

typedef struct
{
    pipeline_t pipeline;
} sandbox_state_t;

__internal__ sandbox_state_t state;

void sandbox_on_create([[maybe_unused]] app_t* app)
{
    renderer_t* renderer = app_get_renderer(app);

    const shader_desc_t desc_vertex = {
        .stage = ShaderStage_Vertex,
        .uniform_buffer_count = 1
    };

    const shader_desc_t desc_fragment = {
        .stage = ShaderStage_Fragment,
        .sampler_count = 1
    };

    const shader_t shader_vertex = shader_load(renderer, string_make("Shaders/Blinn-Phong.vs.spv"), &desc_vertex);
    const shader_t shader_fragment = shader_load(renderer, string_make("Shaders/Blinn-Phong.fs.spv"), &desc_fragment);

    const pipeline_desc_t desc_pipeline = {
        .vertex_shader = shader_vertex,
        .fragment_shader = shader_fragment,
        .cull_mode = CullMode_Back,
        .depth_mode = DepthMode_ReadWrite
    };
    state.pipeline = pipeline_make(renderer, &desc_pipeline);

    shader_free(renderer, shader_vertex);
    shader_free(renderer, shader_fragment);
}

void sandbox_on_shutdown([[maybe_unused]] app_t* app)
{
    pipeline_free(app->renderer, state.pipeline);
}

void sandbox_on_update([[maybe_unused]] app_t* app) {}
void sandbox_on_render([[maybe_unused]] app_t* app) {}
void sandbox_on_render_ui([[maybe_unused]] app_t* app) {}
