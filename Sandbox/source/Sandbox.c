#include "Sandbox.h"

typedef enum : u8
{
    SandboxPipeline_Solid = 0,
    SandboxPipeline_Wireframe,
    SandboxPipeline_UV,
    SandboxPipeline_Normal,
    SandboxPipeline_Count
} sandbox_pipeline_t;

typedef struct
{
    pipeline_t pipelines[SandboxPipeline_Count];
    sandbox_pipeline_t pipeline_active;
    mesh_t mesh_cube;
    mesh_t mesh_sphere;
    mesh_t mesh_floor;
    camera3D_t camera;
    float spin;
} sandbox_state_t;

__internal__ sandbox_state_t state;
__internal__ void sandbox_setup_pipelines(renderer_t* renderer);
__internal__ void sandbox_setup_solid(renderer_t* renderer, const shader_program_t shader_program);
__internal__ void sandbox_setup_wireframe(renderer_t* renderer, const shader_program_t shader_program);
__internal__ void sandbox_setup_uv(renderer_t* renderer, const shader_program_t shader_program);
__internal__ void sandbox_setup_normal(renderer_t* renderer, const shader_program_t shader_program);

void sandbox_on_create([[maybe_unused]] app_t* app)
{
    renderer_t* const renderer = app_get_renderer(app);

    sandbox_setup_pipelines(renderer);

    state.mesh_cube = mesh_generate_cube(renderer);
    state.mesh_sphere = mesh_generate_sphere(renderer, 32, 16);
    state.mesh_floor = mesh_generate_plane(renderer);

    state.camera = (camera3D_t){
        .position = vec3_make(0.f, 2.f, 5.f),
        .target = k_Vec3Zero,
        .fov = 75.f,
        .clip_near = 0.1f,
        .clip_far = 100.f
    };
}

void sandbox_on_shutdown([[maybe_unused]] app_t* app)
{
    renderer_t* const renderer = app_get_renderer(app);

    mesh_free(renderer, &state.mesh_cube);
    mesh_free(renderer, &state.mesh_sphere);
    mesh_free(renderer, &state.mesh_floor);

    for (u8 i = 0; i < SandboxPipeline_Count; i++)
        pipeline_free(renderer, state.pipelines[i]);
}

void sandbox_on_update([[maybe_unused]] app_t* app)
{
    input_t* const input = app_get_input(app);
    if (input_key_pressed(input, Key_F1))
        state.pipeline_active = (state.pipeline_active + 1) % SandboxPipeline_Count;

    camera_update_perspective(&state.camera, app_get_input(app), app_get_delta_time(app));
    state.spin += app_get_delta_time(app);
}

void sandbox_on_render([[maybe_unused]] app_t* app)
{
    const pipeline_t active_pipeline = state.pipelines[state.pipeline_active];
    renderer_t* const renderer = app_get_renderer(app);

    const mat4 transform_cube = mesh_transform(vec3_make(-1.f, 0.f, 0.f), vec3_make(0.f, degrees(state.spin), 0.f), k_Vec3One);
    const mat4 transform_floor = mesh_transform(vec3_make(0.f, -0.5f, 0.f), k_Vec3Zero, vec3_make(6.f, 1.f, 6.f));
    const mat4 transform_sphere = mesh_transform(vec3_make(1.f, 0.f, 0.f), k_Vec3Zero, k_Vec3One);

    renderer_begin_camera_3d(renderer, &state.camera);

    renderer_draw_mesh(renderer, active_pipeline, &state.mesh_cube, transform_cube);
    renderer_draw_mesh(renderer, active_pipeline, &state.mesh_sphere, transform_sphere);
    renderer_draw_mesh(renderer, active_pipeline, &state.mesh_floor, transform_floor);

    renderer_end_camera(renderer);
}

void sandbox_on_render_ui([[maybe_unused]] app_t* app) {}

