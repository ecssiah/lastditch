// ============================================================================
// File:    src/app/design.h
// Layer:   app
// Purpose: Designs: the patterns and models a player makes for their tribe, and
//          what each one is for. A pattern is a block face texture, one pixel of
//          it to a pixel of the block grid; a voxel design is a model, one voxel to
//          a pixel. Either way what the player makes is at the size it is shown at
//          in the world. Designs are never painted into the world: the player makes
//          one as a piece of its own, for a purpose, and the tribe uses it
//          (app/culture.h).
// ============================================================================

#ifndef APP_DESIGN_H
#define APP_DESIGN_H

#include "app/block.h"
#include "app/constants.h"
#include "app/direction.h"
#include "app/item.h"
#include "app/nation.h"

#include "core/types.h"

// The box of pixels a voxel design can fill, measured from the point the design stands on: for
// something worn, the slot it is worn in (EQUIPMENT_SLOT_HEIGHT). +X is the way the wearer faces
// and +Z is up.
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

// A pattern is one block face: FACE_TEXTURE_SIZE pixels to a side.
// Pixels along each edge of a pattern.
#define PATTERN_DESIGN_SIZE FACE_TEXTURE_SIZE
// Bytes of one pixel: red, green, blue and opacity.
#define PATTERN_DESIGN_BYTES_PER_PIXEL 4

// Row counts of the design reference tables whose size is not given by an enum.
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

// What a design is made of.
typedef enum DesignKind
{
    // A flat pattern of pixels, painted in 2D.
    DESIGN_KIND_PATTERN,
    // A model of voxels, built in 3D.
    DESIGN_KIND_VOXEL
} DesignKind;

// Each thing a tribe has a design for, and the key of DESIGN_TARGET_TABLE. A design always has one
// purpose, which the player is told as they make it.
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

// A row of DESIGN_TARGET_TABLE.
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

extern const DesignTargetRecord DESIGN_TARGET_TABLE[DESIGN_TARGET_COUNT];

extern const u8 DESIGN_PALETTE[DESIGN_PALETTE_COUNT][DESIGN_COLOR_CHANNELS];

extern const f32 DESIGN_FACE_SHADE[DIRECTION_COUNT];

// A box of pixels, from min inclusive to max exclusive on each axis, in the coordinates of a voxel
// design.
typedef struct DesignBox
{
    // Lowest pixel on each axis.
    s32 min[AXIS_COUNT];
    // One past the highest pixel on each axis.
    s32 max[AXIS_COUNT];
} DesignBox;

extern const DesignBox DESIGN_HEAD_BOX[DESIGN_HEAD_BOX_COUNT];

// A model of voxels: which voxels of the volume are filled, and with what color. Each voxel holds
// the number of its color in the design's own table of colors, from 1, or 0 when it is empty. The
// voxel of (x, y, z) is voxel[((z - MIN_Z) * SIZE_Y + (y - MIN_Y)) * SIZE_X + (x - MIN_X)]. Colors
// may be left in the table that no voxel uses; voxel_design_paint drops them when it needs the
// room.
typedef struct VoxelDesign
{
    // Color number of every voxel of the volume, or 0 for an empty one.
    u8 voxel[VOXEL_DESIGN_VOLUME];
    // Colors in the table.
    s32 color_count;
    // Red, green and blue of each color; color number n is row n - 1.
    u8 color[VOXEL_DESIGN_COLOR_CAPACITY][DESIGN_COLOR_CHANNELS];
} VoxelDesign;

// A flat pattern: one block face of pixels, in the order of an image, the top row first and each
// row from the left.
typedef struct PatternDesign
{
    // Red, green, blue and opacity of every pixel.
    u8 pixel[PATTERN_DESIGN_SIZE * PATTERN_DESIGN_SIZE * PATTERN_DESIGN_BYTES_PER_PIXEL];
} PatternDesign;

DesignTarget design_get_item_target(ItemType item_type);

void voxel_design_clear(VoxelDesign *design);

int voxel_design_contains(s32 x,
                          s32 y,
                          s32 z);

int voxel_design_is_head(s32 x,
                         s32 y,
                         s32 z);

s32 voxel_design_get(const VoxelDesign *design,
                     s32 x,
                     s32 y,
                     s32 z);

int voxel_design_paint(VoxelDesign *design,
                       s32 x,
                       s32 y,
                       s32 z,
                       const u8 *color);

s32 voxel_design_fill(VoxelDesign *design,
                      s32 x,
                      s32 y,
                      s32 z,
                      const u8 *color);

int voxel_design_erase(VoxelDesign *design,
                       s32 x,
                       s32 y,
                       s32 z);

s32 voxel_design_count(const VoxelDesign *design);

void voxel_design_compact(VoxelDesign *design);

int voxel_design_load(VoxelDesign *design,
                      const char *path);

int voxel_design_save(const VoxelDesign *design,
                      const char *path);

const u8 *pattern_design_get(const PatternDesign *pattern,
                             s32 x,
                             s32 y);

int pattern_design_paint(PatternDesign *pattern,
                         s32 x,
                         s32 y,
                         const u8 *color);

s32 pattern_design_fill(PatternDesign *pattern,
                        s32 x,
                        s32 y,
                        const u8 *color);

int pattern_design_load(PatternDesign *pattern,
                        const char *path);

int pattern_design_save(const PatternDesign *pattern,
                        const char *path);

FaceType design_get_generation_face(DesignTarget target,
                                    NationType nation_type,
                                    s32 generation);

BlockType design_get_generation_block(DesignTarget target,
                                      NationType nation_type,
                                      s32 generation);

FaceType design_get_pattern_face(DesignTarget target,
                                 NationType nation_type);

#endif
