// ============================================================================
// File:    src/platform/platform.h
// Layer:   platform
// Purpose: The boundary to the operating system, through SDL: the window,
//          the frame clock, the input devices and the location of the
//          application's files.
// ============================================================================

#ifndef PLATFORM_PLATFORM_H
#define PLATFORM_PLATFORM_H

#include <SDL3/SDL.h>

#include "core/types.h"

// Size of the window when the application starts.
// Initial window width, in window coordinates.
#define WINDOW_WIDTH 1024
// Initial window height, in window coordinates.
#define WINDOW_HEIGHT 768
// Initial width divided by height.
#define WINDOW_ASPECT_RATIO ((f32)WINDOW_WIDTH / (f32)WINDOW_HEIGHT)

// Fixed sizes of the platform's reference tables.
// Rows of PLATFORM_KEY_BINDING_TABLE.
#define PLATFORM_KEY_BINDING_COUNT 26
// Longest text typed in one frame, with terminator.
#define PLATFORM_TEXT_CAPACITY 64
// Rows of PLATFORM_MOUSE_BINDING_TABLE.
#define PLATFORM_MOUSE_BINDING_COUNT 3

// Key of the button state columns in Platform. A button is a logical input; the binding tables map
// physical keys and mouse buttons to it.
typedef enum ButtonType
{
    // No button; physical inputs without a binding map here.
    BUTTON_TYPE_NONE,
    // Strafe left.
    BUTTON_TYPE_A,
    // Strafe right.
    BUTTON_TYPE_D,
    // Climb up a ladder; fly up with the free camera.
    BUTTON_TYPE_E,
    // Stop typing while text is being typed.
    BUTTON_TYPE_ESCAPE,
    // Left mouse button.
    BUTTON_TYPE_MOUSE_1,
    // Right mouse button.
    BUTTON_TYPE_MOUSE_2,
    // Middle mouse button.
    BUTTON_TYPE_MOUSE_3,
    // Move backward.
    BUTTON_TYPE_S,
    // Jump.
    BUTTON_TYPE_SPACE,
    // Open or close the primary menu.
    BUTTON_TYPE_TAB,
    // Interact with what the judge is looking at.
    BUTTON_TYPE_F,
    // First page of the primary menu.
    BUTTON_TYPE_1,
    // Second page of the primary menu.
    BUTTON_TYPE_2,
    // Third page of the primary menu.
    BUTTON_TYPE_3,
    // Fourth page of the primary menu.
    BUTTON_TYPE_4,
    // Fifth page of the primary menu.
    BUTTON_TYPE_5,
    // Climb down a ladder; fly down with the free camera.
    BUTTON_TYPE_Q,
    // Move forward.
    BUTTON_TYPE_W,
    // Debug only: enter or leave debug mode.
    BUTTON_TYPE_GRAVE,
    // Start typing a debug command, or run the one typed. Both Enter keys.
    BUTTON_TYPE_RETURN,
    // Either Control key, or either Command key: held with Z or Y to undo or redo.
    BUTTON_TYPE_CONTROL,
    // Either Shift key: held with Control and Z to redo.
    BUTTON_TYPE_SHIFT,
    // Undo, with BUTTON_TYPE_CONTROL; redo, with BUTTON_TYPE_SHIFT as well.
    BUTTON_TYPE_Z,
    // Redo, with BUTTON_TYPE_CONTROL.
    BUTTON_TYPE_Y,
    // Number of buttons.
    BUTTON_TYPE_COUNT
} ButtonType;

// Row type of PLATFORM_KEY_BINDING_TABLE.
typedef struct KeyBindingRecord
{
    // Physical key, by keyboard position.
    SDL_Scancode scancode;
    // Button the key drives.
    ButtonType button;
} KeyBindingRecord;

// Row type of PLATFORM_MOUSE_BINDING_TABLE.
typedef struct MouseBindingRecord
{
    // SDL mouse button number.
    u8 mouse_button;
    // Button the mouse button drives.
    ButtonType button;
} MouseBindingRecord;

extern const KeyBindingRecord PLATFORM_KEY_BINDING_TABLE[PLATFORM_KEY_BINDING_COUNT];

extern const MouseBindingRecord PLATFORM_MOUSE_BINDING_TABLE[PLATFORM_MOUSE_BINDING_COUNT];

// Everything the application knows about its window, clock and input devices. The button columns
// form a small table keyed by ButtonType with one column for this frame and one for the last.
typedef struct Platform
{
    // False once the user has asked to quit.
    int active;

    // Real time since the previous frame, in seconds.
    f64 delta_time;

    // delta_time limited to FRAME_TIME_MAX; what the simulation consumes.
    f64 frame_time;

    // Horizontal pointer motion accumulated this frame.
    f64 pointer_delta_x;

    // Vertical pointer motion accumulated this frame.
    f64 pointer_delta_y;

    // Pointer position from the drawable's left edge, in pixels.
    f32 pointer_x;

    // Pointer position from the drawable's top edge, in pixels.
    f32 pointer_y;

    // True while the mouse turns the camera and the cursor is hidden.
    int pointer_captured;

    // Drawable width, in pixels.
    s32 window_width;

    // Drawable height, in pixels.
    s32 window_height;

    // Drawable width divided by height.
    f32 aspect_ratio;

    // The application window; NULL before platform_init.
    SDL_Window *window;

    // Directory of the executable, ending with a separator; owned by SDL.
    const char *base_path;

    // Clock reading at the previous frame, in nanoseconds.
    u64 time_previous_ns;

    // True to discard this frame's pointer motion (after a focus change).
    int ignore_pointer_delta;

    // Non-zero while the button is held, this frame; keyed by ButtonType.
    u8 button_current[BUTTON_TYPE_COUNT];

    // The same state as of the previous frame; keyed by ButtonType.
    u8 button_previous[BUTTON_TYPE_COUNT];

    // Non-zero while the window takes typed text, set by platform_set_text_input.
    int is_text_input;

    // Text typed this frame while is_text_input is set, null-terminated UTF-8.
    char text[PLATFORM_TEXT_CAPACITY];

    // Times Backspace went down this frame while is_text_input is set, counting
    // the repeats of a held key.
    s32 text_backspace_count;

    // Mouse wheel motion this frame, away from the user positive.
    f32 wheel_delta;

    // The player's own directory, where what they make is kept between games,
    // ending with a separator; owned by SDL. NULL when there is none.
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
