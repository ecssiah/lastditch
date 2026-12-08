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

// ----------------------------------------------------------------------------
// Constants: window defaults
// Purpose:   Size of the window when the application starts.
// ----------------------------------------------------------------------------
#define WINDOW_WIDTH 1024                                               // Initial window width, in window coordinates.
#define WINDOW_HEIGHT 768                                               // Initial window height, in window coordinates.
#define WINDOW_ASPECT_RATIO ((f32)WINDOW_WIDTH / (f32)WINDOW_HEIGHT)    // Initial width divided by height.

// ----------------------------------------------------------------------------
// Constants: platform limits
// Purpose:   Fixed sizes of the platform's reference tables.
// ----------------------------------------------------------------------------
// Rows of PLATFORM_KEY_BINDING_TABLE.
#define PLATFORM_KEY_BINDING_COUNT 14
#define PLATFORM_MOUSE_BINDING_COUNT 3      // Rows of PLATFORM_MOUSE_BINDING_TABLE.

// ----------------------------------------------------------------------------
// Enum:    ButtonType
// Purpose: Key of the button state columns in Platform. A button is a
//          logical input; the binding tables map physical keys and mouse
//          buttons to it.
// ----------------------------------------------------------------------------
typedef enum ButtonType
{
    BUTTON_TYPE_NONE,               // No button; physical inputs without a binding map here.
    BUTTON_TYPE_A,                  // Strafe left.
    BUTTON_TYPE_D,                  // Strafe right.
    BUTTON_TYPE_E,                  // Fly up (free camera).
    BUTTON_TYPE_ESCAPE,             // Quit.
    BUTTON_TYPE_MOUSE_1,            // Left mouse button.
    BUTTON_TYPE_MOUSE_2,            // Right mouse button.
    BUTTON_TYPE_MOUSE_3,            // Middle mouse button.
    BUTTON_TYPE_S,                  // Move backward.
    BUTTON_TYPE_SPACE,              // Jump.
    BUTTON_TYPE_TAB,                // Open or close the primary menu.
    BUTTON_TYPE_F,                  // Toggle between the judge and the free camera.
    BUTTON_TYPE_1,                  // First page of the primary menu.
    BUTTON_TYPE_2,                  // Second page of the primary menu.
    BUTTON_TYPE_3,                  // Third page of the primary menu.
    BUTTON_TYPE_Q,                  // Fly down (free camera).
    BUTTON_TYPE_W,                  // Move forward.
    // Show or hide the debug text and lines.
    BUTTON_TYPE_GRAVE,
    BUTTON_TYPE_COUNT               // Number of buttons.
} ButtonType;

// ----------------------------------------------------------------------------
// Record:  KeyBindingRecord
// Purpose: Row type of PLATFORM_KEY_BINDING_TABLE.
// ----------------------------------------------------------------------------
typedef struct KeyBindingRecord
{
    SDL_Scancode scancode;          // Physical key, by keyboard position.
    ButtonType button;              // Button the key drives.
} KeyBindingRecord;

// ----------------------------------------------------------------------------
// Record:  MouseBindingRecord
// Purpose: Row type of PLATFORM_MOUSE_BINDING_TABLE.
// ----------------------------------------------------------------------------
typedef struct MouseBindingRecord
{
    u8 mouse_button;                // SDL mouse button number.
    ButtonType button;              // Button the mouse button drives.
} MouseBindingRecord;

// ----------------------------------------------------------------------------
// Reference: PLATFORM_KEY_BINDING_TABLE
// Purpose:   Which keyboard key drives which button.
// Key:       scancode
// Order:     none; the table is scanned
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const KeyBindingRecord PLATFORM_KEY_BINDING_TABLE[PLATFORM_KEY_BINDING_COUNT];

// ----------------------------------------------------------------------------
// Reference: PLATFORM_MOUSE_BINDING_TABLE
// Purpose:   Which mouse button drives which button.
// Key:       mouse_button
// Order:     none; the table is scanned
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const MouseBindingRecord PLATFORM_MOUSE_BINDING_TABLE[PLATFORM_MOUSE_BINDING_COUNT];

// ----------------------------------------------------------------------------
// State:   Platform
// Purpose: Everything the application knows about its window, clock and
//          input devices. The button columns form a small table keyed by
//          ButtonType with one column for this frame and one for the last.
// ----------------------------------------------------------------------------
typedef struct Platform
{
    int active;                                 // False once the user has asked to quit.
    f64 delta_time;                             // Real time since the previous frame, in seconds.
    f64 frame_time;                             // delta_time limited to FRAME_TIME_MAX; what the simulation consumes.
    f64 pointer_delta_x;                        // Horizontal pointer motion accumulated this frame.
    f64 pointer_delta_y;                        // Vertical pointer motion accumulated this frame.
    f32 pointer_x;                              // Pointer position from the drawable's left edge, in pixels.
    f32 pointer_y;                              // Pointer position from the drawable's top edge, in pixels.
    int pointer_captured;                       // True while the mouse turns the camera and the cursor is hidden.
    s32 window_width;                           // Drawable width, in pixels.
    s32 window_height;                          // Drawable height, in pixels.
    f32 aspect_ratio;                           // Drawable width divided by height.
    SDL_Window *window;                         // The application window; NULL before platform_init.
    const char *base_path;                      // Directory of the executable, ending with a separator; owned by SDL.
    u64 time_previous_ns;                       // Clock reading at the previous frame, in nanoseconds.
    int ignore_pointer_delta;                   // True to discard this frame's pointer motion (after a focus change).
    u8 button_current[BUTTON_TYPE_COUNT];       // Non-zero while the button is held, this frame; keyed by ButtonType.
    u8 button_previous[BUTTON_TYPE_COUNT];      // The same state as of the previous frame; keyed by ButtonType.
} Platform;

