#ifndef TOOL_TILE_PATTERN_H
#define TOOL_TILE_PATTERN_H

#include "core/types.h"
#include "tool.h"

typedef enum TileMeasure
{
    TILE_MEASURE_EDGE,
    TILE_MEASURE_DIAMOND,
    TILE_MEASURE_ANY
} TileMeasure;

typedef enum TileFill
{
    TILE_FILL_SOLID,
    TILE_FILL_TEETH,
    TILE_FILL_CHECKER,
    TILE_FILL_ALTERNATE
} TileFill;

typedef struct TileColorRecord
{
    ToolColor color;
    u8 takes_nation_color;
    f64 factor;
} TileColorRecord;

typedef struct TileBandRecord
{
    u8 measure;
    s32 first;
    s32 last;
    u8 fill;
    TileColorRecord color;
    TileColorRecord other_color;
    s32 period;
} TileBandRecord;

typedef struct TilePatternRecord
{
    const char *name;
    const char *directory;
    s32 size;
    const TileBandRecord *bands;
    s32 band_count;
    u32 seed;
    int is_per_nation;
} TilePatternRecord;

void tile_pattern_generate(const TilePatternRecord *pattern,
                           const char *asset_directory);

#endif
