#ifndef TOOL_TOOL_H
#define TOOL_TOOL_H

#include <stdio.h>

#include "core/types.h"

#define TOOL_PATH_CAPACITY 512

typedef struct ToolColor
{
    u8 red;
    u8 green;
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
