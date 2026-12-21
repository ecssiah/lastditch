// ============================================================================
// File:    src/app/culture.h
// Layer:   app
// Purpose: Each tribe's culture: the designs it has adopted, which its agents use
//          wherever the design's purpose calls for it (its judge wears its crown,
//          its totems show its insignia). Every tribe starts from the template of
//          each design; the player's tribe takes on what the player designs, and
//          keeps it between games in the player's own directory.
// ============================================================================

#ifndef APP_CULTURE_H
#define APP_CULTURE_H

#include "app/nation.h"
#include "app/block.h"
#include "app/design.h"
#include "core/types.h"

// Fixed sizes of the paths the culture reads and writes.
// Longest path of a design file, with terminator.
#define CULTURE_PATH_CAPACITY 1024

// The designs every tribe has adopted. Every nation has its own copy of every design, so a design
// one tribe adopts changes nothing of another's. Each design has a revision, counted up whenever
// the tribe adopts a new one, by which those who show the design (the renderer) know to show it
// anew. A pattern also has generations: adopting a design writes the current generation, and
// starting a new generation leaves the older ones as they are, so what was built with them keeps
// its look.
typedef struct Culture
{
    // Each nation's voxel designs: its crown and class hats; keyed by the target's
    // slot (DESIGN_TARGET_TABLE), then NationType.
    VoxelDesign voxel[DESIGN_VOXEL_SLOT_COUNT][NATION_TYPE_COUNT];

    // Each nation's patterns: its insignia; keyed by the target's slot, then
    // NationType.
    PatternDesign pattern[DESIGN_PATTERN_SLOT_COUNT][NATION_TYPE_COUNT];

    // Revision of each design; keyed by DesignTarget, then NationType.
    s32 revision[DESIGN_TARGET_COUNT][NATION_TYPE_COUNT];

    // Generation of each design now in use, from 0; keyed by DesignTarget, then
    // NationType.
    s32 generation[DESIGN_TARGET_COUNT][NATION_TYPE_COUNT];

    // Each generation each nation has of each pattern; keyed by the target's slot, then
    // NationType, then generation.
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
