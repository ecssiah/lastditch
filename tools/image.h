#ifndef TOOL_IMAGE_H
#define TOOL_IMAGE_H

#include "core/types.h"
#include "tool.h"

#define IMAGE_SIZE_CAPACITY 1024
#define IMAGE_PIXEL_BYTES 4

typedef struct Image
{
    s32 width;
    s32 height;
    u8 pixel[IMAGE_SIZE_CAPACITY * IMAGE_SIZE_CAPACITY * IMAGE_PIXEL_BYTES];
} Image;

void image_clear(Image *image,
                 s32 width,
                 s32 height);

u8 *image_get_pixel(Image *image,
                    s32 x,
                    s32 y);

void image_set_pixel(Image *image,
                     s32 x,
                     s32 y,
                     ToolColor color);

void image_load_png(Image *image,
                    const char *path);

void image_save_png(const Image *image,
                    const char *path);

#endif
