#ifndef PLATFORM_PLATFORM_H
#define PLATFORM_PLATFORM_H

#include <SDL3/SDL.h>

#include "core/types.h"

#define WINDOW_WIDTH 1024
#define WINDOW_HEIGHT 768
#define WINDOW_ASPECT_RATIO ((f32)WINDOW_WIDTH / (f32)WINDOW_HEIGHT)

#define PLATFORM_KEY_BINDING_COUNT 31
#define PLATFORM_TEXT_CAPACITY 64
#define PLATFORM_MOUSE_BINDING_COUNT 3

typedef enum ButtonType
{
    BUTTON_TYPE_NONE,
    BUTTON_TYPE_A,
    BUTTON_TYPE_D,
    BUTTON_TYPE_E,
    BUTTON_TYPE_ESCAPE,
    BUTTON_TYPE_MOUSE_1,
    BUTTON_TYPE_MOUSE_2,
    BUTTON_TYPE_MOUSE_3,
    BUTTON_TYPE_S,
    BUTTON_TYPE_SPACE,
    BUTTON_TYPE_TAB,
    BUTTON_TYPE_F,
    BUTTON_TYPE_1,
    BUTTON_TYPE_2,
    BUTTON_TYPE_3,
    BUTTON_TYPE_4,
    BUTTON_TYPE_5,
    BUTTON_TYPE_Q,
    BUTTON_TYPE_W,
    BUTTON_TYPE_GRAVE,
    BUTTON_TYPE_RETURN,
    BUTTON_TYPE_CONTROL,
    BUTTON_TYPE_SHIFT,
    BUTTON_TYPE_Z,
    BUTTON_TYPE_Y,
    BUTTON_TYPE_I,
    BUTTON_TYPE_UP,
    BUTTON_TYPE_DOWN,
    BUTTON_TYPE_PAGE_UP,
    BUTTON_TYPE_PAGE_DOWN,
    BUTTON_TYPE_COUNT
} ButtonType;

typedef struct KeyBindingRecord
{
    SDL_Scancode scancode;
    ButtonType button;
} KeyBindingRecord;

typedef struct MouseBindingRecord
{
    u8 mouse_button;
    ButtonType button;
} MouseBindingRecord;

extern const KeyBindingRecord PLATFORM_KEY_BINDING_RECORD[PLATFORM_KEY_BINDING_COUNT];

extern const MouseBindingRecord PLATFORM_MOUSE_BINDING_RECORD[PLATFORM_MOUSE_BINDING_COUNT];

typedef struct Platform
{
    int active;
    f64 delta_time;
    f64 frame_time;
    f64 pointer_delta_x;
    f64 pointer_delta_y;
    f32 pointer_x;
    f32 pointer_y;
    int pointer_captured;
    s32 window_width;
    s32 window_height;
    f32 aspect_ratio;
    SDL_Window *window;
    const char *base_path;
    u64 time_previous_ns;
    int ignore_pointer_delta;
    u8 button_current[BUTTON_TYPE_COUNT];
    u8 button_previous[BUTTON_TYPE_COUNT];
    int is_text_input;
    char text[PLATFORM_TEXT_CAPACITY];
    s32 text_backspace_count;
    f32 wheel_delta;
    char *pref_path;
} Platform;

void platform_init(Platform *platform);

void platform_quit(Platform *platform);

void platform_begin_frame(Platform *platform);

void platform_set_pointer_captured(Platform *platform,
                                   int captured);

void platform_set_text_input(Platform *platform,
                             int is_on);

void platform_request_quit(Platform *platform);

void platform_get_framebuffer_size(const Platform *platform,
                                   s32 *width,
                                   s32 *height);

int platform_button_is_down(const Platform *platform,
                            ButtonType button);

int platform_button_is_pressed(const Platform *platform,
                               ButtonType button);

int platform_button_is_released(const Platform *platform,
                                ButtonType button);

int platform_resolve_path(const Platform *platform,
                          const char *relative_path,
                          char *path,
                          size_t path_capacity);

#endif
