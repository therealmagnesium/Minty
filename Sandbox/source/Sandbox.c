#include "Sandbox.h"

typedef struct
{
    pipeline_t pipeline;
    mesh_t mesh_cube;
    mesh_t mesh_sphere;
    mesh_t mesh_floor;
    camera3D_t camera;
    float spin;
} sandbox_state_t;

__internal__ sandbox_state_t state;

void sandbox_on_create([[maybe_unused]] app_t* app)
{
    const shader_desc_t desc_vertex = {
        .stage = ShaderStage_Vertex,
        .uniform_buffer_count = 1,
    };

    const shader_desc_t desc_fragment = {
        .stage = ShaderStage_Fragment,
        .sampler_count = 0,
    };

    const shader_t shader_vertex = shader_load(app->renderer, string_make("Shaders/Solid.vs.spv"), &desc_vertex);
    const shader_t shader_fragment = shader_load(app->renderer, string_make("Shaders/Solid.fs.spv"), &desc_fragment);

    const pipeline_desc_t desc_pipeline = {
        .vertex_shader = shader_vertex,
        .fragment_shader = shader_fragment,
        .vertex_layout = mesh_vertex_layout(),
        .cull_mode = CullMode_Back,
        .depth_mode = DepthMode_ReadWrite
    };
    state.pipeline = pipeline_make(app->renderer, &desc_pipeline);

    shader_free(app->renderer, shader_vertex);
    shader_free(app->renderer, shader_fragment);

    state.mesh_cube = mesh_generate_cube(app->renderer);
    state.mesh_sphere = mesh_generate_sphere(app->renderer, 32, 16);
    state.mesh_floor = mesh_generate_plane(app->renderer);

    state.camera = (camera3D_t){
        .position = vec3_make(0.f, 2.f, 5.f),
        .target = k_Vec3Zero,
        .fov = 60.f,
        .clip_near = 0.1f,
        .clip_far = 100.f
    };
}

void sandbox_on_shutdown([[maybe_unused]] app_t* app)
{
    mesh_free(app->renderer, &state.mesh_cube);
    mesh_free(app->renderer, &state.mesh_sphere);
    mesh_free(app->renderer, &state.mesh_floor);
    pipeline_free(app->renderer, state.pipeline);
}

void sandbox_on_update([[maybe_unused]] app_t* app)
{
    camera_update_perspective(&state.camera, app_get_input(app), app_get_delta_time(app));
    state.spin += app_get_delta_time(app);
}

void sandbox_on_render([[maybe_unused]] app_t* app)
{
    renderer_t* renderer = app_get_renderer(app);
    renderer_begin_camera_3d(renderer, &state.camera);

    const mat4 transform_cube = mat4_rotate(mat4_translate(k_Mat4Identity, vec3_make(-1.0f, 0.0f, 0.0f)), state.spin, k_Vec3Up);
    renderer_draw_mesh(renderer, state.pipeline, &state.mesh_cube, transform_cube);
    renderer_draw_mesh(renderer, state.pipeline, &state.mesh_sphere, mat4_translate(k_Mat4Identity, vec3_make(1.0f, 0.0f, 0.0f)));

    const mat4 transform_floor = mat4_scale(mat4_translate(k_Mat4Identity, vec3_make(0.0f, -0.5f, 0.0f)), vec3_make(6.0f, 1.0f, 6.0f));
    renderer_draw_mesh(renderer, state.pipeline, &state.mesh_floor, transform_floor);

    renderer_end_camera(renderer);
}

void sandbox_on_render_ui([[maybe_unused]] app_t* app) {}
