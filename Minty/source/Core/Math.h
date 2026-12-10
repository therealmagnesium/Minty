#pragma once
#include <math.h>
#include "Core/Types.h"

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

// Hamilton quaternion stored as (x, y, z, w) for 16-byte alignment and GPU compatibility
typedef union
{
    struct
    {
        float x;
        float y;
        float z;
        float w;
    };
    vec4_t v4;
    alignas(16) float data[4];
} quat_t;

// Column-major 4x4 matrix (columns[col].data[row] == m[col][row] in GLSL/GLM)
typedef union
{
    vec4_t columns[4];
    float data[16];
} mat4_t;

typedef vec2_t vec2;
typedef vec3_t vec3;
typedef vec4_t vec4;
typedef quat_t quat;
typedef mat4_t mat4;

static_assert(sizeof(vec2) == sizeof(float) * 2, "vec2 has unexpected padding");
static_assert(sizeof(vec3) == sizeof(float) * 3, "vec3 has unexpected padding");
static_assert(sizeof(vec4) == sizeof(float) * 4, "vec4 has unexpected padding");
static_assert(sizeof(quat) == sizeof(float) * 4, "quat has unexpected padding");
static_assert(sizeof(mat4) == sizeof(float) * 16, "mat4 has unexpected padding");

//-----Constants & Defines--------------------------------------------------------------------------------------------------------------
constexpr float k_Epsilon = 1e-6f;
constexpr float k_Pi = 3.14159265358979323846f;
constexpr float k_Tau = 6.28318530717958647692f;
constexpr float k_DegToRad = k_Pi / 180.0f;
constexpr float k_RadToDeg = 180.0f / k_Pi;

constexpr vec2 k_Vec2Zero = { .x = 0.0f, .y = 0.0f };
constexpr vec2 k_Vec2One = { .x = 1.0f, .y = 1.0f };

constexpr vec3 k_Vec3Zero = { .x = 0.0f, .y = 0.0f, .z = 0.0f };
constexpr vec3 k_Vec3One = { .x = 1.0f, .y = 1.0f, .z = 1.0f };
constexpr vec3 k_Vec3Right = { .x = 1.0f, .y = 0.0f, .z = 0.0f };
constexpr vec3 k_Vec3Up = { .x = 0.0f, .y = 1.0f, .z = 0.0f };
constexpr vec3 k_Vec3Forward = { .x = 0.0f, .y = 0.0f, .z = -1.0f };

constexpr vec4 k_Vec4Zero = { .x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 0.0f };
constexpr vec4 k_Vec4One = { .x = 1.0f, .y = 1.0f, .z = 1.0f, .w = 1.0f };

constexpr quat k_QuatIdentity = { .x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f };

constexpr mat4 k_Mat4Identity = {
    .columns = {
        { .x = 1.0f, .y = 0.0f, .z = 0.0f, .w = 0.0f },
        { .x = 0.0f, .y = 1.0f, .z = 0.0f, .w = 0.0f },
        { .x = 0.0f, .y = 0.0f, .z = 1.0f, .w = 0.0f },
        { .x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f },
    }
};

#define vec2_fmt "<%.3f, %.3f>"
#define vec3_fmt "<%.3f, %.3f, %.3f>"
#define vec4_fmt "<%.3f, %.3f, %.3f, %.3f>"
#define quat_fmt "<%.3f, %.3f, %.3f, %.3f>"

//-----Scalar helpers--------------------------------------------------------------------------------------------------------------
[[nodiscard]] static inline float radians(float degrees) { return degrees * k_DegToRad; }
[[nodiscard]] static inline float degrees(float radians) { return radians * k_RadToDeg; }

[[nodiscard]] static inline float clampf(float v, float min_val, float max_val)
{
    return v < min_val ? min_val : (v > max_val ? max_val : v);
}

//-----Comparison helpers--------------------------------------------------------------------------------------------------------------
[[nodiscard]] static inline bool vec2_is_equal(vec2 a, vec2 b)
{
    return a.x == b.x &&
           a.y == b.y;
}

