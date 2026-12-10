#include "Core/Input.h"
#include "Core/Log.h"
#include "Graphics/Internal.h"

typedef struct
{
    bool down;
    bool pressed;
    bool released;
} button_state_t;

struct input_i
{
    SDL_Window* handle_window;
    button_state_t keys[Key_Count];
    button_state_t buttons[MouseButton_Count];
    vec2 mouse_position;
    vec2 mouse_delta;
    float mouse_wheel;
};

__internal__ const SDL_Scancode k_Scancodes[Key_Count] = {
    [Key_A] = SDL_SCANCODE_A,
    [Key_B] = SDL_SCANCODE_B,
    [Key_C] = SDL_SCANCODE_C,
    [Key_D] = SDL_SCANCODE_D,
    [Key_E] = SDL_SCANCODE_E,
    [Key_F] = SDL_SCANCODE_F,
    [Key_G] = SDL_SCANCODE_G,
    [Key_H] = SDL_SCANCODE_H,
    [Key_I] = SDL_SCANCODE_I,
    [Key_J] = SDL_SCANCODE_J,
    [Key_K] = SDL_SCANCODE_K,
    [Key_L] = SDL_SCANCODE_L,
    [Key_M] = SDL_SCANCODE_M,
    [Key_N] = SDL_SCANCODE_N,
    [Key_O] = SDL_SCANCODE_O,
    [Key_P] = SDL_SCANCODE_P,
    [Key_Q] = SDL_SCANCODE_Q,
    [Key_R] = SDL_SCANCODE_R,
    [Key_S] = SDL_SCANCODE_S,
    [Key_T] = SDL_SCANCODE_T,
    [Key_U] = SDL_SCANCODE_U,
    [Key_V] = SDL_SCANCODE_V,
    [Key_W] = SDL_SCANCODE_W,
    [Key_X] = SDL_SCANCODE_X,
    [Key_Y] = SDL_SCANCODE_Y,
    [Key_Z] = SDL_SCANCODE_Z,
    [Key_0] = SDL_SCANCODE_0,
    [Key_1] = SDL_SCANCODE_1,
    [Key_2] = SDL_SCANCODE_2,
    [Key_3] = SDL_SCANCODE_3,
    [Key_4] = SDL_SCANCODE_4,
    [Key_5] = SDL_SCANCODE_5,
    [Key_6] = SDL_SCANCODE_6,
    [Key_7] = SDL_SCANCODE_7,
    [Key_8] = SDL_SCANCODE_8,
    [Key_9] = SDL_SCANCODE_9,
    [Key_F1] = SDL_SCANCODE_F1,
    [Key_F2] = SDL_SCANCODE_F2,
    [Key_F3] = SDL_SCANCODE_F3,
    [Key_F4] = SDL_SCANCODE_F4,
    [Key_F5] = SDL_SCANCODE_F5,
    [Key_F6] = SDL_SCANCODE_F6,
    [Key_F7] = SDL_SCANCODE_F7,
    [Key_F8] = SDL_SCANCODE_F8,
    [Key_F9] = SDL_SCANCODE_F9,
    [Key_F10] = SDL_SCANCODE_F10,
    [Key_F11] = SDL_SCANCODE_F11,
    [Key_F12] = SDL_SCANCODE_F12,
    [Key_Space] = SDL_SCANCODE_SPACE,
    [Key_Enter] = SDL_SCANCODE_RETURN,
    [Key_Escape] = SDL_SCANCODE_ESCAPE,
    [Key_Tab] = SDL_SCANCODE_TAB,
    [Key_Backspace] = SDL_SCANCODE_BACKSPACE,
    [Key_Delete] = SDL_SCANCODE_DELETE,
    [Key_Left] = SDL_SCANCODE_LEFT,
    [Key_Right] = SDL_SCANCODE_RIGHT,
    [Key_Up] = SDL_SCANCODE_UP,
    [Key_Down] = SDL_SCANCODE_DOWN,
    [Key_LeftShift] = SDL_SCANCODE_LSHIFT,
    [Key_RightShift] = SDL_SCANCODE_RSHIFT,
    [Key_LeftCtrl] = SDL_SCANCODE_LCTRL,
    [Key_RightCtrl] = SDL_SCANCODE_RCTRL,
    [Key_LeftAlt] = SDL_SCANCODE_LALT,
    [Key_RightAlt] = SDL_SCANCODE_RALT,
};

