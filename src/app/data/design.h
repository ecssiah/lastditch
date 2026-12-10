// ============================================================================
// File:    src/app/data/design.h
// Layer:   app
// Purpose: Designs: the patterns and models a player makes for their tribe, and
//          what each one is for. A pattern is a block face texture, one pixel of
//          it to a pixel of the block grid; a voxel design is a model, one voxel to
//          a pixel. Either way what the player makes is at the size it is shown at
//          in the world. Designs are never painted into the world: the player makes
//          one as a piece of its own, for a purpose, and the tribe uses it
//          (app/culture.h).
// ============================================================================

#ifndef APP_DATA_DESIGN_H
#define APP_DATA_DESIGN_H

#include "app/data/actor_reference.h"
#include "app/data/block_reference.h"
#include "app/data/constants.h"
#include "app/data/direction.h"
#include "app/data/item.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: voxel design volume
// Purpose:   The box of pixels a voxel design can fill, measured from the point
//            the design stands on: for something worn, the slot it is worn in
//            (EQUIPMENT_SLOT_HEIGHT). +X is the way the wearer faces and +Z is up.
// ----------------------------------------------------------------------------
// Voxels along X: room for a peak or brim that reaches past the head.
#define VOXEL_DESIGN_SIZE_X 56
// Voxels along Y.
#define VOXEL_DESIGN_SIZE_Y 56
// Voxels along Z.
#define VOXEL_DESIGN_SIZE_Z 40
// Lowest voxel coordinate along X: the volume is centered on the slot.
#define VOXEL_DESIGN_MIN_X (-VOXEL_DESIGN_SIZE_X / 2)
// Lowest voxel coordinate along Y.
#define VOXEL_DESIGN_MIN_Y (-VOXEL_DESIGN_SIZE_Y / 2)
// Lowest voxel coordinate along Z: a design may hang a little below its slot.
#define VOXEL_DESIGN_MIN_Z (-8)
// Voxels in the volume.
#define VOXEL_DESIGN_VOLUME (VOXEL_DESIGN_SIZE_X * VOXEL_DESIGN_SIZE_Y * VOXEL_DESIGN_SIZE_Z)
// Most colors one voxel design can use: a voxel stores its color's number, and 0
// is an empty voxel.
#define VOXEL_DESIGN_COLOR_CAPACITY 255

// ----------------------------------------------------------------------------
// Constants: pattern design size
// Purpose:   A pattern is one block face: FACE_TEXTURE_SIZE pixels to a side.
// ----------------------------------------------------------------------------
// Pixels along each edge of a pattern.
#define PATTERN_DESIGN_SIZE FACE_TEXTURE_SIZE
// Bytes of one pixel: red, green, blue and opacity.
#define PATTERN_DESIGN_BYTES_PER_PIXEL 4

// ----------------------------------------------------------------------------
// Constants: design reference sizes
// Purpose:   Row counts of the design reference tables whose size is not given
//            by an enum.
// ----------------------------------------------------------------------------
// Rows of DESIGN_PALETTE.
#define DESIGN_PALETTE_COUNT 24
// Rows of DESIGN_HEAD_BOX.
#define DESIGN_HEAD_BOX_COUNT 3
// Bytes of a color: red, green and blue.
#define DESIGN_COLOR_CHANNELS 3
// Targets whose designs are voxel designs: the slots of Culture.voxel.
#define DESIGN_VOXEL_SLOT_COUNT 4
// Targets whose designs are patterns: the slots of Culture.pattern.
#define DESIGN_PATTERN_SLOT_COUNT 2
// Generations of a pattern a tribe keeps: what it has built with an older generation
// goes on showing that generation. The insignia and corner post block and face types
// of data/block_types.def and data/face_types.def hold this many rows per nation.
#define DESIGN_GENERATION_CAPACITY 16

// ----------------------------------------------------------------------------
// Enum:    DesignKind
// Purpose: What a design is made of.
// ----------------------------------------------------------------------------
typedef enum DesignKind
{
    // A flat pattern of pixels, painted in 2D.
    DESIGN_KIND_PATTERN,
    // A model of voxels, built in 3D.
    DESIGN_KIND_VOXEL
} DesignKind;

