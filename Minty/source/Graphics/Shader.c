#include "Graphics/Shader.h"
#include "Graphics/Internal.h"
#include "Core/Log.h"

shader_t shader_make(renderer_t* renderer, const shader_desc_t* desc, const void* code, u64 code_size)
{
    if (renderer == nullptr || desc == nullptr || code == nullptr || code_size == 0)
    {
        log_error("'shader_make' needs a renderer, a description, and non-empty bytecode");
        return Stub_Shader;
    }

    scratch_t scratch = scratch_begin(renderer->arena);
    const char* entry_point = desc->entry_point.size > 0 ? string_to_cstr(renderer->arena, desc->entry_point) : "main";
    if (entry_point == nullptr)
    {
        log_error("Failed to copy a shader entry point name out of the app's arena!");
        scratch_end(scratch);
        return Stub_Shader;
    }

    const SDL_GPUShaderCreateInfo info = {
        .code_size = code_size,
        .code = code,
        .entrypoint = entry_point,
        .format = MINTY_SHADER_FORMAT,
        .stage = desc->stage == ShaderStage_Vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT,
        .num_samplers = desc->sampler_count,
        .num_storage_textures = desc->storage_texture_count,
        .num_storage_buffers = desc->storage_buffer_count,
        .num_uniform_buffers = desc->uniform_buffer_count,
    };
    SDL_GPUShader* const handle = SDL_CreateGPUShader(renderer->handle_device, &info);
    scratch_end(scratch);

    if (handle == nullptr)
    {
        log_error("'SDL_CreateGPUShader' failed: '%s'", SDL_GetError());
        return Stub_Shader;
    }

    void* slot = nullptr;
    const u64 id = pool_acquire(&renderer->shaders, &slot);
    if (id == k_InvalidPoolID)
    {
        log_error("Out of shader slots (%u)! Raise 'k_RendererMaxShaders' in Graphics/Internal.h", k_RendererMaxShaders);
        SDL_ReleaseGPUShader(renderer->handle_device, handle);
        return Stub_Shader;
    }

    struct shader_i* const shader = slot;
    shader->handle = handle;
    shader->stage = desc->stage;
    shader->sampler_count = desc->sampler_count;
    return (shader_t){ .id = id };
}

shader_t shader_load(renderer_t* renderer, string_t path, const shader_desc_t* desc)
{
    if (renderer == nullptr)
        return Stub_Shader;

    size_t size = 0;
    scratch_t scratch = scratch_begin(renderer->arena);

    const string_t path_resolved = path_resolve(renderer->arena, path);
    const char* path_cstr = string_to_cstr(renderer->arena, path_resolved);
    void* const code = path_cstr != nullptr ? SDL_LoadFile(path_cstr, &size) : nullptr;

    scratch_end(scratch);

    if (code == nullptr)
    {
        log_error("Failed to load the shader file '%.*s': '%s'", string_arg(path), SDL_GetError());
        return Stub_Shader;
    }

    const shader_t shader = shader_make(renderer, desc, code, size);
    SDL_free(code);
    return shader;
}

shader_program_t shader_load_program(renderer_t* renderer, string_t path_vertex, string_t path_fragment, const shader_desc_t* desc_vertex, const shader_desc_t* desc_fragment)
{
    return (shader_program_t){
        .vertex = shader_load(renderer, path_vertex, desc_vertex),
        .fragment = shader_load(renderer, path_fragment, desc_fragment),
    };
}

void shader_free(renderer_t* renderer, shader_t shader)
{
    if (renderer == nullptr)
        return;

    struct shader_i* const item = pool_get(&renderer->shaders, shader.id);
    if (item == nullptr)
    {
        log_warn("'shader_free' called with a null or already freed shader handle");
        return;
    }

    SDL_ReleaseGPUShader(renderer->handle_device, item->handle);
    (void)pool_release(&renderer->shaders, shader.id);
}

void shader_free_program(renderer_t* renderer, shader_program_t shader_program)
{
    shader_free(renderer, shader_program.vertex);
    shader_free(renderer, shader_program.fragment);
}

bool shader_is_valid(const renderer_t* renderer, shader_t shader)
{
    return renderer != nullptr && pool_get(&renderer->shaders, shader.id) != nullptr;
}

void shader_release_all(renderer_t* renderer)
{
    for (u32 i = 0; i < renderer->shaders.capacity; i++)
    {
        struct shader_i* const item = pool_at(&renderer->shaders, i);
        if (item == nullptr)
            continue;

        SDL_ReleaseGPUShader(renderer->handle_device, item->handle);
        (void)pool_release_at(&renderer->shaders, i);
    }
}
