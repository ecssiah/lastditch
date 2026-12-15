// ============================================================================
// File:    tools/image.c
// Layer:   tool
// Purpose: Implementation of the pictures declared in tools/image.h.
// ============================================================================

#include "image.h"

#include <string.h>

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

// Documented in tools/image.h.
void
image_clear(Image *image,
            const s32 width,
            const s32 height)
{
    if (width <= 0 || height <= 0 || width > IMAGE_SIZE_CAPACITY || height > IMAGE_SIZE_CAPACITY)
    {
        tool_fail("a picture of %d by %d does not fit", (int)width, (int)height);
    }

    image->width = width;
    image->height = height;

    for (s32 index = 0; index < width * height; ++index)
    {
        u8 *pixel = &image->pixel[index * IMAGE_PIXEL_BYTES];

        pixel[0] = 0;
        pixel[1] = 0;
        pixel[2] = 0;
        pixel[3] = 255;
    }
}

// Documented in tools/image.h.
u8 *
image_get_pixel(Image *image,
                const s32 x,
                const s32 y)
{
    return &image->pixel[(y * image->width + x) * IMAGE_PIXEL_BYTES];
}

// Documented in tools/image.h.
void
image_set_pixel(Image *image,
                const s32 x,
                const s32 y,
                const ToolColor color)
{
    u8 *pixel = image_get_pixel(image, x, y);

    pixel[0] = color.red;
    pixel[1] = color.green;
    pixel[2] = color.blue;
    pixel[3] = 255;
}

// Documented in tools/image.h.
void
image_load_png(Image *image,
               const char *path)
{
    SDL_Surface *loaded = IMG_Load(path);

    if (loaded == NULL)
    {
        tool_fail("cannot read %s: %s", path, SDL_GetError());
    }

    SDL_Surface *surface = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);

    SDL_DestroySurface(loaded);

    if (surface == NULL)
    {
        tool_fail("cannot convert %s: %s", path, SDL_GetError());
    }

    image_clear(image, surface->w, surface->h);

    for (s32 y = 0; y < surface->h; ++y)
    {
        memcpy(
            image_get_pixel(image, 0, y),
            (const u8 *)surface->pixels + (size_t)y * (size_t)surface->pitch,
            (size_t)surface->w * IMAGE_PIXEL_BYTES
        );
    }

    SDL_DestroySurface(surface);
}

// Documented in tools/image.h.
void
image_save_png(const Image *image,
               const char *path)
{
    tool_make_parent_directory(path);

    SDL_Surface *surface = SDL_CreateSurfaceFrom(
        image->width, image->height, SDL_PIXELFORMAT_RGBA32,
        (void *)image->pixel, image->width * IMAGE_PIXEL_BYTES
    );

    if (surface == NULL || !IMG_SavePNG(surface, path))
    {
        tool_fail("cannot write %s: %s", path, SDL_GetError());
    }

    SDL_DestroySurface(surface);
}
