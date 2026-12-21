// ============================================================================
// File:    tools/recolor.c
// Layer:   tool
// Purpose: Implementation of the recolored textures declared in tools/recolor.h.
// ============================================================================

#include "recolor.h"

#include "image.h"

// The texture being recolored.
static Image recolor_image;

// Reads the source texture, gives every colored texel the new color scaled by its red over the
// brightest red of the texture, and writes the target. Alpha is kept.
void
recolor_generate(const RecolorRecord *recolor,
                 const char *asset_directory)
{
    Image *image = &recolor_image;
    char path[TOOL_PATH_CAPACITY];
    s32 reference = 0;

    tool_make_path(path, "%s/%s", asset_directory, recolor->source);
    image_load_png(image, path);

    for (s32 index = 0; index < image->width * image->height; ++index)
    {
        const u8 red = image->pixel[index * IMAGE_PIXEL_BYTES];

        reference = red > reference ? red : reference;
    }

    reference = reference > 0 ? reference : 1;

    for (s32 index = 0; index < image->width * image->height; ++index)
    {
        u8 *pixel = &image->pixel[index * IMAGE_PIXEL_BYTES];
        const s32 highest = SDL_max(pixel[0], SDL_max(pixel[1], pixel[2]));
        const s32 lowest = SDL_min(pixel[0], SDL_min(pixel[1], pixel[2]));

        if (highest - lowest < recolor->grey_spread)
        {
            continue;
        }

        const f64 scale = (f64)pixel[0] / (f64)reference;

        pixel[0] = tool_channel((f64)recolor->color.red * scale * recolor->gain, 0);
        pixel[1] = tool_channel((f64)recolor->color.green * scale * recolor->gain, 0);
        pixel[2] = tool_channel((f64)recolor->color.blue * scale * recolor->gain, 0);
    }

    tool_make_path(path, "%s/%s", asset_directory, recolor->target);
    image_save_png(image, path);

    printf("%s: %s\n", recolor->name, recolor->target);
}
