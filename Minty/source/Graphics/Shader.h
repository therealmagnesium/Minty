#pragma once
#include "Core/String.h"
#include "Graphics/Types.h"

typedef enum : u8
{
    ShaderStage_Vertex = 0,
    ShaderStage_Fragment,
} shader_stage_t;

/*
 * The resource counts must match what the shader declares: SDL_GPU does not reflect them for you.
 * For SPIR-V shaders the descriptor sets are fixed by SDL_GPU:
 *   vertex   : set 0 = samplers / storage textures / storage buffers, set 1 = uniform buffers
 *   fragment : set 2 = samplers / storage textures / storage buffers, set 3 = uniform buffers
 */
typedef struct
{
    string_t entry_point; /* empty = "main" */
    shader_stage_t stage;
    u32 sampler_count;
    u32 storage_texture_count;
    u32 storage_buffer_count;
    u32 uniform_buffer_count;
} shader_desc_t;

typedef struct
{
    shader_t vertex;
    shader_t fragment;
} shader_program_t;

constexpr shader_t Stub_Shader = {};

/* code/code_size: compiled bytecode in the format the renderer's device was created with (SPIR-V).
 * The bytes are copied by the GPU driver, so the caller may free them afterwards. */
[[nodiscard]] shader_t shader_make(renderer_t* renderer, const shader_desc_t* desc, const void* code, u64 code_size);

/* Same, reading the compiled bytecode from a file. */
[[nodiscard]] shader_t shader_load(renderer_t* renderer, string_t path, const shader_desc_t* desc);
[[nodiscard]] shader_program_t shader_load_program(renderer_t* renderer, string_t path_vertex, string_t path_fragment, const shader_desc_t* desc_vertex, const shader_desc_t* desc_fragment);

/* Optional: every shader still alive is released by renderer_free. A shader can be freed as soon as
 * the pipelines that use it have been created. */
void shader_free(renderer_t* renderer, shader_t shader);
void shader_free_program(renderer_t* renderer, shader_program_t shader_program);

[[nodiscard]] bool shader_is_valid(const renderer_t* renderer, shader_t shader);
