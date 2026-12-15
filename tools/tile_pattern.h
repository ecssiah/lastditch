// ============================================================================
// File:    tools/tile_pattern.h
// Layer:   tool
// Purpose: The generator of block faces painted in bands, one for every nation: the
//          templates of the tribal insignia. A tile is data, a TilePatternRecord:
//          a list of bands, each a range of distances from the tile's edge or from
//          its center and how that band is filled. Every pixel takes the first
//          band its distances fall in.
// ============================================================================

#ifndef TOOL_TILE_PATTERN_H
#define TOOL_TILE_PATTERN_H

#include "core/types.h"
#include "tool.h"

// ----------------------------------------------------------------------------
// Enum:    TileMeasure
// Purpose: Domain of TileBandRecord.measure: the distance of a pixel a band is a
//          range of.
// ----------------------------------------------------------------------------
typedef enum TileMeasure
{
    // Pixels in from the nearest edge of the tile.
    TILE_MEASURE_EDGE,
    // Pixels across and along from the center of the tile, added: a diamond.
    TILE_MEASURE_DIAMOND,
    // Every pixel, whatever its distances: the band underneath the others.
    TILE_MEASURE_ANY
} TileMeasure;

// ----------------------------------------------------------------------------
// Enum:    TileFill
// Purpose: Domain of TileBandRecord.fill: how the pixels of a band are colored.
// ----------------------------------------------------------------------------
typedef enum TileFill
{
    // All in color.
    TILE_FILL_SOLID,
    // Teeth of color pointing in from the band's outer side, period pixels apart,
    // on other_color.
    TILE_FILL_TEETH,
    // A checker of squares of period pixels: color on the even squares, and the
    // odd squares left to the bands after.
    TILE_FILL_CHECKER,
    // Rings one pixel wide, color on even distances and other_color on odd.
    TILE_FILL_ALTERNATE
} TileFill;

// ----------------------------------------------------------------------------
// Record:  TileColorRecord
// Purpose: A color of a band: its own, or the nation's, scaled.
// ----------------------------------------------------------------------------
typedef struct TileColorRecord
{
    // The color, when it is not the nation's.
    ToolColor color;
    // Non-zero to take the nation's color in place of color.
    u8 takes_nation_color;
    // Factor the color is multiplied by.
    f64 factor;
} TileColorRecord;

// ----------------------------------------------------------------------------
// Record:  TileBandRecord
// Purpose: One band of a tile: the row type of TilePatternRecord.bands.
// ----------------------------------------------------------------------------
typedef struct TileBandRecord
{
    // TileMeasure the band is a range of.
    u8 measure;

    // Least distance in the band.
    s32 first;

    // Greatest distance in the band.
    s32 last;

    // TileFill of the band.
    u8 fill;

    // Color the band is filled with.
    TileColorRecord color;

    // Second color, of TILE_FILL_TEETH and TILE_FILL_ALTERNATE.
    TileColorRecord other_color;

    // Spacing of the teeth, or side of the checker's squares, in pixels.
    s32 period;
} TileBandRecord;

// ----------------------------------------------------------------------------
// Record:  TilePatternRecord
// Purpose: One tile written for every nation: the row type of TILE_PATTERN_TABLE.
// ----------------------------------------------------------------------------
typedef struct TilePatternRecord
{
    // Name of the tile: assets/textures/<directory>/<name>_<nation>.png.
    const char *name;

    // Directory of the texture under assets/textures.
    const char *directory;

    // Edge length of the square tile, in pixels.
    s32 size;

    // The bands, the first a pixel falls in coloring it.
    const TileBandRecord *bands;

    // Number of bands.
    s32 band_count;

    // Seed of the wobble of the first nation's tile; each nation after adds one.
    u32 seed;
} TilePatternRecord;

// ----------------------------------------------------------------------------
// Function: tile_pattern_generate
// Purpose:  Paints and writes a tile for every nation, each pixel the color of the
//           first band it falls in, with a wobble.
// Params:   pattern         - the tile
//           asset_directory - the assets directory written into
// Returns:  nothing; the tool stops on a pixel no band covers.
// Reads:    pattern, NATION_COLOR_TABLE, NATION_NAME_TABLE
// Writes:   <asset_directory>/textures/<directory>/<name>_<nation>.png
// ----------------------------------------------------------------------------
void tile_pattern_generate(const TilePatternRecord *pattern,
                           const char *asset_directory);

#endif