[[nodiscard]] static inline bool vec3_is_equal(vec3 a, vec3 b)
{
    return a.x == b.x &&
           a.y == b.y &&
           a.z == b.z;
}

[[nodiscard]] static inline bool vec4_is_equal(vec4 a, vec4 b)
{
    return a.x == b.x &&
           a.y == b.y &&
           a.z == b.z &&
           a.w == b.w;
}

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

[[nodiscard]] static inline quat quat_make(float x, float y, float z, float w)
{
    return (quat){ .x = x, .y = y, .z = z, .w = w };
}

[[nodiscard]] static inline mat4 mat4_diagonal(float s)
{
    return (mat4){
        .columns = {
            { .x = s, .y = 0.0f, .z = 0.0f, .w = 0.0f },
            { .x = 0.0f, .y = s, .z = 0.0f, .w = 0.0f },
            { .x = 0.0f, .y = 0.0f, .z = s, .w = 0.0f },
            { .x = 0.0f, .y = 0.0f, .z = 0.0f, .w = s },
        }
    };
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

[[nodiscard]] static inline vec3 vec3_negate(vec3 v)
{
    return vec3_make(-v.x, -v.y, -v.z);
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
                     0.0f);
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

//-----Quaternion operation functions (GLM compatible)------------------------------------------------------------------------------------
[[nodiscard]] static inline float quat_dot(quat a, quat b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

[[nodiscard]] static inline float quat_length(quat q)
{
    return sqrtf(quat_dot(q, q));
}

[[nodiscard]] static inline quat quat_normalize(quat q)
{
    const float len = quat_length(q);
    if (len <= k_Epsilon)
    {
        return k_QuatIdentity;
    }
    const float inv = 1.0f / len;
    return quat_make(q.x * inv, q.y * inv, q.z * inv, q.w * inv);
}

[[nodiscard]] static inline quat quat_conjugate(quat q)
{
    return quat_make(-q.x, -q.y, -q.z, q.w);
}

[[nodiscard]] static inline quat quat_inverse(quat q)
{
    const float len_sq = quat_dot(q, q);
    if (len_sq <= k_Epsilon)
    {
        return k_QuatIdentity;
    }
    const float inv = 1.0f / len_sq;
    return quat_make(-q.x * inv, -q.y * inv, -q.z * inv, q.w * inv);
}

[[nodiscard]] static inline quat quat_mul(quat a, quat b)
{
    return quat_make(
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z);
}

// Rotates a 3D vector by a unit quaternion: q * v * q^-1
[[nodiscard]] static inline vec3 quat_rotate_vec3(quat q, vec3 v)
{
    const vec3 u = vec3_make(q.x, q.y, q.z);
    const vec3 uv = vec3_cross(u, v);
    const vec3 uuv = vec3_cross(u, uv);
    return vec3_add(v, vec3_scale(vec3_add(vec3_scale(uv, q.w), uuv), 2.0f));
}

// Equivalent to glm::angleAxis(angle_rad, normalized_axis)
[[nodiscard]] static inline quat quat_from_axis_angle(vec3 axis, float angle_rad)
{
    const vec3 n = vec3_normalize(axis);
    const float half = angle_rad * 0.5f;
    const float s = sinf(half);
    return quat_make(n.x * s, n.y * s, n.z * s, cosf(half));
}

// Equivalent to glm::quat(vec3(pitch, yaw, roll)) in radians
[[nodiscard]] static inline quat quat_from_euler(vec3 euler_rad)
{
    const vec3 c = vec3_make(cosf(euler_rad.x * 0.5f), cosf(euler_rad.y * 0.5f), cosf(euler_rad.z * 0.5f));
    const vec3 s = vec3_make(sinf(euler_rad.x * 0.5f), sinf(euler_rad.y * 0.5f), sinf(euler_rad.z * 0.5f));

    return quat_make(
        s.x * c.y * c.z - c.x * s.y * s.z,
        c.x * s.y * c.z + s.x * c.y * s.z,
        c.x * c.y * s.z - s.x * s.y * c.z,
        c.x * c.y * c.z + s.x * s.y * s.z);
}

// Equivalent to glm::eulerAngles(q) -> vec3(pitch, yaw, roll) in radians
[[nodiscard]] static inline vec3 quat_to_euler(quat q)
{
    // Pitch (x-axis rotation)
    const float sinp_cosy = 2.0f * (q.w * q.x + q.y * q.z);
    const float cosp_cosy = 1.0f - 2.0f * (q.x * q.x + q.y * q.y);
    const float pitch = atan2f(sinp_cosy, cosp_cosy);

    // Yaw (y-axis rotation)
    const float siny = clampf(2.0f * (q.w * q.y - q.z * q.x), -1.0f, 1.0f);
    const float yaw = asinf(siny);

    // Roll (z-axis rotation)
    const float sinr_cosy = 2.0f * (q.w * q.z + q.x * q.y);
    const float cosr_cosy = 1.0f - 2.0f * (q.y * q.y + q.z * q.z);
    const float roll = atan2f(sinr_cosy, cosr_cosy);

    return vec3_make(pitch, yaw, roll);
}

// Normalized linear interpolation (shortest path)
[[nodiscard]] static inline quat quat_nlerp(quat a, quat b, float t)
{
    if (quat_dot(a, b) < 0.0f)
    {
        b = quat_make(-b.x, -b.y, -b.z, -b.w);
    }
    return quat_normalize(quat_make(
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t,
        a.w + (b.w - a.w) * t));
}

// Spherical linear interpolation (equivalent to glm::slerp)
[[nodiscard]] static inline quat quat_slerp(quat a, quat b, float t)
{
    float cos_theta = quat_dot(a, b);
    if (cos_theta < 0.0f)
    {
        b = quat_make(-b.x, -b.y, -b.z, -b.w);
        cos_theta = -cos_theta;
    }

    if (cos_theta > 1.0f - k_Epsilon)
    {
        return quat_nlerp(a, b, t);
    }

    const float angle = acosf(clampf(cos_theta, -1.0f, 1.0f));
    const float inv_sin = 1.0f / sinf(angle);
    const float s0 = sinf((1.0f - t) * angle) * inv_sin;
    const float s1 = sinf(t * angle) * inv_sin;

    return quat_make(
        s0 * a.x + s1 * b.x,
        s0 * a.y + s1 * b.y,
        s0 * a.z + s1 * b.z,
        s0 * a.w + s1 * b.w);
}

//-----Matrix4 operation functions (Column-Major, GLM compatible)------------------------------------------------------------------------
[[nodiscard]] static inline mat4 mat4_mul(mat4 a, mat4 b)
{
    mat4 result = {};
    for (s32 col = 0; col < 4; ++col)
    {
        const vec4 b_col = b.columns[col];
        vec4 res_col = vec4_scale(a.columns[0], b_col.x);
        res_col = vec4_add(res_col, vec4_scale(a.columns[1], b_col.y));
        res_col = vec4_add(res_col, vec4_scale(a.columns[2], b_col.z));
        res_col = vec4_add(res_col, vec4_scale(a.columns[3], b_col.w));
        result.columns[col] = res_col;
    }
    return result;
}

[[nodiscard]] static inline vec4 mat4_mul_vec4(mat4 m, vec4 v)
{
    vec4 result = vec4_scale(m.columns[0], v.x);
    result = vec4_add(result, vec4_scale(m.columns[1], v.y));
    result = vec4_add(result, vec4_scale(m.columns[2], v.z));
    result = vec4_add(result, vec4_scale(m.columns[3], v.w));
    return result;
}

[[nodiscard]] static inline mat4 mat4_transpose(mat4 m)
{
    mat4 result;
    for (s32 c = 0; c < 4; ++c)
    {
        for (s32 r = 0; r < 4; ++r)
        {
            result.columns[c].data[r] = m.columns[r].data[c];
        }
    }
    return result;
}

// Equivalent to glm::inverse(m)
[[nodiscard]] static inline mat4 mat4_inverse(mat4 m)
{
    const float c00 = m.columns[2].z * m.columns[3].w - m.columns[3].z * m.columns[2].w;
    const float c02 = m.columns[1].z * m.columns[3].w - m.columns[3].z * m.columns[1].w;
    const float c03 = m.columns[1].z * m.columns[2].w - m.columns[2].z * m.columns[1].w;

    const float c04 = m.columns[2].y * m.columns[3].w - m.columns[3].y * m.columns[2].w;
    const float c06 = m.columns[1].y * m.columns[3].w - m.columns[3].y * m.columns[1].w;
    const float c07 = m.columns[1].y * m.columns[2].w - m.columns[2].y * m.columns[1].w;

    const float c08 = m.columns[2].y * m.columns[3].z - m.columns[3].y * m.columns[2].z;
    const float c10 = m.columns[1].y * m.columns[3].z - m.columns[3].y * m.columns[1].z;
    const float c11 = m.columns[1].y * m.columns[2].z - m.columns[2].y * m.columns[1].z;

    const float c12 = m.columns[2].x * m.columns[3].w - m.columns[3].x * m.columns[2].w;
    const float c14 = m.columns[1].x * m.columns[3].w - m.columns[3].x * m.columns[1].w;
    const float c15 = m.columns[1].x * m.columns[2].w - m.columns[2].x * m.columns[1].w;

    const float c16 = m.columns[2].x * m.columns[3].z - m.columns[3].x * m.columns[2].z;
    const float c18 = m.columns[1].x * m.columns[3].z - m.columns[3].x * m.columns[1].z;
    const float c19 = m.columns[1].x * m.columns[2].z - m.columns[2].x * m.columns[1].z;

    const float c20 = m.columns[2].x * m.columns[3].y - m.columns[3].x * m.columns[2].y;
    const float c22 = m.columns[1].x * m.columns[3].y - m.columns[3].x * m.columns[1].y;
    const float c23 = m.columns[1].x * m.columns[2].y - m.columns[2].x * m.columns[1].y;

    const vec4 fac0 = vec4_make(c00, c00, c02, c03);
    const vec4 fac1 = vec4_make(c04, c04, c06, c07);
    const vec4 fac2 = vec4_make(c08, c08, c10, c11);
    const vec4 fac3 = vec4_make(c12, c12, c14, c15);
    const vec4 fac4 = vec4_make(c16, c16, c18, c19);
    const vec4 fac5 = vec4_make(c20, c20, c22, c23);

    const vec4 vec0 = vec4_make(m.columns[1].x, m.columns[0].x, m.columns[0].x, m.columns[0].x);
    const vec4 vec1 = vec4_make(m.columns[1].y, m.columns[0].y, m.columns[0].y, m.columns[0].y);
    const vec4 vec2 = vec4_make(m.columns[1].z, m.columns[0].z, m.columns[0].z, m.columns[0].z);
    const vec4 vec3 = vec4_make(m.columns[1].w, m.columns[0].w, m.columns[0].w, m.columns[0].w);

    vec4 inv0 = vec4_make(
        vec1.x * fac0.x - vec2.x * fac1.x + vec3.x * fac2.x,
        vec1.y * fac0.y - vec2.y * fac1.y + vec3.y * fac2.y,
        vec1.z * fac0.z - vec2.z * fac1.z + vec3.z * fac2.z,
        vec1.w * fac0.w - vec2.w * fac1.w + vec3.w * fac2.w);

    vec4 inv1 = vec4_make(
        vec0.x * fac0.x - vec2.x * fac3.x + vec3.x * fac4.x,
        vec0.y * fac0.y - vec2.y * fac3.y + vec3.y * fac4.y,
        vec0.z * fac0.z - vec2.z * fac3.z + vec3.z * fac4.z,
        vec0.w * fac0.w - vec2.w * fac3.w + vec3.w * fac4.w);

    vec4 inv2 = vec4_make(
        vec0.x * fac1.x - vec1.x * fac3.x + vec3.x * fac5.x,
        vec0.y * fac1.y - vec1.y * fac3.y + vec3.y * fac5.y,
        vec0.z * fac1.z - vec1.z * fac3.z + vec3.z * fac5.z,
        vec0.w * fac1.w - vec1.w * fac3.w + vec3.w * fac5.w);

    vec4 inv3 = vec4_make(
        vec0.x * fac2.x - vec1.x * fac4.x + vec2.x * fac5.x,
        vec0.y * fac2.y - vec1.y * fac4.y + vec2.y * fac5.y,
        vec0.z * fac2.z - vec1.z * fac4.z + vec2.z * fac5.z,
        vec0.w * fac2.w - vec1.w * fac4.w + vec2.w * fac5.w);

    inv0 = vec4_make(+inv0.x, -inv0.y, +inv0.z, -inv0.w);
    inv1 = vec4_make(-inv1.x, +inv1.y, -inv1.z, +inv1.w);
    inv2 = vec4_make(+inv2.x, -inv2.y, +inv2.z, -inv2.w);
    inv3 = vec4_make(-inv3.x, +inv3.y, -inv3.z, +inv3.w);

    const vec4 row0 = vec4_make(inv0.x, inv1.x, inv2.x, inv3.x);
    const float det = vec4_dot(m.columns[0], row0);
    /* Only reject truly singular matrices: valid projections have determinants far below k_Epsilon. */
    if (det == 0.0f || !isfinite(det))
    {
        return k_Mat4Identity;
    }

    const float inv_det = 1.0f / det;
    return (mat4){
        .columns = {
            vec4_scale(inv0, inv_det),
            vec4_scale(inv1, inv_det),
            vec4_scale(inv2, inv_det),
            vec4_scale(inv3, inv_det),
        }
    };
}

//-----Matrix4 Transforms (GLM style: takes base matrix `m` and post-multiplies)---------------------------------------------------------
// Equivalent to glm::translate(m, v)
[[nodiscard]] static inline mat4 mat4_translate(mat4 m, vec3 v)
{
    mat4 result = m;
    vec4 col3 = vec4_scale(m.columns[0], v.x);
    col3 = vec4_add(col3, vec4_scale(m.columns[1], v.y));
    col3 = vec4_add(col3, vec4_scale(m.columns[2], v.z));
    result.columns[3] = vec4_add(col3, m.columns[3]);
    return result;
}

// Equivalent to glm::scale(m, v)
[[nodiscard]] static inline mat4 mat4_scale(mat4 m, vec3 v)
{
    return (mat4){
        .columns = {
            vec4_scale(m.columns[0], v.x),
            vec4_scale(m.columns[1], v.y),
            vec4_scale(m.columns[2], v.z),
            m.columns[3],
        }
    };
}

// Equivalent to glm::rotate(m, angle_rad, axis)
[[nodiscard]] static inline mat4 mat4_rotate(mat4 m, float angle_rad, vec3 axis)
{
    const float c = cosf(angle_rad);
    const float s = sinf(angle_rad);
    const vec3 a = vec3_normalize(axis);
    const vec3 temp = vec3_scale(a, 1.0f - c);

    mat4 rot = {};
    rot.columns[0].x = c + temp.x * a.x;
    rot.columns[0].y = temp.x * a.y + s * a.z;
    rot.columns[0].z = temp.x * a.z - s * a.y;

    rot.columns[1].x = temp.y * a.x - s * a.z;
    rot.columns[1].y = c + temp.y * a.y;
    rot.columns[1].z = temp.y * a.z + s * a.x;

    rot.columns[2].x = temp.z * a.x + s * a.y;
    rot.columns[2].y = temp.z * a.y - s * a.x;
    rot.columns[2].z = c + temp.z * a.z;

    return (mat4){
        .columns = {
            vec4_add(vec4_add(vec4_scale(m.columns[0], rot.columns[0].x),
                              vec4_scale(m.columns[1], rot.columns[0].y)),
                     vec4_scale(m.columns[2], rot.columns[0].z)),
            vec4_add(vec4_add(vec4_scale(m.columns[0], rot.columns[1].x),
                              vec4_scale(m.columns[1], rot.columns[1].y)),
                     vec4_scale(m.columns[2], rot.columns[1].z)),
            vec4_add(vec4_add(vec4_scale(m.columns[0], rot.columns[2].x),
                              vec4_scale(m.columns[1], rot.columns[2].y)),
                     vec4_scale(m.columns[2], rot.columns[2].z)),
            m.columns[3],
        }
    };
}

// Equivalent to glm::mat4_cast(q)
[[nodiscard]] static inline mat4 mat4_from_quat(quat q)
{
    const float xx = q.x * q.x;
    const float yy = q.y * q.y;
    const float zz = q.z * q.z;
    const float xz = q.x * q.z;
    const float xy = q.x * q.y;
    const float yz = q.y * q.z;
    const float wx = q.w * q.x;
    const float wy = q.w * q.y;
    const float wz = q.w * q.z;

    return (mat4){
        .columns = {
            { .x = 1.0f - 2.0f * (yy + zz), .y = 2.0f * (xy + wz), .z = 2.0f * (xz - wy), .w = 0.0f },
            { .x = 2.0f * (xy - wz), .y = 1.0f - 2.0f * (xx + zz), .z = 2.0f * (yz + wx), .w = 0.0f },
            { .x = 2.0f * (xz + wy), .y = 2.0f * (yz - wx), .z = 1.0f - 2.0f * (xx + yy), .w = 0.0f },
            { .x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f },
        }
    };
}

// Equivalent to glm::quat_cast(m)
[[nodiscard]] static inline quat quat_from_mat4(mat4 m)
{
    const float four_x_sq_minus1 = m.columns[0].x - m.columns[1].y - m.columns[2].z;
    const float four_y_sq_minus1 = m.columns[1].y - m.columns[0].x - m.columns[2].z;
    const float four_z_sq_minus1 = m.columns[2].z - m.columns[0].x - m.columns[1].y;
    const float four_w_sq_minus1 = m.columns[0].x + m.columns[1].y + m.columns[2].z;

    s32 biggest_index = 0;
    float four_biggest_sq_minus1 = four_w_sq_minus1;
    if (four_x_sq_minus1 > four_biggest_sq_minus1)
    {
        four_biggest_sq_minus1 = four_x_sq_minus1;
        biggest_index = 1;
    }
    if (four_y_sq_minus1 > four_biggest_sq_minus1)
    {
        four_biggest_sq_minus1 = four_y_sq_minus1;
        biggest_index = 2;
    }
    if (four_z_sq_minus1 > four_biggest_sq_minus1)
    {
        four_biggest_sq_minus1 = four_z_sq_minus1;
        biggest_index = 3;
    }

    const float biggest_val = sqrtf(four_biggest_sq_minus1 + 1.0f) * 0.5f;
    const float mult = 0.25f / biggest_val;

    switch (biggest_index)
    {
        case 0:
            return quat_make(
                (m.columns[1].z - m.columns[2].y) * mult,
                (m.columns[2].x - m.columns[0].z) * mult,
                (m.columns[0].y - m.columns[1].x) * mult,
                biggest_val);
        case 1:
            return quat_make(
                biggest_val,
                (m.columns[0].y + m.columns[1].x) * mult,
                (m.columns[2].x + m.columns[0].z) * mult,
                (m.columns[1].z - m.columns[2].y) * mult);
        case 2:
            return quat_make(
                (m.columns[0].y + m.columns[1].x) * mult,
                biggest_val,
                (m.columns[1].z + m.columns[2].y) * mult,
                (m.columns[2].x - m.columns[0].z) * mult);
        default:
            return quat_make(
                (m.columns[2].x + m.columns[0].z) * mult,
                (m.columns[1].z + m.columns[2].y) * mult,
                biggest_val,
                (m.columns[0].y - m.columns[1].x) * mult);
    }
}

// Equivalent to glm::eulerAngleYXZ(yaw, pitch, roll) - ideal for FPS / free-look cameras
[[nodiscard]] static inline mat4 mat4_from_euler_yxz(float yaw_rad, float pitch_rad, float roll_rad)
{
    const float cy = cosf(yaw_rad), sy = sinf(yaw_rad);
    const float cp = cosf(pitch_rad), sp = sinf(pitch_rad);
    const float cr = cosf(roll_rad), sr = sinf(roll_rad);

    return (mat4){
        .columns = {
            { .x = cy * cr + sy * sp * sr, .y = cp * sr, .z = -sy * cr + cy * sp * sr, .w = 0.0f },
            { .x = -cy * sr + sy * sp * cr, .y = cp * cr, .z = sy * sr + cy * sp * cr, .w = 0.0f },
            { .x = sy * cp, .y = -sp, .z = cy * cp, .w = 0.0f },
            { .x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f },
        }
    };
}

//-----Camera View & Projection Matrices (Right-Handed, [0, 1] Depth for SDL_GPU / SPIR-V)-------------------------------------------
// Equivalent to glm::lookAtRH(eye, center, up)
[[nodiscard]] static inline mat4 mat4_look_at(vec3 eye, vec3 center, vec3 up)
{
    const vec3 f = vec3_normalize(vec3_sub(center, eye));
    const vec3 s = vec3_normalize(vec3_cross(f, up));
    const vec3 u = vec3_cross(s, f);

    return (mat4){
        .columns = {
            { .x = s.x, .y = u.x, .z = -f.x, .w = 0.0f },
            { .x = s.y, .y = u.y, .z = -f.y, .w = 0.0f },
            { .x = s.z, .y = u.z, .z = -f.z, .w = 0.0f },
            { .x = -vec3_dot(s, eye), .y = -vec3_dot(u, eye), .z = vec3_dot(f, eye), .w = 1.0f },
        }
    };
}

// Equivalent to glm::perspectiveRH_ZO(fov_y_rad, aspect, near_z, far_z)
[[nodiscard]] static inline mat4 mat4_perspective(float fov_y_rad, float aspect, float near_z, float far_z)
{
    const float tan_half_fov = tanf(fov_y_rad * 0.5f);

    mat4 result = {};
    result.columns[0].x = 1.0f / (aspect * tan_half_fov);
    result.columns[1].y = 1.0f / tan_half_fov;
    result.columns[2].z = far_z / (near_z - far_z);
    result.columns[2].w = -1.0f;
    result.columns[3].z = -(far_z * near_z) / (far_z - near_z);
    return result;
}

// Equivalent to glm::orthoRH_ZO(left, right, bottom, top, near_z, far_z)
[[nodiscard]] static inline mat4 mat4_ortho(float left, float right, float bottom, float top, float near_z, float far_z)
{
    mat4 result = k_Mat4Identity;
    result.columns[0].x = 2.0f / (right - left);
    result.columns[1].y = 2.0f / (top - bottom);
    result.columns[2].z = -1.0f / (far_z - near_z);
    result.columns[3].x = -(right + left) / (right - left);
    result.columns[3].y = -(top + bottom) / (top - bottom);
    result.columns[3].z = -near_z / (far_z - near_z);
    return result;
}

//-----Generic Helpers--------------------------------------------------------------------------------------------------------------

// Unary & single-vector/quat operations
#define vec_length(v) _Generic((v), \
    vec2: vec2_length,              \
    vec3: vec3_length,              \
    vec4: vec4_length,              \
    quat: quat_length)(v)

#define vec_normalize(v) _Generic((v), \
    vec2: vec2_normalize,              \
    vec3: vec3_normalize,              \
    vec4: vec4_normalize,              \
    quat: quat_normalize)(v)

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
    vec4: vec4_dot,                 \
    quat: quat_dot)((a), (b))

#define vec_cross(a, b) _Generic((a), \
    vec2: vec2_cross,                 \
    vec3: vec3_cross,                 \
    vec4: vec4_cross)((a), (b))

#define vec_lerp(a, b, t) _Generic((a), \
    vec2: vec2_lerp,                    \
    vec3: vec3_lerp,                    \
    vec4: vec4_lerp,                    \
    quat: quat_slerp)((a), (b), (t))

// Matrix / Quaternion multiplication
#define math_mul(a, b) _Generic((a), \
    quat: quat_mul,                  \
    mat4: _Generic((b),              \
        mat4: mat4_mul,              \
        vec4: mat4_mul_vec4,         \
        default: mat4_mul))((a), (b))
