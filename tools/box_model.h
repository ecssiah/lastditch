#ifndef TOOL_BOX_MODEL_H
#define TOOL_BOX_MODEL_H

#include "app/constants.h"
#include "core/types.h"
#include "tool.h"

#define BOX_MODEL_FACE_CAPACITY 2048
#define BOX_MODEL_SWATCH_CAPACITY 128
#define BOX_MODEL_PIECE_CAPACITY 256
#define BOX_MODEL_VOXEL_SPAN 128
#define BOX_MATERIAL_NONE (-1)

#define BOX(x0, x1, y0, y1, z0, z1, material) \
    { { (x0), (y0), (z0) }, { (x1), (y1), (z1) }, (material) }
#define BOX_SQUARE(half, z0, z1, material) \
    BOX(-(half), (half), -(half), (half), (z0), (z1), (material))
#define BOX_CELLS(value) ((s32)((value) * CELL_SIZE_IN_PIXELS))
#define BOX_IN_CELLS(x0, x1, y0, y1, z0, z1, material) \
    BOX( \
        BOX_CELLS(x0), BOX_CELLS(x1), \
        BOX_CELLS(y0), BOX_CELLS(y1), \
        BOX_CELLS(z0), BOX_CELLS(z1), \
        (material) \
    )

#define MATERIAL(name, red, green, blue) \
    { (name), { (red), (green), (blue) }, 0, MATERIAL_PATTERN_FLAT, 0, 0 }
#define MATERIAL_PATTERN(name, red, green, blue, pattern) \
    { (name), { (red), (green), (blue) }, 0, (pattern), 0, 0 }
#define MATERIAL_PLATES(name, red, green, blue, width, height) \
    { (name), { (red), (green), (blue) }, 0, MATERIAL_PATTERN_PLATES, (width), (height) }
#define MATERIAL_NATION(name) { (name), { 0, 0, 0 }, 1, MATERIAL_PATTERN_FLAT, 0, 0 }

typedef enum MaterialPattern
{
    MATERIAL_PATTERN_FLAT,
    MATERIAL_PATTERN_PLATES,
    MATERIAL_PATTERN_GLASS,
    MATERIAL_PATTERN_RIBS,
    MATERIAL_PATTERN_GLOW,
    MATERIAL_PATTERN_STRIPE,
    MATERIAL_PATTERN_SPECKLE
} MaterialPattern;

typedef enum SwatchLayout
{
    SWATCH_LAYOUT_SHELVES,
    SWATCH_LAYOUT_SKYLINE
} SwatchLayout;

typedef enum WobbleSpace
{
    WOBBLE_SPACE_TEXTURE,
    WOBBLE_SPACE_SWATCH
} WobbleSpace;

typedef struct BoxRecord
{
    s32 low[3];
    s32 high[3];
    s32 material;
} BoxRecord;

typedef struct MaterialRecord
{
    const char *name;
    ToolColor color;
    u8 takes_nation_color;
    u8 pattern;
    s32 plate_width;
    s32 plate_height;
} MaterialRecord;

typedef struct BoxModelRecord
{
    const char *name;
    const char *texture_directory;
    const BoxRecord *boxes;
    s32 box_count;
    const BoxRecord *wearer;
    s32 wearer_count;
    const MaterialRecord *materials;
    s32 material_count;
    s32 texture_size;
    u8 layout;
    s32 tile_size;
    u8 wobble_space;
    u32 seed;
    u8 writes_designs;
} BoxModelRecord;

void box_model_generate(const BoxModelRecord *model,
                        const char *asset_directory);

#endif
