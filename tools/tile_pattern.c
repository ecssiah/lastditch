#include "tile_pattern.h"

#include "asset_data.h"
#include "image.h"

static Image tile_pattern_image;

static ToolColor
tile_pattern_get_color(const TileColorRecord *color,
                       const s32 nation)
{
    const ToolColor base = color->takes_nation_color ? TOOL_NATION_COLOR[nation] : color->color;
    ToolColor scaled;

    scaled.red = tool_channel((f64)base.red * color->factor, 0);
    scaled.green = tool_channel((f64)base.green * color->factor, 0);
    scaled.blue = tool_channel((f64)base.blue * color->factor, 0);

    return scaled;
}

static int
tile_pattern_paint(const TilePatternRecord *pattern,
                   const s32 nation,
                   const s32 x,
                   const s32 y,
                   ToolColor *color)
{
    const s32 last = pattern->size - 1;
    const s32 from_x = SDL_min(x, last - x);
    const s32 from_y = SDL_min(y, last - y);
    const s32 edge = SDL_min(from_x, from_y);
    const s32 cx = SDL_abs(x * 2 - last) / 2;
    const s32 cy = SDL_abs(y * 2 - last) / 2;
    const s32 diamond = cx + cy;

    for (s32 i = 0; i < pattern->band_count; ++i)
    {
        const TileBandRecord *band = &pattern->bands[i];
        const s32 distance = band->measure == TILE_MEASURE_EDGE ? edge : diamond;

        if (band->measure != TILE_MEASURE_ANY && (distance < band->first || distance > band->last))
        {
            continue;
        }

        switch ((TileFill)band->fill)
        {
            case TILE_FILL_TEETH:
            {
                const s32 along = from_y == edge || from_y < from_x ? x : y;
                const s32 tooth = along % band->period;
                const s32 tip = SDL_min(tooth, band->period - 1 - tooth) - 1;

                *color = tile_pattern_get_color(
                    distance - band->first <= tip ? &band->color : &band->other_color,
                    nation
                );

                return true;
            }

            case TILE_FILL_CHECKER:
                if ((cx / band->period + cy / band->period) % 2 != 0)
                {
                    continue;
                }

                *color = tile_pattern_get_color(&band->color, nation);

                return true;

            case TILE_FILL_ALTERNATE:
                *color = tile_pattern_get_color(
                    distance % 2 == 0 ? &band->color : &band->other_color,
                    nation
                );

                return true;

            case TILE_FILL_SOLID:
            default:
                *color = tile_pattern_get_color(&band->color, nation);

                return true;
        }
    }

    return false;
}

void
tile_pattern_generate(const TilePatternRecord *pattern,
                      const char *asset_directory)
{
    Image *image = &tile_pattern_image;
    char path[TOOL_PATH_CAPACITY];

    const s32 tile_count = pattern->is_per_nation ? NATION_TYPE_COUNT : 1;

    for (s32 nation = 0; nation < tile_count; ++nation)
    {
        const u32 seed = pattern->seed + (u32)nation;

        image_clear(image, pattern->size, pattern->size);

        for (s32 y = 0; y < pattern->size; ++y)
        {
            for (s32 x = 0; x < pattern->size; ++x)
            {
                const s32 wobble = tool_noise(x, y, seed);
                ToolColor color;

                if (!tile_pattern_paint(pattern, nation, x, y, &color))
                {
                    tool_fail(
                        "no band of %s covers the pixel at %d %d",
                        pattern->name,
                        (int)x,
                        (int)y
                    );
                }

                color.red = tool_channel((f64)color.red, wobble);
                color.green = tool_channel((f64)color.green, wobble);
                color.blue = tool_channel((f64)color.blue, wobble);

                image_set_pixel(image, x, y, color);
            }
        }

        if (pattern->is_per_nation)
        {
            tool_make_path(
                path,
                "%s/textures/%s/%s_%s.png",
                asset_directory,
                pattern->directory,
                pattern->name,
                TOOL_NATION_NAME[nation]
            );
        }
        else
        {
            tool_make_path(
                path,
                "%s/textures/%s/%s.png",
                asset_directory,
                pattern->directory,
                pattern->name
            );
        }

        image_save_png(image, path);
    }

    printf("%s: %d tiles\n", pattern->name, (int)tile_count);
}
