// ============================================================================
// File:    src/platform/platform.c
// Layer:   platform
// Purpose: Implementation of the platform layer declared in
//          platform/platform.h.
// ============================================================================

#include "platform/platform.h"

#include <assert.h>
#include <string.h>

#include "app/constants.h"
#include "core/log.h"

// Which keyboard key drives which button. Rows are in no particular order; the table is scanned.
const KeyBindingRecord PLATFORM_KEY_BINDING_TABLE[PLATFORM_KEY_BINDING_COUNT] =
{
    { SDL_SCANCODE_A,      BUTTON_TYPE_A },
    { SDL_SCANCODE_D,      BUTTON_TYPE_D },
    { SDL_SCANCODE_E,      BUTTON_TYPE_E },
    { SDL_SCANCODE_ESCAPE, BUTTON_TYPE_ESCAPE },
    { SDL_SCANCODE_RETURN, BUTTON_TYPE_RETURN },
    { SDL_SCANCODE_KP_ENTER, BUTTON_TYPE_RETURN },
    { SDL_SCANCODE_F,      BUTTON_TYPE_F },
    { SDL_SCANCODE_GRAVE,  BUTTON_TYPE_GRAVE },
    { SDL_SCANCODE_1,      BUTTON_TYPE_1 },
    { SDL_SCANCODE_2,      BUTTON_TYPE_2 },
    { SDL_SCANCODE_3,      BUTTON_TYPE_3 },
    { SDL_SCANCODE_4,      BUTTON_TYPE_4 },
    { SDL_SCANCODE_5,      BUTTON_TYPE_5 },
    { SDL_SCANCODE_Q,      BUTTON_TYPE_Q },
    { SDL_SCANCODE_S,      BUTTON_TYPE_S },
    { SDL_SCANCODE_SPACE,  BUTTON_TYPE_SPACE },
    { SDL_SCANCODE_TAB,    BUTTON_TYPE_TAB },
    { SDL_SCANCODE_W,      BUTTON_TYPE_W },
    { SDL_SCANCODE_LCTRL,  BUTTON_TYPE_CONTROL },
    { SDL_SCANCODE_RCTRL,  BUTTON_TYPE_CONTROL },
    { SDL_SCANCODE_LGUI,   BUTTON_TYPE_CONTROL },
    { SDL_SCANCODE_RGUI,   BUTTON_TYPE_CONTROL },
    { SDL_SCANCODE_LSHIFT, BUTTON_TYPE_SHIFT },
    { SDL_SCANCODE_RSHIFT, BUTTON_TYPE_SHIFT },
    { SDL_SCANCODE_Z,      BUTTON_TYPE_Z },
    { SDL_SCANCODE_Y,      BUTTON_TYPE_Y }
};

// Which mouse button drives which button. Rows are in no particular order; the table is scanned.
const MouseBindingRecord PLATFORM_MOUSE_BINDING_TABLE[PLATFORM_MOUSE_BINDING_COUNT] =
{
    { SDL_BUTTON_LEFT,   BUTTON_TYPE_MOUSE_1 },
    { SDL_BUTTON_RIGHT,  BUTTON_TYPE_MOUSE_2 },
    { SDL_BUTTON_MIDDLE, BUTTON_TYPE_MOUSE_3 }
};

// Looks up the button a keyboard key drives. Returns the bound button, or BUTTON_TYPE_NONE for
// unbound keys.
static ButtonType
platform_button_from_scancode(const SDL_Scancode scancode)
{
    for (s32 row = 0; row < PLATFORM_KEY_BINDING_COUNT; ++row)
    {
        if (PLATFORM_KEY_BINDING_TABLE[row].scancode == scancode)
        {
// Which keyboard key drives which button. Rows are in no particular order; the table is scanned.
            return PLATFORM_KEY_BINDING_TABLE[row].button;
        }
    }

    return BUTTON_TYPE_NONE;
}

// Looks up the button a mouse button drives. Returns the bound button, or BUTTON_TYPE_NONE for
// unbound buttons.
static ButtonType
platform_button_from_mouse(const u8 mouse_button)
{
    for (s32 row = 0; row < PLATFORM_MOUSE_BINDING_COUNT; ++row)
    {
        if (PLATFORM_MOUSE_BINDING_TABLE[row].mouse_button == mouse_button)
        {
// Which mouse button drives which button. Rows are in no particular order; the table is scanned.
            return PLATFORM_MOUSE_BINDING_TABLE[row].button;
        }
    }

    return BUTTON_TYPE_NONE;
}