// ----------------------------------------------------------------------------
// Function: platform_init
// Purpose:  Starts SDL, opens the window, captures the mouse and starts the
//           frame clock.
// Params:   platform - platform state to initialise
// Returns:  nothing
// Reads:    nothing
// Writes:   platform
// ----------------------------------------------------------------------------
void platform_init(Platform *platform);

// ----------------------------------------------------------------------------
// Function: platform_quit
// Purpose:  Closes the window and shuts SDL down.
// Params:   platform - platform state
// Returns:  nothing
// Reads:    platform.window
// Writes:   platform.window
// ----------------------------------------------------------------------------
void platform_quit(Platform *platform);

// ----------------------------------------------------------------------------
// Function: platform_begin_frame
// Purpose:  Starts a frame: advances the clock, moves the current button
//           state to the previous column and processes every pending
//           window and input event.
// Params:   platform - platform state
// Returns:  nothing
// Reads:    the SDL event queue, the SDL clock, the binding tables
// Writes:   platform
// ----------------------------------------------------------------------------
void platform_begin_frame(Platform *platform);

// ----------------------------------------------------------------------------
// Function: platform_set_pointer_captured
// Purpose:  Hands the mouse to the camera, hiding the cursor, or frees it so
//           that it points at things on the screen.
// Params:   platform - platform state
//           captured - true to capture the mouse, false to free it
// Returns:  nothing
// Reads:    platform.pointer_captured, platform.window
// Writes:   platform.pointer_captured, platform.ignore_pointer_delta; the
//           window's mouse mode
// Notes:    Does nothing when the state does not change. The next frame's
//           pointer motion is discarded, so the camera does not jump.
// ----------------------------------------------------------------------------
void platform_set_pointer_captured(Platform *platform,
                                   int captured);

// ----------------------------------------------------------------------------
// Function: platform_request_quit
// Purpose:  Asks the application to stop after the current frame.
// Params:   platform - platform state
// Returns:  nothing
// Reads:    nothing
// Writes:   platform.active
// ----------------------------------------------------------------------------
void platform_request_quit(Platform *platform);

// ----------------------------------------------------------------------------
// Function: platform_get_framebuffer_size
// Purpose:  Queries the size of the window's drawable surface.
// Params:   platform - platform state
//           width    - receives the width in pixels
//           height   - receives the height in pixels
// Returns:  nothing
// Reads:    platform.window
// Writes:   width, height
// ----------------------------------------------------------------------------
void platform_get_framebuffer_size(const Platform *platform,
                                   s32 *width,
                                   s32 *height);

// ----------------------------------------------------------------------------
// Function: platform_button_is_down
// Purpose:  Tests whether a button is held this frame.
// Params:   platform - platform state
//           button   - button to test
// Returns:  true while the button is held.
// Reads:    platform.button_current
// Writes:   nothing
// ----------------------------------------------------------------------------
int platform_button_is_down(const Platform *platform,
                            ButtonType button);

// ----------------------------------------------------------------------------
// Function: platform_button_is_pressed
// Purpose:  Tests whether a button went down this frame.
// Params:   platform - platform state
//           button   - button to test
// Returns:  true on the first frame the button is held.
// Reads:    platform.button_current, platform.button_previous
// Writes:   nothing
// ----------------------------------------------------------------------------
int platform_button_is_pressed(const Platform *platform,
                               ButtonType button);

// ----------------------------------------------------------------------------
// Function: platform_button_is_released
// Purpose:  Tests whether a button went up this frame.
// Params:   platform - platform state
//           button   - button to test
// Returns:  true on the first frame the button is no longer held.
// Reads:    platform.button_current, platform.button_previous
// Writes:   nothing
// ----------------------------------------------------------------------------
int platform_button_is_released(const Platform *platform,
                                ButtonType button);

// ----------------------------------------------------------------------------
// Function: platform_resolve_path
// Purpose:  Turns a path relative to the application directory (where the
//           assets are installed next to the executable) into a path that
//           can be opened regardless of the working directory.
// Params:   platform      - platform state
//           relative_path - path relative to the application directory
//           path          - receives the resolved path
//           path_capacity - size of the path buffer in bytes
// Returns:  true on success; false when the buffer is too small, in which
//           case path holds an empty string.
// Reads:    platform.base_path
// Writes:   path
// ----------------------------------------------------------------------------
int platform_resolve_path(const Platform *platform,
                          const char *relative_path,
                          char *path,
                          size_t path_capacity);

#endif
