#include "Sandbox.h"

typedef enum : u8
{
    SandboxPipeline_Textured = 0,
    SandboxPipeline_Solid,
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
    material_t material_checker;
    camera3D_t camera;
} sandbox_state_t;

__internal__ sandbox_state_t state;
__internal__ void sandbox_setup_pipelines(renderer_t* renderer);
__internal__ void sandbox_setup_textured(renderer_t* renderer);
__internal__ void sandbox_setup_solid(renderer_t* renderer);
__internal__ void sandbox_setup_wireframe(renderer_t* renderer);
__internal__ void sandbox_setup_uv(renderer_t* renderer);
__internal__ void sandbox_setup_normal(renderer_t* renderer);
__internal__ texture_t sandbox_make_checker(renderer_t* renderer);

void sandbox_on_create([[maybe_unused]] app_t* app)
{
    renderer_t* const renderer = app_get_renderer(app);

    sandbox_setup_pipelines(renderer);

    state.material_checker = material_make(renderer, state.pipelines[state.pipeline_active]);
    material_set_texture(&state.material_checker, MaterialMap_Albedo, sandbox_make_checker(renderer));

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

    material_free(renderer, &state.material_checker);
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
}

void sandbox_on_render([[maybe_unused]] app_t* app)
{
    renderer_t* const renderer = app_get_renderer(app);

    const mat4 transform_cube = mesh_transform(vec3_make(-1.f, 0.f, 0.f), vec3_make(0.f, 45.f, 0.f), k_Vec3One);
    const mat4 transform_floor = mesh_transform(vec3_make(0.f, -0.5f, 0.f), k_Vec3Zero, vec3_make(6.f, 1.f, 6.f));
    const mat4 transform_sphere = mesh_transform(vec3_make(1.f, 0.f, 0.f), k_Vec3Zero, k_Vec3One);

    state.material_checker.pipeline = state.pipelines[state.pipeline_active];
    renderer_begin_camera3D(renderer, &state.camera);

    state.material_checker.texture_tiling = 1.f;
    renderer_draw_mesh(renderer, &state.material_checker, &state.mesh_cube, transform_cube);

    state.material_checker.texture_tiling = 3.f;
    renderer_draw_mesh(renderer, &state.material_checker, &state.mesh_sphere, transform_sphere);

    state.material_checker.texture_tiling = 2.f;
    renderer_draw_mesh(renderer, &state.material_checker, &state.mesh_floor, transform_floor);

    renderer_end_camera(renderer);
}

void sandbox_on_render_ui([[maybe_unused]] app_t* app) {}

__internal__ void
sandbox_setup_pipelines(renderer_t* renderer)
{
    sandbox_setup_solid(renderer);
    sandbox_setup_wireframe(renderer);
    sandbox_setup_uv(renderer);
    sandbox_setup_normal(renderer);
    sandbox_setup_textured(renderer);

    const bool are_pipelines_valid = pipeline_is_valid(renderer, state.pipelines[SandboxPipeline_Solid]) &&
                                     pipeline_is_valid(renderer, state.pipelines[SandboxPipeline_Wireframe]) &&
                                     pipeline_is_valid(renderer, state.pipelines[SandboxPipeline_UV]) &&
                                     pipeline_is_valid(renderer, state.pipelines[SandboxPipeline_Normal]) &&
                                     pipeline_is_valid(renderer, state.pipelines[SandboxPipeline_Textured]);

    if (!are_pipelines_valid)
        log_fatal("Cannot continue with Sandbox app since one or more pipelines were not initialized properly!");

    state.pipeline_active = SandboxPipeline_Textured;
}

__internal__ void
sandbox_setup_textured(renderer_t* renderer)
{
    const shader_desc_t desc_vertex = {
        .stage = ShaderStage_Vertex,
        .uniform_buffer_count = 1,
    };

    const shader_desc_t desc_fragment = {
        .stage = ShaderStage_Fragment,
        .sampler_count = 1,
        .uniform_buffer_count = 1,
    };

    const shader_program_t shader = shader_load_program(renderer,
                                                        string_make("Shaders/Mesh.vs.spv"),
                                                        string_make("Shaders/Texture.fs.spv"),
                                                        &desc_vertex,
                                                        &desc_fragment);

    const pipeline_desc_t desc_pipeline = {
        .vertex_shader = shader.vertex,
        .fragment_shader = shader.fragment,
        .vertex_layout = mesh_vertex_layout(),
        .cull_mode = CullMode_Back,
        .depth_mode = DepthMode_ReadWrite,
    };
    state.pipelines[SandboxPipeline_Textured] = pipeline_make(renderer, &desc_pipeline);

    shader_free_program(renderer, shader);
}