// ----------------------------------------------------------------------------
// Enum:    DesignTarget
// Purpose: Key of DESIGN_TARGET_TABLE: each thing a tribe has a design for. A
//          design always has one purpose, which the player is told as they make it.
// ----------------------------------------------------------------------------
typedef enum DesignTarget
{
    // The crown the tribe's judge wears.
    DESIGN_TARGET_JUDGE_CROWN,
    // The cap the tribe's military agents wear.
    DESIGN_TARGET_MILITARY_CAP,
    // The cap the tribe's economic agents wear.
    DESIGN_TARGET_MERCHANT_CAP,
    // The wrap the tribe's religious agents wear.
    DESIGN_TARGET_HEAD_WRAP,
    // The insignia that marks the tribe's structures as its own.
    DESIGN_TARGET_INSIGNIA,
    // The post at every corner of every room the tribe builds.
    DESIGN_TARGET_CORNER_POST,
    // Number of targets.
    DESIGN_TARGET_COUNT
} DesignTarget;

// ----------------------------------------------------------------------------
// Record:  DesignTargetRecord
// Purpose: Row type of DESIGN_TARGET_TABLE.
// ----------------------------------------------------------------------------
typedef struct DesignTargetRecord
{
    // What the design is made of.
    DesignKind kind;
    // Slot of the target among those of its kind: its row of Culture.voxel or
    // Culture.pattern.
    s32 slot;
    // Item whose look the design is, worn by the tribe's agents, or ITEM_TYPE_COUNT
    // for a design that is not worn.
    ItemType item_type;
    // Name of the design, shown to the player.
    const char *name;
    // What the tribe does with the design, shown to the player as they make it.
    const char *purpose;
    // Base name of each nation's template, <template_name>_<nation>: a voxel
    // design in assets/designs/<base>.ldv, or a pattern in
    // assets/textures/block/<base>.png.
    const char *template_name;
    // Name of the file the player's design is saved in, in the player's own
    // directory.
    const char *save_name;
    // What the player is told when their tribe takes the design on.
    const char *adopted_message;
} DesignTargetRecord;

// ----------------------------------------------------------------------------
// Reference: DESIGN_TARGET_TABLE
// Purpose:   What each design is for and where it is kept.
// Key:       DesignTarget
// Order:     rows in DesignTarget order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const DesignTargetRecord DESIGN_TARGET_TABLE[DESIGN_TARGET_COUNT];

// ----------------------------------------------------------------------------
// Reference: DESIGN_PALETTE
// Purpose:   The colors offered to the player to design with: red, green, blue.
// Key:       row number
// Order:     the order of the swatches, row by row
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const u8 DESIGN_PALETTE[DESIGN_PALETTE_COUNT][DESIGN_COLOR_CHANNELS];

// ----------------------------------------------------------------------------
// Reference: DESIGN_FACE_SHADE
// Purpose:   How bright the face of a voxel is drawn, by the way it looks. The
//            model shader does no lighting, so the shading is part of the color,
//            as on the actor's texture: lightest on top, darker on the sides facing
//            along Y than along X, and darkest underneath.
// Key:       Direction
// Order:     rows in Direction order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const f32 DESIGN_FACE_SHADE[DIRECTION_COUNT];

// ----------------------------------------------------------------------------
// Record:  DesignBox
// Purpose: A box of pixels, from min inclusive to max exclusive on each axis, in
//          the coordinates of a voxel design.
// ----------------------------------------------------------------------------
typedef struct DesignBox
{
    // Lowest pixel on each axis.
    s32 min[AXIS_COUNT];
    // One past the highest pixel on each axis.
    s32 max[AXIS_COUNT];
} DesignBox;

