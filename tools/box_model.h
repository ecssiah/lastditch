// ============================================================================
// File:    tools/box_model.h
// Layer:   tool
// Purpose: The generator of every model built from boxes: the items worn and
//          carried, and the craft that fly to the tower. A model is data, a
//          BoxModelRecord: its boxes on the pixel grid of the blocks, the materials
//          they are made of and how the texture is laid out and painted. From it
//          the generator writes the model, its texture and, for what a tribe can
//          redesign, its voxel designs.
//
//          The model shader does no lighting, so the shading is painted in: every
//          face takes its material's color, lightest on top, darker on the sides
//          facing along Y than along X, and darkest underneath. Faces of one
//          material looking one way share a swatch of the texture, one texel to a
//          pixel of surface, which is what the renderer and
//          tests/test_presentation.c expect.
// ============================================================================

#ifndef TOOL_BOX_MODEL_H
#define TOOL_BOX_MODEL_H

#include "app/constants.h"
#include "core/types.h"
#include "tool.h"

// ----------------------------------------------------------------------------
// Constants: box model capacities
// Purpose:   The most a model can have of each part. The generator stops on a
//            model that has more.
// ----------------------------------------------------------------------------
// Visible faces of a model, after cutting into tiles.
#define BOX_MODEL_FACE_CAPACITY 2048
// Swatches of a model's texture: one for each material and direction used.
#define BOX_MODEL_SWATCH_CAPACITY 128
// Pieces one face of a box is cut into by the boxes lying against it.
#define BOX_MODEL_PIECE_CAPACITY 256
// Pixels along each axis of the space a voxel design can fill, centered on 0.
#define BOX_MODEL_VOXEL_SPAN 128
// Material of a box that is part of the wearer, not of the model: it hides faces
// and is never drawn.
#define BOX_MATERIAL_NONE (-1)

// ----------------------------------------------------------------------------
// Macro:   BOX, BOX_SQUARE, BOX_CELLS, BOX_IN_CELLS
// Purpose: Write a BoxRecord: by its corners in pixels, as a square about the
//          vertical axis, half pixels to each side, or by its corners in cells;
//          BOX_CELLS turns a length in cells into pixels. Lengths in cells must
//          fall on whole pixels.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Macro:   MATERIAL, MATERIAL_PATTERN, MATERIAL_PLATES, MATERIAL_NATION
// Purpose: Write a MaterialRecord: a plain color, a color with a pattern over it,
//          a color laid in plates of a width and height in pixels, or the color of
//          each nation.
// ----------------------------------------------------------------------------
#define MATERIAL(name, red, green, blue) \
    { (name), { (red), (green), (blue) }, 0, MATERIAL_PATTERN_FLAT, 0, 0 }
#define MATERIAL_PATTERN(name, red, green, blue, pattern) \
    { (name), { (red), (green), (blue) }, 0, (pattern), 0, 0 }
#define MATERIAL_PLATES(name, red, green, blue, width, height) \
    { (name), { (red), (green), (blue) }, 0, MATERIAL_PATTERN_PLATES, (width), (height) }
#define MATERIAL_NATION(name) { (name), { 0, 0, 0 }, 1, MATERIAL_PATTERN_FLAT, 0, 0 }

// ----------------------------------------------------------------------------
// Enum:    MaterialPattern
// Purpose: Domain of MaterialRecord.pattern: what is painted over a material's
//          color in each swatch.
// ----------------------------------------------------------------------------
typedef enum MaterialPattern
{
    // The color alone.
    MATERIAL_PATTERN_FLAT,
    // Plates laid in rows, each row's seams staggered from the last, a pair of
    // bolts at the end of every plate and each plate a shade of its own.
    MATERIAL_PATTERN_PLATES,
    // A pane, lighter towards its top, with streaks of reflection.
    MATERIAL_PATTERN_GLASS,
    // Ribs running around an engine.
    MATERIAL_PATTERN_RIBS,
    // A light, brightest in its middle, unshaded and without wobble.
    MATERIAL_PATTERN_GLOW,
    // A painted band, with a fine break every 32 pixels.
    MATERIAL_PATTERN_STRIPE,
    // Bare metal or rubber, with a fine diagonal speckle.
    MATERIAL_PATTERN_SPECKLE
} MaterialPattern;

