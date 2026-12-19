#include "Sandbox.h"

#include <stdlib.h>
#include <string.h>

typedef enum : u8
{
    SandboxPipeline_Textured = 0,
    SandboxPipeline_Solid,
    SandboxPipeline_Wireframe,
    SandboxPipeline_UV,
    SandboxPipeline_Normal,
    SandboxPipeline_Count
} sandbox_pipeline_t;

/*
 * HDR bisecting, for tracking down a GPU that hangs. Everything is off unless an environment variable
 * says otherwise, see hdr_bisect.sh at the repository root:
 *   MINTY_HDR_AUTO=1         turn HDR on at startup and log "HDR frame N" every 60 frames
 *   MINTY_HDR_SAMPLES=1|2|4  multisampling of the HDR framebuffer (default 4)
 *   MINTY_HDR_FORMAT=rgba8|rgba16f|r11g11b10f|rgb10a2   (default rgba16f)
 *   MINTY_HDR_DEPTH=0|1      depth attachment (default 1)
 *   MINTY_HDR_MODE=full         scene pass, then tonemap (the F2 path)
 *               fullscreen_only no scene pass: tonemaps the white default texture
 *               pass_only       scene pass into the framebuffer, but nothing samples it: the window shows the plain scene
 *               empty_pass      scene pass without draws, then tonemap
 *               full_white      scene pass, then tonemap of the white default texture: the framebuffer is never sampled
 *               window_scene    scene pass, then a 3D scene drawn into the window (window pass with depth), then the tonemap
 *   MINTY_HDR_FIXED=1        fixed 1280x720 framebuffer instead of one that follows the window
 *   MINTY_HDR_FILTER=nearest sampling filter of the framebuffer (default linear)
 */
typedef enum : u8
{
    HdrMode_Full = 0,
    HdrMode_FullscreenOnly,
    HdrMode_PassOnly,
    HdrMode_EmptyPass,
    HdrMode_FullWhite,
    HdrMode_WindowScene,
} hdr_mode_t;

typedef struct
{
    bool is_auto;
    u32 samples;
    render_format_t format;
    bool has_depth;
    hdr_mode_t mode;
    bool is_fixed_size;
    texture_filter_t filter;
} hdr_debug_t;

typedef struct
{
    pipeline_t pipelines[SandboxPipeline_Count];
    sandbox_pipeline_t pipeline_active;
    mesh_t mesh_cube;
    mesh_t mesh_sphere;
    mesh_t mesh_floor;
    material_t material_checker;
    camera3D_t camera;

    /* F2: the same scene rendered into a 4x multisampled HDR framebuffer, then tonemapped to the window. */
    framebuffer_t hdr;
    pipeline_t pipeline_hdr_mesh;
    pipeline_t pipeline_tonemap;
    material_t material_tonemap;
    bool is_hdr_available;
    bool is_hdr_active;
    hdr_debug_t hdr_debug;
    u32 hdr_frame;
} sandbox_state_t;

__internal__ sandbox_state_t state;
__internal__ void sandbox_setup_pipelines(renderer_t* renderer);
__internal__ void sandbox_setup_textured(renderer_t* renderer);
__internal__ void sandbox_setup_solid(renderer_t* renderer);
__internal__ void sandbox_setup_wireframe(renderer_t* renderer);
__internal__ void sandbox_setup_uv(renderer_t* renderer);
__internal__ void sandbox_setup_normal(renderer_t* renderer);
__internal__ void sandbox_setup_hdr(renderer_t* renderer);
__internal__ hdr_debug_t sandbox_read_hdr_debug(void);
__internal__ vec4 sandbox_hdr_clear_color(float exposure);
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

    sandbox_setup_hdr(renderer);

    state.camera = (camera3D_t){
        .position = vec3_make(0.f, 2.f, 5.f),
        .target = k_Vec3Zero,
        .fov = 75.f,
        .clip_near = 0.1f,
        .clip_far = 100.f
    };

    if (state.hdr_debug.is_auto && state.is_hdr_available)
        state.is_hdr_active = true;

    log_warn("HDR Available - %d, HDR Active - %d", state.is_hdr_available, state.is_hdr_active);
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

    /* material_tonemap only borrows the framebuffer's texture: the framebuffer owns it. */
    pipeline_free(renderer, state.pipeline_hdr_mesh);
    pipeline_free(renderer, state.pipeline_tonemap);
    framebuffer_free(renderer, &state.hdr);
}

