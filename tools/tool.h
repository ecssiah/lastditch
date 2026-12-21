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

// Limits of the paths the generators build.
// Longest path a generator writes or reads, with its terminator.
#define TOOL_PATH_CAPACITY 512

// A color painted into a generated texture or design, 0 to 255 a channel.
typedef struct ToolColor
{
    // Red channel.
    u8 red;
    // Green channel.
    u8 green;
    // Blue channel.
    u8 blue;
} ToolColor;

void tool_fail(const char *format,
               ...);

s32 tool_round(f64 value);

u8 tool_channel(f64 value,
                s32 wobble);

s32 tool_noise(s32 x,
               s32 y,
               u32 seed);

void tool_make_path(char path[TOOL_PATH_CAPACITY],
                    const char *format,
                    ...);

FILE *tool_open_output(const char *path);

void tool_make_parent_directory(const char *path);

#endif
