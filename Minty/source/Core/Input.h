#pragma once
#include "Core/Arena.h"
#include "Core/Math.h"
#include "Graphics/Window.h"

typedef struct input_i input_t;

/* Physical key positions, named after a US layout: Key_W is the same spot on AZERTY. */
typedef enum : u8
{
    Key_None = 0,
    Key_A,
    Key_B,
    Key_C,
    Key_D,
    Key_E,
    Key_F,
    Key_G,
    Key_H,
    Key_I,
    Key_J,
    Key_K,
    Key_L,
    Key_M,
    Key_N,
    Key_O,
    Key_P,
    Key_Q,
    Key_R,
    Key_S,
    Key_T,
    Key_U,
    Key_V,
    Key_W,
    Key_X,
    Key_Y,
    Key_Z,
    Key_0,
    Key_1,
    Key_2,
    Key_3,
    Key_4,
    Key_5,
    Key_6,
    Key_7,
    Key_8,
    Key_9,
    Key_F1,
    Key_F2,
    Key_F3,
    Key_F4,
    Key_F5,
    Key_F6,
    Key_F7,
    Key_F8,
    Key_F9,
    Key_F10,
    Key_F11,
    Key_F12,
    Key_Space,
    Key_Enter,
    Key_Escape,
    Key_Tab,
    Key_Backspace,
    Key_Delete,
    Key_Left,
    Key_Right,
    Key_Up,
    Key_Down,
    Key_LeftShift,
    Key_RightShift,
    Key_LeftCtrl,
    Key_RightCtrl,
    Key_LeftAlt,
    Key_RightAlt,
    Key_Count
} key_code_t; /* not 'key_t': POSIX already uses that name */

typedef enum : u8
{
    MouseButton_Left = 0,
    MouseButton_Middle,
    MouseButton_Right,
    MouseButton_Count
} mouse_button_t;

/* The app makes one of these and feeds it events; get it with app_get_input. */
[[nodiscard]] input_t* input_make(arena_t* arena, window_t* window);

/* down = held right now. pressed / released = it happened during this frame. */
[[nodiscard]] bool input_key_down(const input_t* input, key_code_t key);
[[nodiscard]] bool input_key_pressed(const input_t* input, key_code_t key);
[[nodiscard]] bool input_key_released(const input_t* input, key_code_t key);

[[nodiscard]] bool input_mouse_down(const input_t* input, mouse_button_t button);
[[nodiscard]] bool input_mouse_pressed(const input_t* input, mouse_button_t button);
[[nodiscard]] bool input_mouse_released(const input_t* input, mouse_button_t button);

[[nodiscard]] vec2 input_mouse_position(const input_t* input); /* window coordinates, origin top-left */
[[nodiscard]] vec2 input_mouse_delta(const input_t* input);    /* movement during this frame, +y is down */
[[nodiscard]] float input_mouse_wheel(const input_t* input);   /* this frame, + is away from the user */

/* Hides and locks the cursor; mouse_delta keeps working past the window edges. */
void input_set_mouse_captured(input_t* input, bool is_captured);