// Records the held state of a button for the current frame.
static void
platform_set_button(Platform *platform,
                    const ButtonType button,
                    const int is_down)
{
    if (button != BUTTON_TYPE_NONE)
    {
        platform->button_current[button] = is_down ? 1 : 0;
    }
}

// Refreshes the cached drawable size and aspect ratio from the window.
static void
platform_update_framebuffer_size(Platform *platform)
{
    int width = 0;
    int height = 0;

    if (SDL_GetWindowSizeInPixels(platform->window, &width, &height))
    {
        platform->window_width = width;
        platform->window_height = height;

        if (height > 0)
        {
            platform->aspect_ratio = (f32)width / (f32)height;
        }
    }
}

// Advances the frame clock.
static void
platform_update_time(Platform *platform)
{
    const u64 time_current_ns = SDL_GetTicksNS();

    platform->delta_time = (f64)(time_current_ns - platform->time_previous_ns) / 1000000000.0;
    platform->time_previous_ns = time_current_ns;
    platform->frame_time = (
        platform->delta_time < FRAME_TIME_MAX
            ? platform->delta_time
            : FRAME_TIME_MAX
    );
}

// Applies one SDL event to the platform state.
static void
platform_handle_event(Platform *platform,
                      const SDL_Event *event)
{
    switch (event->type)
    {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            platform->active = false;
            break;

        case SDL_EVENT_TEXT_INPUT:
            if (platform->is_text_input)
            {
                SDL_strlcat(platform->text, event->text.text, PLATFORM_TEXT_CAPACITY);
            }
            break;

        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            // Typed text deletes on every repeat of a held Backspace.
            if (
                platform->is_text_input &&
                event->key.down &&
                event->key.scancode == SDL_SCANCODE_BACKSPACE
            )
            {
                ++platform->text_backspace_count;
            }

            if (!event->key.repeat)
            {
                platform_set_button(
                    platform,
                    platform_button_from_scancode(event->key.scancode),
                    event->key.down
                );
            }
            break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            platform_set_button(
                platform,
                platform_button_from_mouse(event->button.button),
                event->button.down
            );
            break;

        case SDL_EVENT_MOUSE_MOTION:
            if (!platform->ignore_pointer_delta)
            {
                platform->pointer_delta_x += event->motion.xrel;
                platform->pointer_delta_y += event->motion.yrel;
            }
            break;

        case SDL_EVENT_MOUSE_WHEEL:
            platform->wheel_delta += (
                event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED
                    ? -event->wheel.y
                    : event->wheel.y
            );
            break;

        case SDL_EVENT_WINDOW_FOCUS_LOST:
            memset(platform->button_current, 0, sizeof(platform->button_current));
            platform->ignore_pointer_delta = true;
            break;

        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            platform->ignore_pointer_delta = true;
            break;

        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_RESIZED:
            platform_update_framebuffer_size(platform);
            break;

        default:
            break;
    }
}

// Starts SDL, opens the window, captures the mouse, finds the player's own directory and starts the
// frame clock.
void
platform_init(Platform *platform)
{
    memset(platform, 0, sizeof(*platform));

    platform->active = true;
    platform->window_width = WINDOW_WIDTH;
    platform->window_height = WINDOW_HEIGHT;
    platform->aspect_ratio = WINDOW_ASPECT_RATIO;
    platform->ignore_pointer_delta = true;
    platform->base_path = "";

    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        LOG_ERROR("SDL initialization failed: %s", SDL_GetError());
        assert(0 && "SDL_Init failed");
    }

    platform->window = SDL_CreateWindow(
        "Last Ditch",
        WINDOW_WIDTH,
        WINDOW_HEIGHT,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY
    );

    assert(platform->window != NULL && "SDL_CreateWindow failed");

    platform_set_pointer_captured(platform, true);

    platform->base_path = SDL_GetBasePath();

    if (platform->base_path == NULL)
    {
        LOG_ERROR("SDL base path retrieval failed: %s", SDL_GetError());

        // Fall back to paths relative to the working directory.
        platform->base_path = "";
    }

    platform->pref_path = SDL_GetPrefPath("lastditch", "lastditch");

    if (platform->pref_path == NULL)
    {
        LOG_ERROR("SDL pref path retrieval failed: %s", SDL_GetError());
    }

    platform_update_framebuffer_size(platform);

    platform->active = true;
    platform->time_previous_ns = SDL_GetTicksNS();
}

