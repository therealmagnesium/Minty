#pragma once
#include "Core/Input.h"
#include "Core/Math.h"

/*
 * 2D: world units are pixels at zoom 1, +x right, +y DOWN.
 * `target` is the world point being looked at, `offset` is where on screen (in pixels) it appears:
 * use half the window size to centre it. All zeroes gives plain screen coordinates.
 */
typedef struct
{
    vec2 offset;
    vec2 target;
    float rotation; /* degrees, + turns the view clockwise on screen */
    float zoom;     /* 0 is treated as 1 */
} camera_orthogonal_t;

/* 3D: right handed, +y up. Zero fov / clip values fall back to 60 degrees, 0.1 and 1000. */
typedef struct
{
    vec3 position;
    vec3 target;
    float fov; /* vertical, degrees */
    float clip_near;
    float clip_far;
} camera_perspective_t;

typedef camera_orthogonal_t camera2D_t;
typedef camera_perspective_t camera3D_t;

/*
 * Ready-made controls; skip these and move the struct yourself whenever you want something else.
 *   2D: WASD / arrows pan, wheel zooms, Q / E rotate.
 *   3D: hold right mouse to look, WASD move, E / Q up and down, left shift faster, wheel dollies.
 */
void camera_update_orthogonal(camera_orthogonal_t* camera, const input_t* input, float delta_time);
void camera_update_perspective(camera_perspective_t* camera, input_t* input, float delta_time);

/* projection * view, for SDL_GPU clip space. Size and aspect are those of the render target. */
[[nodiscard]] mat4 camera_view_projection_orthogonal(const camera_orthogonal_t* camera, float width, float height);
[[nodiscard]] mat4 camera_view_projection_perspective(const camera_perspective_t* camera, float aspect);