void sandbox_on_update([[maybe_unused]] app_t* app)
{
    input_t* const input = app_get_input(app);
    if (input_key_pressed(input, Key_F1))
        state.pipeline_active = (state.pipeline_active + 1) % SandboxPipeline_Count;

    if (input_key_pressed(input, Key_F2) && state.is_hdr_available)
    {
        state.is_hdr_active = !state.is_hdr_active;
        log_warn("HDR Available - %d, HDR Active - %d", state.is_hdr_available, state.is_hdr_active);
    }

    camera_update_perspective(&state.camera, app_get_input(app), app_get_delta_time(app));
}

void sandbox_on_render([[maybe_unused]] app_t* app)
{
    renderer_t* const renderer = app_get_renderer(app);

    const mat4 transform_cube = mesh_transform(vec3_make(-1.f, 0.f, 0.f), vec3_make(0.f, 45.f, 0.f), k_Vec3One);
    const mat4 transform_floor = mesh_transform(vec3_make(0.f, -0.5f, 0.f), k_Vec3Zero, vec3_make(6.f, 1.f, 6.f));
    const mat4 transform_sphere = mesh_transform(vec3_make(1.f, 0.f, 0.f), k_Vec3Zero, k_Vec3One);

    if (state.is_hdr_active && state.hdr_debug.mode == HdrMode_FullscreenOnly)
    {
        material_t white = state.material_tonemap;
        material_set_texture(&white, MaterialMap_Albedo, texture_get_white(renderer));
        renderer_draw_fullscreen(renderer, &white);
        return;
    }

    if (state.is_hdr_active)
    {
        /* Same colours as the normal pipeline. Raise an albedo above 1 to get values only a floating point
         * framebuffer keeps (the tonemap then rolls them off instead of clipping). */
        material_t cube = state.material_checker;
        material_t sphere = state.material_checker;
        material_t floor = state.material_checker;
        cube.pipeline = sphere.pipeline = floor.pipeline = state.pipeline_hdr_mesh;
        cube.albedo = sphere.albedo = floor.albedo = k_Vec4One;

        cube.texture_tiling = 1.f;
        floor.texture_tiling = 2.f;
        sphere.texture_tiling = 4.f;

        const render_pass_desc_t scene_pass = {
            .target = &state.hdr,
            .clear_colors = { [0] = sandbox_hdr_clear_color(state.material_tonemap.albedo.x) },
            .discard_msaa = true, /* only the resolved image is read later */
            .discard_depth = true,
        };
        const bool is_empty = state.hdr_debug.mode == HdrMode_EmptyPass;
        renderer_begin_pass(renderer, &scene_pass);
        renderer_begin_camera3D(renderer, &state.camera);
        if (!is_empty)
        {
            renderer_draw_mesh(renderer, &cube, &state.mesh_cube, transform_cube);
            renderer_draw_mesh(renderer, &sphere, &state.mesh_sphere, transform_sphere);
            renderer_draw_mesh(renderer, &floor, &state.mesh_floor, transform_floor);
        }
        renderer_end_pass(renderer);

        if (state.hdr_debug.mode == HdrMode_FullWhite)
        {
            material_t white = state.material_tonemap;
            material_set_texture(&white, MaterialMap_Albedo, texture_get_white(renderer));
            renderer_draw_fullscreen(renderer, &white);
            return;
        }

        if (state.hdr_debug.mode == HdrMode_WindowScene)
        {
            /* A window pass with real 3D draws after the multisampled pass, and a 1x draw after it. */
            material_t window = state.material_checker;
            window.pipeline = state.pipelines[SandboxPipeline_Textured];
            renderer_begin_camera3D(renderer, &state.camera);
            renderer_draw_mesh(renderer, &window, &state.mesh_cube, transform_cube);
            renderer_end_camera(renderer);
        }

        if (state.hdr_debug.mode == HdrMode_PassOnly)
        {
            /* Nothing reads the framebuffer: the window shows the ordinary scene. */
            state.material_checker.pipeline = state.pipelines[SandboxPipeline_Textured];
            renderer_begin_camera3D(renderer, &state.camera);
            renderer_draw_mesh(renderer, &state.material_checker, &state.mesh_cube, transform_cube);
            renderer_draw_mesh(renderer, &state.material_checker, &state.mesh_sphere, transform_sphere);
            renderer_draw_mesh(renderer, &state.material_checker, &state.mesh_floor, transform_floor);
            renderer_end_camera(renderer);
            return;
        }

        renderer_draw_fullscreen(renderer, &state.material_tonemap); /* HDR -> window */
        return;
    }

    state.material_checker.pipeline = state.pipelines[state.pipeline_active];
    renderer_begin_camera3D(renderer, &state.camera);

    state.material_checker.texture_tiling = 1.f;
    renderer_draw_mesh(renderer, &state.material_checker, &state.mesh_cube, transform_cube);
    state.material_checker.texture_tiling = 4.f;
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
    const shader_desc_t desc_vertex = { .stage = ShaderStage_Vertex, .uniform_buffer_count = 1 };
    const shader_desc_t desc_fragment = { .stage = ShaderStage_Fragment, .uniform_buffer_count = 1, .sampler_count = 1 };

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

__internal__ void
sandbox_setup_hdr(renderer_t* renderer)
{
    state.hdr_debug = sandbox_read_hdr_debug();
    const hdr_debug_t debug = state.hdr_debug;

    /* window_scale: the framebuffer follows the window size by itself. */
    const framebuffer_desc_t desc_framebuffer = {
        .window_scale = debug.is_fixed_size ? 0.f : 1.f,
        .width = 1280,
        .height = 720,
        .filter = debug.filter,
        .color_formats = { debug.format },
        .has_depth = debug.has_depth,
        .samples = debug.samples,
    };
    state.hdr = framebuffer_make(renderer, &desc_framebuffer);
    if (!framebuffer_is_valid(renderer, state.hdr))
    {
        log_error("Sandbox: no HDR framebuffer on this GPU, F2 is disabled");
        return;
    }

    /* Pipelines are baked for the framebuffer they draw into (formats, sample count, depth). */
    const shader_desc_t desc_vertex = { .stage = ShaderStage_Vertex, .uniform_buffer_count = 1 };
    const shader_desc_t desc_fragment = { .stage = ShaderStage_Fragment, .sampler_count = 1, .uniform_buffer_count = 1 };
    const shader_program_t mesh_shader = shader_load_program(renderer, string_make("Shaders/Mesh.vs.spv"),
                                                             string_make("Shaders/TextureHDR.fs.spv"), &desc_vertex, &desc_fragment);
    const pipeline_desc_t desc_mesh = {
        .vertex_shader = mesh_shader.vertex,
        .fragment_shader = mesh_shader.fragment,
        .vertex_layout = mesh_vertex_layout(),
        .cull_mode = CullMode_Back,
        .depth_mode = debug.has_depth ? DepthMode_ReadWrite : DepthMode_None,
        .target = &state.hdr,
    };
    state.pipeline_hdr_mesh = pipeline_make(renderer, &desc_mesh);
    shader_free_program(renderer, mesh_shader);

    /* The tonemap draws into the window and needs no vertex buffer: an empty vertex layout. */
    const shader_desc_t desc_fullscreen = { .stage = ShaderStage_Vertex };
    const shader_program_t tonemap_shader = shader_load_program(renderer, string_make("Shaders/Fullscreen.vs.spv"),
                                                                string_make("Shaders/Tonemap.fs.spv"), &desc_fullscreen, &desc_fragment);
    const pipeline_desc_t desc_tonemap = {
        .vertex_shader = tonemap_shader.vertex,
        .fragment_shader = tonemap_shader.fragment,
    };
    state.pipeline_tonemap = pipeline_make(renderer, &desc_tonemap);
    shader_free_program(renderer, tonemap_shader);

    state.material_tonemap = material_make(renderer, state.pipeline_tonemap);
    material_set_texture(&state.material_tonemap, MaterialMap_Albedo, framebuffer_get_color(state.hdr, 0));
    state.material_tonemap.albedo = vec4_make(1.f, 1.f, 1.f, 1.f); /* x: exposure */

    state.is_hdr_available = pipeline_is_valid(renderer, state.pipeline_hdr_mesh) && pipeline_is_valid(renderer, state.pipeline_tonemap);
    if (!state.is_hdr_available)
        log_error("Sandbox: the HDR pipelines failed to build, F2 is disabled");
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

__internal__ hdr_debug_t
sandbox_read_hdr_debug(void)
{
    hdr_debug_t debug = { .samples = 4, .format = RenderFormat_RGBA16F, .has_depth = true, .mode = HdrMode_Full };

    const char* const automatic = getenv("MINTY_HDR_AUTO");
    const char* const samples = getenv("MINTY_HDR_SAMPLES");
    const char* const format = getenv("MINTY_HDR_FORMAT");
    const char* const depth = getenv("MINTY_HDR_DEPTH");
    const char* const mode = getenv("MINTY_HDR_MODE");
    const char* const fixed = getenv("MINTY_HDR_FIXED");
    const char* const filter = getenv("MINTY_HDR_FILTER");

    debug.is_fixed_size = fixed != nullptr && fixed[0] == '1';
    debug.filter = (filter != nullptr && strcmp(filter, "nearest") == 0) ? TextureFilter_Nearest : TextureFilter_Linear;

    debug.is_auto = automatic != nullptr && automatic[0] == '1';
    if (samples != nullptr)
        debug.samples = (u32)atoi(samples);
    if (depth != nullptr)
        debug.has_depth = depth[0] != '0';

    if (format != nullptr)
    {
        if (strcmp(format, "rgba8") == 0)
            debug.format = RenderFormat_RGBA8;
        else if (strcmp(format, "r11g11b10f") == 0)
            debug.format = RenderFormat_R11G11B10F;
        else if (strcmp(format, "rgb10a2") == 0)
            debug.format = RenderFormat_RGB10A2;
    }

    if (mode != nullptr)
    {
        if (strcmp(mode, "fullscreen_only") == 0)
            debug.mode = HdrMode_FullscreenOnly;
        else if (strcmp(mode, "pass_only") == 0)
            debug.mode = HdrMode_PassOnly;
        else if (strcmp(mode, "empty_pass") == 0)
            debug.mode = HdrMode_EmptyPass;
        else if (strcmp(mode, "full_white") == 0)
            debug.mode = HdrMode_FullWhite;
        else if (strcmp(mode, "window_scene") == 0)
            debug.mode = HdrMode_WindowScene;
    }

    log_info("HDR setup: samples %u, format %u, depth %d, mode %u", debug.samples, (u32)debug.format, (int)debug.has_depth, (u32)debug.mode);
    return debug;
}

/* The tonemap curve darkens everything, the background included. Clearing to the inverse of the curve gives the
 * background the same colour as in the normal pipeline (the window clear colour, 0.0072 0.0086 0.0134). */
__internal__ float
sandbox_inverse_aces(float target, float exposure)
{
    float low = 0.f;
    float high = 16.f;
    for (int i = 0; i < 40; i++)
    {
        const float x = 0.5f * (low + high);
        const float y = (x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f); /* same fit as Tonemap.fs.glsl */
        if (y < target)
            low = x;
        else
            high = x;
    }
    return 0.5f * (low + high) / (exposure > 0.f ? exposure : 1.f);
}

__internal__ vec4
sandbox_hdr_clear_color(float exposure)
{
    return vec4_make(sandbox_inverse_aces(0.0072f, exposure), sandbox_inverse_aces(0.0086f, exposure),
                     sandbox_inverse_aces(0.0134f, exposure), 1.f);
}