__internal__ void button_set(button_state_t* button, bool is_down);
__internal__ key_code_t key_from_scancode(SDL_Scancode scancode);
__internal__ int button_from_sdl(u8 button);

input_t* input_make(arena_t* arena, window_t* window)
{
    if (arena == nullptr || window == nullptr)
        return nullptr;

    input_t* const input = array_push(arena, input_t, 1);
    if (input == nullptr)
    {
        log_error("Failed to allocate memory for 'input_t' from the app's arena!");
        return nullptr;
    }

    input->handle_window = window->handle;
    return input;
}

void input_begin_frame(input_t* input)
{
    for (u32 i = 0; i < Key_Count; i++)
        input->keys[i].pressed = input->keys[i].released = false;
    for (u32 i = 0; i < MouseButton_Count; i++)
        input->buttons[i].pressed = input->buttons[i].released = false;

    input->mouse_delta = k_Vec2Zero;
    input->mouse_wheel = 0.0f;
}

void input_process_event(input_t* input, const SDL_Event* event)
{
    switch (event->type)
    {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
        {
            const key_code_t key = key_from_scancode(event->key.scancode);
            if (key != Key_None && !event->key.repeat)
                button_set(&input->keys[key], event->key.down);
            break;
        }

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
        {
            const int button = button_from_sdl(event->button.button);
            if (button >= 0)
                button_set(&input->buttons[button], event->button.down);
            break;
        }

        case SDL_EVENT_MOUSE_MOTION:
            input->mouse_position = vec2_make(event->motion.x, event->motion.y);
            input->mouse_delta = vec2_add(input->mouse_delta, vec2_make(event->motion.xrel, event->motion.yrel));
            break;

        case SDL_EVENT_MOUSE_WHEEL:
            input->mouse_wheel += event->wheel.y;
            break;

        case SDL_EVENT_WINDOW_FOCUS_LOST: /* never leave something stuck down */
            for (u32 i = 0; i < Key_Count; i++)
                button_set(&input->keys[i], false);
            for (u32 i = 0; i < MouseButton_Count; i++)
                button_set(&input->buttons[i], false);
            break;

        default:
            break;
    }
}

bool input_key_down(const input_t* input, key_code_t key) { return key < Key_Count && input->keys[key].down; }
bool input_key_pressed(const input_t* input, key_code_t key) { return key < Key_Count && input->keys[key].pressed; }
bool input_key_released(const input_t* input, key_code_t key) { return key < Key_Count && input->keys[key].released; }

bool input_mouse_down(const input_t* input, mouse_button_t button) { return button < MouseButton_Count && input->buttons[button].down; }
bool input_mouse_pressed(const input_t* input, mouse_button_t button) { return button < MouseButton_Count && input->buttons[button].pressed; }
bool input_mouse_released(const input_t* input, mouse_button_t button) { return button < MouseButton_Count && input->buttons[button].released; }

vec2 input_mouse_position(const input_t* input) { return input->mouse_position; }
vec2 input_mouse_delta(const input_t* input) { return input->mouse_delta; }
float input_mouse_wheel(const input_t* input) { return input->mouse_wheel; }

void input_set_mouse_captured(input_t* input, bool is_captured)
{
    if (!SDL_SetWindowRelativeMouseMode(input->handle_window, is_captured))
        log_warn("'SDL_SetWindowRelativeMouseMode' failed: '%s'", SDL_GetError());
}

__internal__ void
button_set(button_state_t* button, bool is_down)
{
    /* pressed/released are only ever set here, so a tap shorter than one frame is not lost. */
    if (is_down && !button->down)
        button->pressed = true;
    if (!is_down && button->down)
        button->released = true;
    button->down = is_down;
}

__internal__ key_code_t
key_from_scancode(SDL_Scancode scancode)
{
    for (u32 i = Key_None + 1; i < Key_Count; i++)
        if (k_Scancodes[i] == scancode)
            return (key_code_t)i;
    return Key_None;
}

__internal__ int
button_from_sdl(u8 button)
{
    switch (button)
    {
        case SDL_BUTTON_LEFT: return MouseButton_Left;
        case SDL_BUTTON_MIDDLE: return MouseButton_Middle;
        case SDL_BUTTON_RIGHT: return MouseButton_Right;
        default: return -1;
    }
}