// ----------------------------------------------------------------------------
// Reference: DESIGN_HEAD_BOX
// Purpose:   The wearer's head as seen from the head slot: the actor model's body up
//            to its brow and the two steps of its head above it. Nothing can be put
//            inside it, and what is put against it rests on it.
// Key:       row number
// Order:     from the bottom up
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const DesignBox DESIGN_HEAD_BOX[DESIGN_HEAD_BOX_COUNT];

// ----------------------------------------------------------------------------
// Record:  VoxelDesign
// Purpose: A model of voxels: which voxels of the volume are filled, and with what
//          color. Each voxel holds the number of its color in the design's own
//          table of colors, from 1, or 0 when it is empty.
// Notes:   The voxel of (x, y, z) is voxel[((z - MIN_Z) * SIZE_Y + (y - MIN_Y)) *
//          SIZE_X + (x - MIN_X)]. Colors may be left in the table that no voxel
//          uses; voxel_design_paint drops them when it needs the room.
// ----------------------------------------------------------------------------
typedef struct VoxelDesign
{
    // Color number of every voxel of the volume, or 0 for an empty one.
    u8 voxel[VOXEL_DESIGN_VOLUME];
    // Colors in the table.
    s32 color_count;
    // Red, green and blue of each color; color number n is row n - 1.
    u8 color[VOXEL_DESIGN_COLOR_CAPACITY][DESIGN_COLOR_CHANNELS];
} VoxelDesign;

// ----------------------------------------------------------------------------
// Record:  PatternDesign
// Purpose: A flat pattern: one block face of pixels, in the order of an image, the
//          top row first and each row from the left.
// ----------------------------------------------------------------------------
typedef struct PatternDesign
{
    // Red, green, blue and opacity of every pixel.
    u8 pixel[PATTERN_DESIGN_SIZE * PATTERN_DESIGN_SIZE * PATTERN_DESIGN_BYTES_PER_PIXEL];
} PatternDesign;

// ----------------------------------------------------------------------------
// Function: design_get_item_target
// Purpose:  Finds the design that gives a worn item its look.
// Params:   item_type - the item
// Returns:  The target whose item_type is the item, or DESIGN_TARGET_COUNT when no
//           design is of it.
// Reads:    DESIGN_TARGET_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
DesignTarget design_get_item_target(ItemType item_type);

// ----------------------------------------------------------------------------
// Function: voxel_design_clear
// Purpose:  Empties a voxel design: no voxels and no colors.
// Params:   design - design to empty
// Returns:  nothing
// Reads:    nothing
// Writes:   design
// ----------------------------------------------------------------------------
void voxel_design_clear(VoxelDesign *design);

// ----------------------------------------------------------------------------
// Function: voxel_design_contains
// Purpose:  Tests whether a voxel lies inside the volume of a voxel design.
// Params:   x - voxel coordinate along X
//           y - voxel coordinate along Y
//           z - voxel coordinate along Z
// Returns:  true inside the volume.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
int voxel_design_contains(s32 x,
                          s32 y,
                          s32 z);

// ----------------------------------------------------------------------------
// Function: voxel_design_is_head
// Purpose:  Tests whether a voxel lies inside the wearer's head.
// Params:   x - voxel coordinate along X
//           y - voxel coordinate along Y
//           z - voxel coordinate along Z
// Returns:  true when one of DESIGN_HEAD_BOX holds the voxel.
// Reads:    DESIGN_HEAD_BOX
// Writes:   nothing
// ----------------------------------------------------------------------------
int voxel_design_is_head(s32 x,
                         s32 y,
                         s32 z);

// ----------------------------------------------------------------------------
// Function: voxel_design_get
// Purpose:  Finds the color number of a voxel.
// Params:   design - design to read
//           x      - voxel coordinate along X
//           y      - voxel coordinate along Y
//           z      - voxel coordinate along Z
// Returns:  The color number, from 1, or 0 for an empty voxel or one outside the
//           volume.
// Reads:    design.voxel
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 voxel_design_get(const VoxelDesign *design,
                     s32 x,
                     s32 y,
                     s32 z);

