#pragma once
#include <math.h>

//-----Types--------------------------------------------------------------------------------------------------------------
typedef union
{
    struct
    {
        float x;
        float y;
    };
    struct
    {
        float u;
        float v;
    };
    float data[2];
} vec2_t;

typedef union
{
    struct
    {
        float x;
        float y;
        float z;
    };
    struct
    {
        float r;
        float g;
        float b;
    };
    float data[3];
} vec3_t;

// Aligned to 16 bytes for SIMD and GPU uniform buffer compatibility
typedef union
{
    struct
    {
        float x;
        float y;
        float z;
        float w;
    };
    struct
    {
        float r;
        float g;
        float b;
        float a;
    };
    alignas(16) float data[4];
} vec4_t;

typedef vec2_t vec2;
typedef vec3_t vec3;
typedef vec4_t vec4;

static_assert(sizeof(vec2) == sizeof(float) * 2, "vec2 has unexpected padding");
static_assert(sizeof(vec3) == sizeof(float) * 3, "vec3 has unexpected padding");
static_assert(sizeof(vec4) == sizeof(float) * 4, "vec4 has unexpected padding");

//-----Constants & Defines--------------------------------------------------------------------------------------------------------------
constexpr float k_Epsilon = 1e-6f;

constexpr vec2 k_Vec2Zero = { .x = 0.0f, .y = 0.0f };
constexpr vec2 k_Vec2One = { .x = 1.0f, .y = 1.0f };

constexpr vec3 k_Vec3Zero = { .x = 0.0f, .y = 0.0f, .z = 0.0f };
constexpr vec3 k_Vec3One = { .x = 1.0f, .y = 1.0f, .z = 1.0f };
constexpr vec3 k_Vec3Up = { .x = 0.0f, .y = 1.0f, .z = 0.0f };
constexpr vec3 k_Vec3Forward = { .x = 0.0f, .y = 0.0f, .z = -1.0f };

constexpr vec4 k_Vec4Zero = { .x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 0.f };
constexpr vec4 k_Vec4One = { .x = 1.0f, .y = 1.0f, .z = 1.0f, .w = 1.f };

#define vec2_fmt "<%.3f, %.3f>"
#define vec3_fmt "<%.3f, %.3f, %.3f>"
#define vec4_fmt "<%.3f, %.3f, %.3f, %.3f>"

//-----Constructor functions--------------------------------------------------------------------------------------------------------------
[[nodiscard]] static inline vec2 vec2_make(float x, float y)
{
    return (vec2){
        .x = x,
        .y = y,
    };
}

[[nodiscard]] static inline vec3 vec3_make(float x, float y, float z)
{
    return (vec3){ .x = x, .y = y, .z = z };
}

[[nodiscard]] static inline vec4 vec4_make(float x, float y, float z, float w)
{
    return (vec4){ .x = x, .y = y, .z = z, .w = w };
}

//-----Vector2 operation functions--------------------------------------------------------------------------------------------------------------
[[nodiscard]] static inline vec2 vec2_add(vec2 a, vec2 b)
{
    return vec2_make(a.x + b.x, a.y + b.y);
}

[[nodiscard]] static inline vec2 vec2_sub(vec2 a, vec2 b)
{
    return vec2_make(a.x - b.x, a.y - b.y);
}

[[nodiscard]] static inline vec2 vec2_scale(vec2 v, float s)
{
    return vec2_make(v.x * s, v.y * s);
}

[[nodiscard]] static inline float vec2_dot(vec2 a, vec2 b)
{
    return a.x * b.x + a.y * b.y;
}

[[nodiscard]] static inline float vec2_cross(vec2 a, vec2 b)
{
    return a.x * b.y - a.y * b.x;
}

[[nodiscard]] static inline float vec2_length(vec2 v)
{
    return sqrtf(vec2_dot(v, v));
}

[[nodiscard]] static inline vec2 vec2_normalize(vec2 v)
{
    const float length = vec2_length(v);
    if (length <= k_Epsilon)
    {
        return k_Vec2Zero;
    }
    return vec2_scale(v, 1.0f / length);
}

[[nodiscard]] static inline vec2 vec2_lerp(vec2 a, vec2 b, float t)
{
    return vec2_make(a.x + (b.x - a.x) * t,
                     a.y + (b.y - a.y) * t);
}

//-----Vector3 operation functions--------------------------------------------------------------------------------------------------------------
[[nodiscard]] static inline vec3 vec3_add(vec3 a, vec3 b)
{
    return vec3_make(a.x + b.x,
                     a.y + b.y,
                     a.z + b.z);
}

[[nodiscard]] static inline vec3 vec3_sub(vec3 a, vec3 b)
{
    return vec3_make(a.x - b.x,
                     a.y - b.y,
                     a.z - b.z);
}

