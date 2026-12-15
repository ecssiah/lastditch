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

// ----------------------------------------------------------------------------
// Constants: image capacity
// Purpose:   The largest picture a generator paints or reads.
// ----------------------------------------------------------------------------
// Longest side of a picture, in pixels.
#define IMAGE_SIZE_CAPACITY 1024
// Bytes of a pixel: red, green, blue and alpha.
#define IMAGE_PIXEL_BYTES 4

// ----------------------------------------------------------------------------
// State:   Image
// Purpose: A picture of 8-bit RGBA pixels, its rows from the top down, held in a
//          buffer of the largest size there is, so that painting one never
//          allocates.
// ----------------------------------------------------------------------------
typedef struct Image
{
    // Width in pixels.
    s32 width;
    // Height in pixels.
    s32 height;
    // The pixels, a row of width after another, IMAGE_PIXEL_BYTES each.
    u8 pixel[IMAGE_SIZE_CAPACITY * IMAGE_SIZE_CAPACITY * IMAGE_PIXEL_BYTES];
} Image;

// ----------------------------------------------------------------------------
// Function: image_clear
// Purpose:  Sizes a picture and fills it with opaque black, the color of every
//           texel nothing is painted on.
// Params:   image  - picture to clear
//           width  - its width, up to IMAGE_SIZE_CAPACITY
//           height - its height, up to IMAGE_SIZE_CAPACITY
// Returns:  nothing
// Reads:    arguments only
// Writes:   image
// ----------------------------------------------------------------------------
void image_clear(Image *image,
                 s32 width,
                 s32 height);

// ----------------------------------------------------------------------------
// Function: image_get_pixel
// Purpose:  Finds a pixel of a picture.
// Params:   image - the picture
//           x     - its column
//           y     - its row, from the top
// Returns:  Its red byte, followed by green, blue and alpha.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
u8 *image_get_pixel(Image *image,
                    s32 x,
                    s32 y);

// ----------------------------------------------------------------------------
// Function: image_set_pixel
// Purpose:  Paints a pixel of a picture an opaque color.
// Params:   image - the picture
//           x     - its column
//           y     - its row, from the top
//           color - the color
// Returns:  nothing
// Reads:    arguments only
// Writes:   image.pixel
// ----------------------------------------------------------------------------
void image_set_pixel(Image *image,
                     s32 x,
                     s32 y,
                     ToolColor color);

// ----------------------------------------------------------------------------
// Function: image_load_png
// Purpose:  Reads a PNG file into a picture, as 8-bit RGBA.
// Params:   image - receives the picture
//           path  - path of the file
// Returns:  nothing; the tool stops if it cannot be read or is too large.
// Reads:    the file
// Writes:   image
// ----------------------------------------------------------------------------
void image_load_png(Image *image,
                    const char *path);

// ----------------------------------------------------------------------------
// Function: image_save_png
// Purpose:  Writes a picture to a PNG file, making its directory first.
// Params:   image - the picture
//           path  - path of the file
// Returns:  nothing; the tool stops if it cannot be written.
// Reads:    image
// Writes:   the file
// ----------------------------------------------------------------------------
void image_save_png(const Image *image,
                    const char *path);

#endif
