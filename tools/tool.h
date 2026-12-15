// ============================================================================
// File:    tools/tool.h
// Layer:   tool
// Purpose: What every asset generator shares: stopping on an error, the rounding
//          and clamping of painted colors, the wobble in a texel's brightness that
//          every generated texture has, and the files they write.
// ============================================================================

#ifndef TOOL_TOOL_H
#define TOOL_TOOL_H

#include <stdio.h>

#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: tool paths
// Purpose:   Limits of the paths the generators build.
// ----------------------------------------------------------------------------
// Longest path a generator writes or reads, with its terminator.
#define TOOL_PATH_CAPACITY 512

// ----------------------------------------------------------------------------
// Value:   ToolColor
// Purpose: A color painted into a generated texture or design, 0 to 255 a channel.
// ----------------------------------------------------------------------------
typedef struct ToolColor
{
    // Red channel.
    u8 red;
    // Green channel.
    u8 green;
    // Blue channel.
    u8 blue;
} ToolColor;

// ----------------------------------------------------------------------------
// Function: tool_fail
// Purpose:  Reports an error and stops the tool with a failing status.
// Params:   format - printf format of the message
//           ...    - its arguments
// Returns:  never
// Reads:    arguments only
// Writes:   standard error
// ----------------------------------------------------------------------------
void tool_fail(const char *format,
               ...);

// ----------------------------------------------------------------------------
// Function: tool_round
// Purpose:  Rounds to the nearest whole number, a half to the even one.
// Params:   value - the number
// Returns:  The whole number nearest it.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 tool_round(f64 value);

// ----------------------------------------------------------------------------
// Function: tool_channel
// Purpose:  Gives one channel of a painted texel: a value rounded, the wobble added
//           and the sum held to 0 to 255.
// Params:   value  - the channel before the wobble
//           wobble - the wobble, from tool_noise
// Returns:  The channel.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
u8 tool_channel(f64 value,
                s32 wobble);

// ----------------------------------------------------------------------------
// Function: tool_noise
// Purpose:  Gives the small, repeatable wobble in a texel's brightness that the
//           generated textures share: the same for the same place and seed.
// Params:   x    - column of the texel
//           y    - row of the texel
//           seed - seed of the texture
// Returns:  A wobble from -4 to 4.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 tool_noise(s32 x,
               s32 y,
               u32 seed);

// ----------------------------------------------------------------------------
// Function: tool_make_path
// Purpose:  Formats a path into a buffer of TOOL_PATH_CAPACITY, stopping the tool
//           if it does not fit.
// Params:   path   - receives the path
//           format - printf format of the path
//           ...    - its arguments
// Returns:  nothing
// Reads:    arguments only
// Writes:   path
// ----------------------------------------------------------------------------
void tool_make_path(char path[TOOL_PATH_CAPACITY],
                    const char *format,
                    ...);

// ----------------------------------------------------------------------------
// Function: tool_open_output
// Purpose:  Opens a file to write, making the directory it goes in first.
// Params:   path - path of the file
// Returns:  The open file; the tool stops if it cannot be opened.
// Reads:    the file system
// Writes:   the file's directory
// ----------------------------------------------------------------------------
FILE *tool_open_output(const char *path);

// ----------------------------------------------------------------------------
// Function: tool_make_parent_directory
// Purpose:  Makes the directory a file goes in, and any above it, if missing.
// Params:   path - path of the file
// Returns:  nothing
// Reads:    the file system
// Writes:   the file system
// ----------------------------------------------------------------------------
void tool_make_parent_directory(const char *path);

#endif