[[nodiscard]] static inline vec3 vec3_scale(vec3 v, float s)
{
    return vec3_make(v.x * s,
                     v.y * s,
                     v.z * s);
}

[[nodiscard]] static inline float vec3_dot(vec3 a, vec3 b)
{
    return a.x * b.x +
           a.y * b.y +
           a.z * b.z;
}

[[nodiscard]] static inline vec3 vec3_cross(vec3 a, vec3 b)
{
    return vec3_make(a.y * b.z - a.z * b.y,
                     a.z * b.x - a.x * b.z,
                     a.x * b.y - a.y * b.x);
}

[[nodiscard]] static inline float vec3_length(vec3 v)
{
    return sqrtf(vec3_dot(v, v));
}

[[nodiscard]] static inline vec3 vec3_normalize(vec3 v)
{
    const float length = vec3_length(v);
    if (length <= k_Epsilon)
    {
        return k_Vec3Zero;
    }
    return vec3_scale(v, 1.0f / length);
}

[[nodiscard]] static inline vec3 vec3_lerp(vec3 a, vec3 b, float t)
{
    return vec3_make(a.x + (b.x - a.x) * t,
                     a.y + (b.y - a.y) * t,
                     a.z + (b.z - a.z) * t);
}

//-----Vector4 operation functions--------------------------------------------------------------------------------------------------------------
[[nodiscard]] static inline vec4 vec4_add(vec4 a, vec4 b)
{
    return vec4_make(a.x + b.x,
                     a.y + b.y,
                     a.z + b.z,
                     a.w + b.w);
}

[[nodiscard]] static inline vec4 vec4_sub(vec4 a, vec4 b)
{
    return vec4_make(a.x - b.x,
                     a.y - b.y,
                     a.z - b.z,
                     a.w - b.w);
}

[[nodiscard]] static inline vec4 vec4_scale(vec4 v, float s)
{
    return vec4_make(v.x * s,
                     v.y * s,
                     v.z * s,
                     v.w * s);
}

[[nodiscard]] static inline float vec4_dot(vec4 a, vec4 b)
{
    return a.x * b.x +
           a.y * b.y +
           a.z * b.z +
           a.w * b.w;
}

[[nodiscard]] static inline vec4 vec4_cross(vec4 a, vec4 b)
{
    return vec4_make(a.y * b.z - a.z * b.y,
                     a.z * b.x - a.x * b.z,
                     a.x * b.y - a.y * b.x,
                     0.f);
}

[[nodiscard]] static inline float vec4_length(vec4 v)
{
    return sqrtf(vec4_dot(v, v));
}

[[nodiscard]] static inline vec4 vec4_normalize(vec4 v)
{
    const float length = vec4_length(v);
    if (length <= k_Epsilon)
    {
        return k_Vec4Zero;
    }
    return vec4_scale(v, 1.0f / length);
}

[[nodiscard]] static inline vec4 vec4_lerp(vec4 a, vec4 b, float t)
{
    return vec4_make(a.x + (b.x - a.x) * t,
                     a.y + (b.y - a.y) * t,
                     a.z + (b.z - a.z) * t,
                     a.w + (b.w - a.w) * t);
}

//-----Generic Helpers--------------------------------------------------------------------------------------------------------------

// Unary & single-vector operations
#define vec_length(v) _Generic((v), \
    vec2: vec2_length,              \
    vec3: vec3_length,              \
    vec4: vec4_length)(v)

#define vec_normalize(v) _Generic((v), \
    vec2: vec2_normalize,              \
    vec3: vec3_normalize,              \
    vec4: vec4_normalize)(v)

// Vector-scalar operations
#define vec_scale(v, s) _Generic((v), \
    vec2: vec2_scale,                 \
    vec3: vec3_scale,                 \
    vec4: vec4_scale)((v), (s))

// Binary vector-vector operations (dispatches on the first argument)
#define vec_add(a, b) _Generic((a), \
    vec2: vec2_add,                 \
    vec3: vec3_add,                 \
    vec4: vec4_add)((a), (b))

#define vec_sub(a, b) _Generic((a), \
    vec2: vec2_sub,                 \
    vec3: vec3_sub,                 \
    vec4: vec4_sub)((a), (b))

#define vec_dot(a, b) _Generic((a), \
    vec2: vec2_dot,                 \
    vec3: vec3_dot,                 \
    vec4: vec4_dot)((a), (b))

#define vec_cross(a, b) _Generic((a), \
    vec2: vec2_cross,                 \
    vec3: vec3_cross,                 \
    vec4: vec4_cross)((a), (b))

#define vec_lerp(a, b, t) _Generic((a), \
    vec2: vec2_lerp,                    \
    vec3: vec3_lerp,                    \
    vec4: vec4_lerp)((a), (b), (t))