__internal__ void
sandbox_setup_solid(renderer_t* renderer)
{
    const shader_desc_t desc_vertex = { .stage = ShaderStage_Vertex, .uniform_buffer_count = 1 };
    const shader_desc_t desc_fragment = { .stage = ShaderStage_Fragment, .sampler_count = 0 };

    const shader_program_t shader = shader_load_program(renderer,
                                                        string_make("Shaders/Mesh.vs.spv"),
                                                        string_make("Shaders/Solid.fs.spv"),
                                                        &desc_vertex,
                                                        &desc_fragment);

    const pipeline_desc_t desc_pipeline = {
        .vertex_shader = shader.vertex,
        .fragment_shader = shader.fragment,
        .vertex_layout = mesh_vertex_layout(),
        .cull_mode = CullMode_Back,
        .depth_mode = DepthMode_ReadWrite,
        .fill_mode = FillMode_Solid,
    };

    state.pipelines[SandboxPipeline_Solid] = pipeline_make(renderer, &desc_pipeline);
    shader_free_program(renderer, shader);
}

__internal__ void
sandbox_setup_wireframe(renderer_t* renderer)
{

    const shader_desc_t desc_vertex = { .stage = ShaderStage_Vertex, .uniform_buffer_count = 1 };
    const shader_desc_t desc_fragment = { .stage = ShaderStage_Fragment, .sampler_count = 0 };

    const shader_program_t shader = shader_load_program(renderer,
                                                        string_make("Shaders/Mesh.vs.spv"),
                                                        string_make("Shaders/Solid.fs.spv"),
                                                        &desc_vertex,
                                                        &desc_fragment);

    const pipeline_desc_t desc_pipeline = {
        .vertex_shader = shader.vertex,
        .fragment_shader = shader.fragment,
        .vertex_layout = mesh_vertex_layout(),
        .cull_mode = CullMode_Back,
        .depth_mode = DepthMode_ReadWrite,
        .fill_mode = FillMode_Wireframe,
    };

    state.pipelines[SandboxPipeline_Wireframe] = pipeline_make(renderer, &desc_pipeline);
    shader_free_program(renderer, shader);
}

__internal__ void
sandbox_setup_uv(renderer_t* renderer)
{
    const shader_desc_t desc_vertex = { .stage = ShaderStage_Vertex, .uniform_buffer_count = 1 };
    const shader_desc_t desc_fragment = { .stage = ShaderStage_Fragment, .sampler_count = 0 };

    const shader_program_t shader = shader_load_program(renderer,
                                                        string_make("Shaders/Mesh.vs.spv"),
                                                        string_make("Shaders/UV.fs.spv"),
                                                        &desc_vertex,
                                                        &desc_fragment);

    const pipeline_desc_t desc_pipeline = {
        .vertex_shader = shader.vertex,
        .fragment_shader = shader.fragment,
        .vertex_layout = mesh_vertex_layout(),
        .cull_mode = CullMode_Back,
        .depth_mode = DepthMode_ReadWrite,
        .fill_mode = FillMode_Solid,
    };

    state.pipelines[SandboxPipeline_UV] = pipeline_make(renderer, &desc_pipeline);
    shader_free_program(renderer, shader);
}

__internal__ void
sandbox_setup_normal(renderer_t* renderer)
{
    const shader_desc_t desc_vertex = { .stage = ShaderStage_Vertex, .uniform_buffer_count = 1 };
    const shader_desc_t desc_fragment = { .stage = ShaderStage_Fragment, .sampler_count = 0 };

    const shader_program_t shader = shader_load_program(renderer,
                                                        string_make("Shaders/Mesh.vs.spv"),
                                                        string_make("Shaders/Normal.fs.spv"),
                                                        &desc_vertex,
                                                        &desc_fragment);

    const pipeline_desc_t desc_pipeline = {
        .vertex_shader = shader.vertex,
        .fragment_shader = shader.fragment,
        .vertex_layout = mesh_vertex_layout(),
        .cull_mode = CullMode_Back,
        .depth_mode = DepthMode_ReadWrite,
        .fill_mode = FillMode_Solid,
    };

    state.pipelines[SandboxPipeline_Normal] = pipeline_make(renderer, &desc_pipeline);
    shader_free_program(renderer, shader);
}

__internal__ texture_t
sandbox_make_checker(renderer_t* renderer)
{
    u8 pixels[64][64][4];
    for (u32 y = 0; y < 64; y++)
    {
        for (u32 x = 0; x < 64; x++)
        {
            const u8 shade = ((x / 8 + y / 8) % 2 == 0) ? 80 : 40;
            pixels[y][x][0] = shade;
            pixels[y][x][1] = shade;
            pixels[y][x][2] = shade;
            pixels[y][x][3] = 255;
        }
    }

    const texture_desc_t desc = { .width = 64, .height = 64, .filter = TextureFilter_Nearest };
    return texture_make(renderer, &desc, pixels);
}