__internal__ void
sandbox_setup_pipelines(renderer_t* renderer)
{
    const shader_desc_t desc_vertex = {
        .stage = ShaderStage_Vertex,
        .uniform_buffer_count = 1,
    };

    const shader_desc_t desc_fragment = {
        .stage = ShaderStage_Fragment,
        .sampler_count = 0,
    };

    const shader_program_t shader_solid = shader_load_program(renderer,
                                                              string_make("Shaders/Mesh.vs.spv"),
                                                              string_make("Shaders/Solid.fs.spv"),
                                                              &desc_vertex,
                                                              &desc_fragment);

    const shader_program_t shader_uv = shader_load_program(renderer,
                                                           string_make("Shaders/Mesh.vs.spv"),
                                                           string_make("Shaders/UV.fs.spv"),
                                                           &desc_vertex,
                                                           &desc_fragment);

    const shader_program_t shader_normal = shader_load_program(renderer,
                                                               string_make("Shaders/Mesh.vs.spv"),
                                                               string_make("Shaders/Normal.fs.spv"),
                                                               &desc_vertex,
                                                               &desc_fragment);

    sandbox_setup_solid(renderer, shader_solid);
    sandbox_setup_wireframe(renderer, shader_solid);
    sandbox_setup_uv(renderer, shader_uv);
    sandbox_setup_normal(renderer, shader_normal);

    shader_free_program(renderer, shader_solid);
    shader_free_program(renderer, shader_uv);
    shader_free_program(renderer, shader_normal);
    state.pipeline_active = SandboxPipeline_Solid;
}

__internal__ void
sandbox_setup_solid(renderer_t* renderer, const shader_program_t shader_program)
{

    const pipeline_desc_t desc_pipeline = {
        .vertex_shader = shader_program.vertex,
        .fragment_shader = shader_program.fragment,
        .vertex_layout = mesh_vertex_layout(),
        .cull_mode = CullMode_Back,
        .depth_mode = DepthMode_ReadWrite,
        .fill_mode = FillMode_Solid,
    };

    state.pipelines[SandboxPipeline_Solid] = pipeline_make(renderer, &desc_pipeline);
}

__internal__ void
sandbox_setup_wireframe(renderer_t* renderer, const shader_program_t shader_program)
{
    const pipeline_desc_t desc_pipeline = {
        .vertex_shader = shader_program.vertex,
        .fragment_shader = shader_program.fragment,
        .vertex_layout = mesh_vertex_layout(),
        .cull_mode = CullMode_Back,
        .depth_mode = DepthMode_ReadWrite,
        .fill_mode = FillMode_Wireframe,
    };

    state.pipelines[SandboxPipeline_Wireframe] = pipeline_make(renderer, &desc_pipeline);
}

__internal__ void
sandbox_setup_uv(renderer_t* renderer, const shader_program_t shader_program)
{
    const pipeline_desc_t desc_pipeline = {
        .vertex_shader = shader_program.vertex,
        .fragment_shader = shader_program.fragment,
        .vertex_layout = mesh_vertex_layout(),
        .cull_mode = CullMode_Back,
        .depth_mode = DepthMode_ReadWrite,
        .fill_mode = FillMode_Solid,
    };

    state.pipelines[SandboxPipeline_UV] = pipeline_make(renderer, &desc_pipeline);
}

__internal__ void
sandbox_setup_normal(renderer_t* renderer, const shader_program_t shader_program)
{
    const pipeline_desc_t desc_pipeline = {
        .vertex_shader = shader_program.vertex,
        .fragment_shader = shader_program.fragment,
        .vertex_layout = mesh_vertex_layout(),
        .cull_mode = CullMode_Back,
        .depth_mode = DepthMode_ReadWrite,
        .fill_mode = FillMode_Solid,
    };

    state.pipelines[SandboxPipeline_Normal] = pipeline_make(renderer, &desc_pipeline);
}
