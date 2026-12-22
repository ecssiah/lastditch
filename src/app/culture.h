#ifndef APP_CULTURE_H
#define APP_CULTURE_H

#include "app/nation.h"
#include "app/block.h"
#include "app/design.h"
#include "core/types.h"

#define CULTURE_PATH_CAPACITY 1024

typedef struct Culture
{
    VoxelDesign voxel[DESIGN_VOXEL_SLOT_COUNT][NATION_TYPE_COUNT];
    PatternDesign pattern[DESIGN_PATTERN_SLOT_COUNT][NATION_TYPE_COUNT];
    s32 revision[DESIGN_TARGET_COUNT][NATION_TYPE_COUNT];
    s32 generation[DESIGN_TARGET_COUNT][NATION_TYPE_COUNT];
    PatternDesign pattern_generation[DESIGN_PATTERN_SLOT_COUNT]
                                    [NATION_TYPE_COUNT]
                                    [DESIGN_GENERATION_CAPACITY];
} Culture;

int culture_init(Culture *culture,
                 const char *asset_directory);

VoxelDesign *culture_get_voxel_design(Culture *culture,
                                      DesignTarget target,
                                      NationType nation_type);

PatternDesign *culture_get_pattern_design(Culture *culture,
                                          DesignTarget target,
                                          NationType nation_type);

int culture_load_template(DesignTarget target,
                          NationType nation_type,
                          const char *asset_directory,
                          VoxelDesign *voxel,
                          PatternDesign *pattern);

void culture_adopt(Culture *culture,
                   DesignTarget target,
                   NationType nation_type,
                   const VoxelDesign *voxel,
                   const PatternDesign *pattern);

int culture_save(Culture *culture,
                 DesignTarget target,
                 NationType nation_type,
                 const char *save_directory);

int culture_load_saved(Culture *culture,
                       DesignTarget target,
                       NationType nation_type,
                       const char *save_directory);

int culture_begin_generation(Culture *culture,
                             DesignTarget target,
                             NationType nation_type);

BlockType culture_get_pattern_block(const Culture *culture,
                                    DesignTarget target,
                                    NationType nation_type);

BlockType culture_get_insignia_block_type(NationType nation_type);

#endif