// ----------------------------------------------------------------------------
// Function: voxel_design_paint
// Purpose:  Fills a voxel with a color, adding the color to the design's table if
//           it is not there yet.
// Params:   design - design to edit
//           x      - voxel coordinate along X
//           y      - voxel coordinate along Y
//           z      - voxel coordinate along Z
//           color  - red, green and blue
// Returns:  true when the voxel was filled; false when it lies outside the volume
//           or inside the wearer's head, or the table has no room for another
//           color even without the colors no voxel uses.
// Reads:    design, DESIGN_HEAD_BOX
// Writes:   design
// ----------------------------------------------------------------------------
int voxel_design_paint(VoxelDesign *design,
                       s32 x,
                       s32 y,
                       s32 z,
                       const u8 *color);

// ----------------------------------------------------------------------------
// Function: voxel_design_fill
// Purpose:  Gives a color to a filled voxel and to every voxel joined to it, side
//           to side, through voxels of the color it had.
// Params:   design - design to edit
//           x      - voxel coordinate along X of the voxel to start from
//           y      - voxel coordinate along Y
//           z      - voxel coordinate along Z
//           color  - red, green and blue
// Returns:  The number of voxels that changed: 0 when the voxel is empty, already
//           has the color, or the table has no room for another color.
// Reads:    design
// Writes:   design
// ----------------------------------------------------------------------------
s32 voxel_design_fill(VoxelDesign *design,
                      s32 x,
                      s32 y,
                      s32 z,
                      const u8 *color);

// ----------------------------------------------------------------------------
// Function: voxel_design_erase
// Purpose:  Empties a voxel.
// Params:   design - design to edit
//           x      - voxel coordinate along X
//           y      - voxel coordinate along Y
//           z      - voxel coordinate along Z
// Returns:  true when a filled voxel was emptied.
// Reads:    design.voxel
// Writes:   design.voxel
// ----------------------------------------------------------------------------
int voxel_design_erase(VoxelDesign *design,
                       s32 x,
                       s32 y,
                       s32 z);

// ----------------------------------------------------------------------------
// Function: voxel_design_count
// Purpose:  Counts the filled voxels of a design.
// Params:   design - design to read
// Returns:  The number of filled voxels.
// Reads:    design.voxel
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 voxel_design_count(const VoxelDesign *design);

// ----------------------------------------------------------------------------
// Function: voxel_design_compact
// Purpose:  Drops the colors no voxel uses from a design's table, keeping the
//           order of the others and renumbering the voxels to match.
// Params:   design - design to edit
// Returns:  nothing
// Reads:    design
// Writes:   design
// ----------------------------------------------------------------------------
void voxel_design_compact(VoxelDesign *design);

// ----------------------------------------------------------------------------
// Function: voxel_design_load
// Purpose:  Reads a voxel design from a file. The file is text, one record to a
//           line: "ldv 1" first, then "color <red> <green> <blue>" for each color
//           in order, and "run <x> <y> <z> <length> <color number>" for each run
//           of voxels of one color along X. A line starting with # is a comment.
// Params:   design - receives the design; emptied first
//           path   - path of the file
// Returns:  true when the file could be read and starts with the "ldv 1" line.
// Reads:    the file at path
// Writes:   design
// Notes:    Runs outside the volume, inside the head or with an unknown color are
//           left out, and so are lines that cannot be read.
// ----------------------------------------------------------------------------
int voxel_design_load(VoxelDesign *design,
                      const char *path);

// ----------------------------------------------------------------------------
// Function: voxel_design_save
// Purpose:  Writes a voxel design to a file in the format voxel_design_load reads.
// Params:   design - design to write
//           path   - path of the file; replaced if it exists
// Returns:  true when the file was written.
// Reads:    design
// Writes:   the file at path
// ----------------------------------------------------------------------------
int voxel_design_save(const VoxelDesign *design,
                      const char *path);

// ----------------------------------------------------------------------------
// Function: pattern_design_get
// Purpose:  Finds the color of one pixel of a pattern.
// Params:   pattern - pattern to read
//           x       - column, from the left
//           y       - row, from the top
// Returns:  A pointer to the pixel's red, green, blue and opacity, or NULL outside
//           the pattern.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
const u8 *pattern_design_get(const PatternDesign *pattern,
                             s32 x,
                             s32 y);

