#include "Graphics/Camera.h"

constexpr float k_PanSpeed = 600.0f;   /* screen pixels per second */
constexpr float k_RotateSpeed = 90.0f; /* degrees per second */
constexpr float k_MoveSpeed = 5.0f;    /* world units per second */
constexpr float k_FastMultiplier = 4.0f;
constexpr float k_LookSpeed = 0.0025f; /* radians per mouse count */
constexpr float k_PitchLimit = 1.55f;  /* just short of straight up (89 degrees) */

__internal__ float key_axis(const input_t* input, key_code_t negative, key_code_t positive);

void camera_update_orthogonal(camera_orthogonal_t* camera, const input_t* input, float delta_time)
{
    if (camera == nullptr || input == nullptr)
        return;

    if (camera->zoom <= 0.0f)
        camera->zoom = 1.0f;

    /* Multiplying (not adding) makes each wheel notch feel the same at every zoom level. */
    camera->zoom = clampf(camera->zoom * powf(1.1f, input_mouse_wheel(input)), 0.05f, 50.0f);
    camera->rotation += key_axis(input, Key_Q, Key_E) * k_RotateSpeed * delta_time;

    const vec2 pan = vec2_normalize(vec2_make(
        clampf(key_axis(input, Key_A, Key_D) + key_axis(input, Key_Left, Key_Right), -1.0f, 1.0f),
        clampf(key_axis(input, Key_W, Key_S) + key_axis(input, Key_Up, Key_Down), -1.0f, 1.0f)));

    /* Undo the camera's rotation so "right" stays right on screen. */
    const float c = cosf(radians(camera->rotation));
    const float s = sinf(radians(camera->rotation));
    const float distance = k_PanSpeed * delta_time / camera->zoom;
    camera->target.x += (c * pan.x + s * pan.y) * distance;
    camera->target.y += (-s * pan.x + c * pan.y) * distance;
}

void camera_update_perspective(camera_perspective_t* camera, input_t* input, float delta_time)
{
    if (camera == nullptr || input == nullptr)
        return;

    const vec3 to_target = vec3_sub(camera->target, camera->position);
    float distance = vec3_length(to_target);
    vec3 forward = vec3_normalize(to_target);
    if (distance <= k_Epsilon)
    {
        forward = k_Vec3Forward;
        distance = 1.0f;
    }

    if (input_mouse_pressed(input, MouseButton_Right))
        input_set_mouse_captured(input, true);
    if (input_mouse_released(input, MouseButton_Right))
        input_set_mouse_captured(input, false);

    /* Mouse movement is already "per frame", so it is not scaled by delta_time. */
    if (input_mouse_down(input, MouseButton_Right))
    {
        const vec2 delta = input_mouse_delta(input);
        float yaw = atan2f(forward.x, -forward.z); /* 0 looks down -z, + turns right */
        float pitch = asinf(clampf(forward.y, -1.0f, 1.0f));

        yaw += delta.x * k_LookSpeed;
        pitch = clampf(pitch - delta.y * k_LookSpeed, -k_PitchLimit, k_PitchLimit);

        forward = vec3_make(cosf(pitch) * sinf(yaw), sinf(pitch), -cosf(pitch) * cosf(yaw));
    }

    vec3 right = vec3_normalize(vec3_cross(forward, k_Vec3Up));
    if (vec3_length(right) <= k_Epsilon) /* looking straight up or down */
        right = k_Vec3Right;

    vec3 move = vec3_scale(forward, key_axis(input, Key_S, Key_W));
    move = vec3_add(move, vec3_scale(right, key_axis(input, Key_A, Key_D)));
    move = vec3_add(move, vec3_scale(k_Vec3Up, key_axis(input, Key_LeftCtrl, Key_Space)));

    const float speed = k_MoveSpeed * (input_key_down(input, Key_LeftShift) ? k_FastMultiplier : 1.0f);
    move = vec3_scale(vec3_normalize(move), speed * delta_time);
    move = vec3_add(move, vec3_scale(forward, input_mouse_wheel(input) * 0.5f));

    camera->position = vec3_add(camera->position, move);
    camera->target = vec3_add(camera->position, vec3_scale(forward, distance));
}

mat4 camera_view_projection_orthogonal(const camera_orthogonal_t* camera, float width, float height)
{
    const float zoom = camera->zoom > 0.0f ? camera->zoom : 1.0f;

    /* Read bottom to top: move target to the origin, zoom, rotate, then place it at `offset`. */
    mat4 view = mat4_translate(k_Mat4Identity, vec3_make(camera->offset.x, camera->offset.y, 0.0f));
    view = mat4_rotate(view, radians(camera->rotation), vec3_make(0.0f, 0.0f, 1.0f));
    view = mat4_scale(view, vec3_make(zoom, zoom, 1.0f));
    view = mat4_translate(view, vec3_make(-camera->target.x, -camera->target.y, 0.0f));

    /* bottom = height, top = 0 gives the y-down screen coordinates. */
    const mat4 projection = mat4_ortho(0.0f, width, height, 0.0f, -1000.0f, 1000.0f);
    return mat4_mul(projection, view);
}

mat4 camera_view_projection_perspective(const camera_perspective_t* camera, float aspect)
{
    const float fov = camera->fov > 0.0f ? camera->fov : 60.0f;
    const float clip_near = camera->clip_near > 0.0f ? camera->clip_near : 0.1f;
    const float clip_far = camera->clip_far > clip_near ? camera->clip_far : 1000.0f;

    /* look_at breaks down when the view direction is parallel to 'up'. */
    const vec3 forward = vec3_normalize(vec3_sub(camera->target, camera->position));
    const vec3 up = fabsf(forward.y) > 0.999f ? k_Vec3Forward : k_Vec3Up;

    const mat4 view = mat4_look_at(camera->position, camera->target, up);
    const mat4 projection = mat4_perspective(radians(fov), aspect, clip_near, clip_far);
    return mat4_mul(projection, view);
}

__internal__ float
key_axis(const input_t* input, key_code_t negative, key_code_t positive)
{
    return (input_key_down(input, positive) ? 1.0f : 0.0f) - (input_key_down(input, negative) ? 1.0f : 0.0f);
}
