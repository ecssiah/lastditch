// ============================================================================
// File:    tools/image.h
// Layer:   tool
// Purpose: The picture a generator paints a texture into, and its reading and
//          writing as PNG files through SDL_image.
// ============================================================================

#ifndef TOOL_IMAGE_H
#define TOOL_IMAGE_H

#include "core/types.h"
#include "tool.h"

// The largest picture a generator paints or reads.
// Longest side of a picture, in pixels.
#define IMAGE_SIZE_CAPACITY 1024
// Bytes of a pixel: red, green, blue and alpha.
#define IMAGE_PIXEL_BYTES 4

// A picture of 8-bit RGBA pixels, its rows from the top down, held in a buffer of the largest size
// there is, so that painting one never allocates.
typedef struct Image
{
    // Width in pixels.
    s32 width;
    // Height in pixels.
    s32 height;
    // The pixels, a row of width after another, IMAGE_PIXEL_BYTES each.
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