// ----------------------------------------------------------------------------
// Function: pattern_design_paint
// Purpose:  Paints one pixel of a pattern, fully opaque.
// Params:   pattern - pattern to edit
//           x       - column, from the left
//           y       - row, from the top
//           color   - red, green and blue
// Returns:  true when the pixel lies in the pattern and changed.
// Reads:    pattern
// Writes:   pattern
// ----------------------------------------------------------------------------
int pattern_design_paint(PatternDesign *pattern,
                         s32 x,
                         s32 y,
                         const u8 *color);

// ----------------------------------------------------------------------------
// Function: pattern_design_fill
// Purpose:  Paints a pixel and every pixel joined to it, side to side, through
//           pixels of exactly the color it had, fully opaque.
// Params:   pattern - pattern to edit
//           x       - column of the pixel to start from, from the left
//           y       - row, from the top
//           color   - red, green and blue
// Returns:  The number of pixels that changed: 0 outside the pattern or when the
//           pixel already has the color.
// Reads:    pattern
// Writes:   pattern
// ----------------------------------------------------------------------------
s32 pattern_design_fill(PatternDesign *pattern,
                        s32 x,
                        s32 y,
                        const u8 *color);

// ----------------------------------------------------------------------------
// Function: pattern_design_load
// Purpose:  Reads a pattern from an image file.
// Params:   pattern - receives the pattern
//           path    - path of the image; it must be PATTERN_DESIGN_SIZE pixels to a
//                     side
// Returns:  true when the image could be read and has the right size; pattern is
//           left as it was otherwise.
// Reads:    the file at path
// Writes:   pattern
// ----------------------------------------------------------------------------
int pattern_design_load(PatternDesign *pattern,
                        const char *path);

// ----------------------------------------------------------------------------
// Function: pattern_design_save
// Purpose:  Writes a pattern to a PNG image.
// Params:   pattern - pattern to write
//           path    - path of the image; replaced if it exists
// Returns:  true when the image was written.
// Reads:    pattern
// Writes:   the file at path
// ----------------------------------------------------------------------------
int pattern_design_save(const PatternDesign *pattern,
                        const char *path);

// ----------------------------------------------------------------------------
// Function: design_get_generation_face
// Purpose:  Finds the face type that shows one generation of one of a nation's
//           patterns: its insignia or its corner post.
// Params:   target      - DESIGN_TARGET_INSIGNIA or DESIGN_TARGET_CORNER_POST
//           nation_type - nation to query
//           generation  - the generation, 0 <= generation < DESIGN_GENERATION_CAPACITY
// Returns:  FACE_TYPE_<target>_<nation>_G<generation + 1>.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
FaceType design_get_generation_face(DesignTarget target,
                                    NationType nation_type,
                                    s32 generation);

// ----------------------------------------------------------------------------
// Function: design_get_generation_block
// Purpose:  Finds the block that shows one generation of one of a nation's patterns.
// Params:   target      - DESIGN_TARGET_INSIGNIA or DESIGN_TARGET_CORNER_POST
//           nation_type - nation to query
//           generation  - the generation, 0 <= generation < DESIGN_GENERATION_CAPACITY
// Returns:  BLOCK_TYPE_<target>_<nation>_G<generation + 1>.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
BlockType design_get_generation_block(DesignTarget target,
                                      NationType nation_type,
                                      s32 generation);

// ----------------------------------------------------------------------------
// Function: design_get_pattern_face
// Purpose:  Finds the face type that shows the pattern a nation uses now, which the
//           editor's changes are seen on at once: for the insignia, the one its totems
//           show.
// Params:   target      - DESIGN_TARGET_INSIGNIA or DESIGN_TARGET_CORNER_POST
//           nation_type - nation to query
// Returns:  FACE_TYPE_<target>_<nation>.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
FaceType design_get_pattern_face(DesignTarget target,
                                 NationType nation_type);

#endif
