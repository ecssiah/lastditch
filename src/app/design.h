#ifndef APP_DESIGN_H
#define APP_DESIGN_H

#include "app/block.h"
#include "app/constants.h"
#include "app/direction.h"
#include "app/item.h"
#include "app/nation.h"

#include "core/types.h"

#define VOXEL_DESIGN_SIZE_X 56
#define VOXEL_DESIGN_SIZE_Y 56
#define VOXEL_DESIGN_SIZE_Z 40
#define VOXEL_DESIGN_MIN_X (-VOXEL_DESIGN_SIZE_X / 2)
#define VOXEL_DESIGN_MIN_Y (-VOXEL_DESIGN_SIZE_Y / 2)
#define VOXEL_DESIGN_MIN_Z (-8)
#define VOXEL_DESIGN_VOLUME (VOXEL_DESIGN_SIZE_X * VOXEL_DESIGN_SIZE_Y * VOXEL_DESIGN_SIZE_Z)
#define VOXEL_DESIGN_COLOR_CAPACITY 255

#define PATTERN_DESIGN_SIZE FACE_TEXTURE_SIZE
#define PATTERN_DESIGN_BYTES_PER_PIXEL 4

#define DESIGN_PALETTE_COUNT 24
#define DESIGN_HEAD_BOX_COUNT 3
#define DESIGN_COLOR_CHANNELS 3
#define DESIGN_VOXEL_SLOT_COUNT 4
#define DESIGN_PATTERN_SLOT_COUNT 2
#define DESIGN_GENERATION_CAPACITY 16

typedef enum DesignKind
{
    DESIGN_KIND_PATTERN,
    DESIGN_KIND_VOXEL
} DesignKind;

typedef enum DesignTarget
{
    DESIGN_TARGET_JUDGE_CROWN,
    DESIGN_TARGET_MILITARY_CAP,
    DESIGN_TARGET_MERCHANT_CAP,
    DESIGN_TARGET_HEAD_WRAP,
    DESIGN_TARGET_INSIGNIA,
    DESIGN_TARGET_CORNER_POST,
    DESIGN_TARGET_COUNT
} DesignTarget;

typedef struct DesignTargetRecord
{
    DesignKind kind;
    s32 slot;
    ItemType item_type;
    const char *name;
    const char *purpose;
    const char *template_name;
    const char *save_name;
    const char *adopted_message;
} DesignTargetRecord;

extern const DesignTargetRecord DESIGN_TARGET_RECORD[DESIGN_TARGET_COUNT];

extern const u8 DESIGN_PALETTE[DESIGN_PALETTE_COUNT][DESIGN_COLOR_CHANNELS];

extern const f32 DESIGN_FACE_SHADE[DIRECTION_COUNT];

typedef struct DesignBox
{
    s32 min[AXIS_COUNT];
    s32 max[AXIS_COUNT];
} DesignBox;

extern const DesignBox DESIGN_HEAD_BOX[DESIGN_HEAD_BOX_COUNT];

typedef struct VoxelDesign
{
    u8 voxel[VOXEL_DESIGN_VOLUME];
    s32 color_count;
    u8 color[VOXEL_DESIGN_COLOR_CAPACITY][DESIGN_COLOR_CHANNELS];
} VoxelDesign;

typedef struct PatternDesign
{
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