// Closes the window and shuts SDL down.
void
platform_quit(Platform *platform)
{
    if (platform->window != NULL)
    {
        SDL_DestroyWindow(platform->window);
        platform->window = NULL;
    }

    SDL_free(platform->pref_path);
    platform->pref_path = NULL;

    SDL_Quit();
}

// Starts a frame: advances the clock, moves the current button state to the previous column and
// processes every pending window and input event.
void
platform_begin_frame(Platform *platform)
{
    platform_update_time(platform);

    memcpy(platform->button_previous, platform->button_current, sizeof(platform->button_previous));

    platform->pointer_delta_x = 0.0;
    platform->pointer_delta_y = 0.0;
    platform->text[0] = '\0';
    platform->text_backspace_count = 0;
    platform->wheel_delta = 0.0f;

    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        platform_handle_event(platform, &event);
    }

    {
        const f32 density = SDL_GetWindowPixelDensity(platform->window);
        f32 window_x = 0.0f;
        f32 window_y = 0.0f;

        SDL_GetMouseState(&window_x, &window_y);

        platform->pointer_x = window_x * density;
        platform->pointer_y = window_y * density;
    }

    if (platform->ignore_pointer_delta)
    {
        platform->pointer_delta_x = 0.0;
        platform->pointer_delta_y = 0.0;
        platform->ignore_pointer_delta = false;
    }
}

// Hands the mouse to the camera, hiding the cursor, or frees it so that it points at things on the
// screen. Does nothing when the state does not change. The next frame's pointer motion is
// discarded, so the camera does not jump.
void
platform_set_pointer_captured(Platform *platform,
                              const int captured)
{
    if ((captured != 0) == (platform->pointer_captured != 0))
    {
        return;
    }

    if (!SDL_SetWindowRelativeMouseMode(platform->window, captured != 0))
    {
        LOG_ERROR("SDL relative mouse mode failed: %s", SDL_GetError());
    }

    platform->pointer_captured = captured;
    platform->ignore_pointer_delta = true;
}

// Starts or stops taking typed text. While it is taken, each frame's text and backspaces are kept
// in platform.text and platform.text_backspace_count. Does nothing when the state does not change.
void
platform_set_text_input(Platform *platform,
                        const int is_on)
{
    if ((is_on != 0) == (platform->is_text_input != 0))
    {
        return;
    }

    if (is_on)
    {
        SDL_StartTextInput(platform->window);
    }
    else
    {
        SDL_StopTextInput(platform->window);
    }

    platform->is_text_input = is_on != 0;
}

// Asks the application to stop after the current frame.
void
platform_request_quit(Platform *platform)
{
    platform->active = false;
}

// Queries the size of the window's drawable surface.
void
platform_get_framebuffer_size(const Platform *platform,
                              s32 *width,
                              s32 *height)
{
    int pixel_width = 0;
    int pixel_height = 0;

    SDL_GetWindowSizeInPixels(platform->window, &pixel_width, &pixel_height);

    *width = pixel_width;
    *height = pixel_height;
}

// Tests whether a button is held this frame. Returns true while the button is held.
int
platform_button_is_down(const Platform *platform,
                        const ButtonType button)
{
    return platform->button_current[button] != 0;
}

// Tests whether a button went down this frame. Returns true on the first frame the button is held.
int
platform_button_is_pressed(const Platform *platform,
                           const ButtonType button)
{
    return platform->button_current[button] != 0 && platform->button_previous[button] == 0;
}

// Tests whether a button went up this frame. Returns true on the first frame the button is no
// longer held.
int
platform_button_is_released(const Platform *platform,
                            const ButtonType button)
{
    return platform->button_current[button] == 0 && platform->button_previous[button] != 0;
}

// Turns a path relative to the application directory (where the assets are installed next to the
// executable) into a path that can be opened regardless of the working directory. Returns true on
// success; false when the buffer is too small, in which case path holds an empty string.
int
platform_resolve_path(const Platform *platform,
                      const char *relative_path,
                      char *path,
                      const size_t path_capacity)
{
    const char *base_path = platform->base_path != NULL ? platform->base_path : "";
    const size_t length = strlen(base_path) + strlen(relative_path);

    if (path_capacity == 0)
    {
        return false;
    }

    if (length >= path_capacity)
    {
        path[0] = '\0';

        return false;
    }

    strcpy(path, base_path);
    strcat(path, relative_path);

    return true;
}