// ----------------------------------------------------------------------------
// Enum:    SwatchLayout
// Purpose: Domain of BoxModelRecord.layout: how swatches are placed in the
//          texture, always the tallest first.
// ----------------------------------------------------------------------------
typedef enum SwatchLayout
{
    // Along shelves, left to right, a new shelf when a row is full.
    SWATCH_LAYOUT_SHELVES,
    // Each as low as it goes on the skyline of those placed before it, and
    // leftmost: tighter, for large textures.
    SWATCH_LAYOUT_SKYLINE
} SwatchLayout;

// ----------------------------------------------------------------------------
// Enum:    WobbleSpace
// Purpose: Domain of BoxModelRecord.wobble_space: what a texel's wobble is
//          measured from.
// ----------------------------------------------------------------------------
typedef enum WobbleSpace
{
    // The texel's place in the whole texture.
    WOBBLE_SPACE_TEXTURE,
    // The texel's place in its swatch.
    WOBBLE_SPACE_SWATCH
} WobbleSpace;

// ----------------------------------------------------------------------------
// Record:  BoxRecord
// Purpose: One box of a model, or of the wearer that hides faces of it, on the
//          pixel grid of the blocks, 64 pixels to a cell. +X is the way the model
//          faces, +Z is up.
// ----------------------------------------------------------------------------
typedef struct BoxRecord
{
    // Lowest corner, in pixels, along X, Y and Z.
    s32 low[3];
    // Highest corner, in pixels, along X, Y and Z.
    s32 high[3];
    // [FK -> BoxModelRecord.materials row] Material of the box, or
    // BOX_MATERIAL_NONE for a box of the wearer.
    s32 material;
} BoxRecord;

// ----------------------------------------------------------------------------
// Record:  MaterialRecord
// Purpose: One material of a model: its name, color and pattern. The order of a
//          model's materials is the order of the colors of its voxel designs.
// ----------------------------------------------------------------------------
typedef struct MaterialRecord
{
    // Name, which orders swatches of the same size in the texture.
    const char *name;

    // Color, unshaded.
    ToolColor color;

    // Non-zero when the material takes each nation's color in place of its own:
    // the model then has a texture and designs for every nation.
    u8 takes_nation_color;

    // MaterialPattern painted over the color.
    u8 pattern;

    // Width of a plate, in pixels, for MATERIAL_PATTERN_PLATES.
    s32 plate_width;

    // Height of a row of plates, in pixels, for MATERIAL_PATTERN_PLATES.
    s32 plate_height;
} MaterialRecord;

// ----------------------------------------------------------------------------
// Record:  BoxModelRecord
// Purpose: Everything the generator needs to write one model: the row type of
//          BOX_MODEL_TABLE.
// ----------------------------------------------------------------------------
typedef struct BoxModelRecord
{
    // Name of the model: assets/model/<name>.obj, and of its texture and designs.
    const char *name;

    // Directory of its texture under assets/textures.
    const char *texture_directory;

    // The boxes of the model.
    const BoxRecord *boxes;

    // Number of boxes.
    s32 box_count;

    // The boxes of the wearer about the model's slot, which hide the faces they lie
    // against, or NULL.
    const BoxRecord *wearer;

    // Number of boxes of the wearer.
    s32 wearer_count;

    // The materials the boxes are made of.
    const MaterialRecord *materials;

    // Number of materials.
    s32 material_count;

    // Edge length of the square texture, in pixels.
    s32 texture_size;

    // SwatchLayout of the texture.
    u8 layout;

    // Longest side of a piece a face is cut into, in pixels, so that a large face
    // shares a small swatch; 0 leaves faces whole.
    s32 tile_size;

    // WobbleSpace of the texels' wobble.
    u8 wobble_space;

    // Seed of the texels' wobble, and of the plates' shades.
    u32 seed;

    // Non-zero to write a voxel design of the model for every nation.
    u8 writes_designs;
} BoxModelRecord;

// ----------------------------------------------------------------------------
// Function: box_model_generate
// Purpose:  Writes a model: its visible faces, the swatches of its texture laid
//          out, the model file, its texture, one for every nation if a material
//          takes the nation's color, and its voxel designs if it has them.
// Params:   model           - the model
//           asset_directory - the assets directory written into
// Returns:  nothing; the tool stops on a model that does not fit its capacities
//           or its texture.
// Reads:    model, NATION_COLOR_TABLE, NATION_NAME_TABLE
// Writes:   <asset_directory>/model/<name>.obj,
//           <asset_directory>/textures/<texture_directory>/<name>[_<nation>].png,
//           <asset_directory>/designs/<name>_<nation>.ldv
// ----------------------------------------------------------------------------
void box_model_generate(const BoxModelRecord *model,
                        const char *asset_directory);

#endif
