// ============================================================================
// File:    tools/tool.c
// Layer:   tool
// Purpose: Implementation of the shared tool functions declared in tools/tool.h.
// ============================================================================

#include "tool.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

// Reports an error and stops the tool with a failing status.
void
tool_fail(const char *format,
          ...)
{
    va_list arguments;

    va_start(arguments, format);
    fputs("lastditch_assets: ", stderr);
    vfprintf(stderr, format, arguments);
    fputc('\n', stderr);
    va_end(arguments);

    exit(EXIT_FAILURE);
}

// Rounds to the nearest whole number, a half to the even one.
s32
tool_round(const f64 value)
{
    const f64 lower = SDL_floor(value);
    const f64 fraction = value - lower;
    s32 whole = (s32)lower;

    // A half goes to the even neighbor, so that colors come out the same on every
    // platform and as the checked-in textures have them.
    if (fraction > 0.5 || (fraction == 0.5 && whole % 2 != 0))
    {
        whole += 1;
    }

    return whole;
}

// Gives one channel of a painted texel: a value rounded, the wobble added and the sum held to 0 to
// 255.
u8
tool_channel(const f64 value,
             const s32 wobble)
{
    const s32 channel = tool_round(value) + wobble;

    return (u8)(channel < 0 ? 0 : channel > 255 ? 255 : channel);
}

// Gives the small, repeatable wobble in a texel's brightness that the generated textures share: the
// same for the same place and seed. Returns a wobble from -4 to 4.
s32
tool_noise(const s32 x,
           const s32 y,
           const u32 seed)
{
    u32 value = (u32)x * 374761393u + (u32)y * 668265263u + seed * 2246822519u;

    value = (value ^ (value >> 13)) * 1274126177u;

    return (s32)((value >> 16) % 9u) - 4;
}

// Formats a path into a buffer of TOOL_PATH_CAPACITY, stopping the tool if it does not fit.
void
tool_make_path(char path[TOOL_PATH_CAPACITY],
               const char *format,
               ...)
{
    va_list arguments;

    va_start(arguments, format);

    const int length = vsnprintf(path, TOOL_PATH_CAPACITY, format, arguments);

    va_end(arguments);

    if (length < 0 || length >= TOOL_PATH_CAPACITY)
    {
        tool_fail("path too long: %s", path);
    }
}

// Makes the directory a file goes in, and any above it, if missing.
void
tool_make_parent_directory(const char *path)
{
    char directory[TOOL_PATH_CAPACITY];

    tool_make_path(directory, "%s", path);

    char *slash = strrchr(directory, '/');

    if (slash == NULL || slash == directory)
    {
        return;
    }

    *slash = '\0';

    if (!SDL_CreateDirectory(directory))
    {
        tool_fail("cannot make %s: %s", directory, SDL_GetError());
    }
}

// Opens a file to write, making the directory it goes in first. Returns the open file; the tool
// stops if it cannot be opened.
FILE *
tool_open_output(const char *path)
{
    tool_make_parent_directory(path);

    FILE *file = fopen(path, "w");

    if (file == NULL)
    {
        tool_fail("cannot write %s", path);
    }

    return file;
}
