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

#include "app/data/actor_reference.h"
#include "app/data/block_reference.h"
#include "app/data/design.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: culture limits
// Purpose:   Fixed sizes of the paths the culture reads and writes.
// ----------------------------------------------------------------------------
// Longest path of a design file, with terminator.
#define CULTURE_PATH_CAPACITY 1024

// ----------------------------------------------------------------------------
// State:   Culture
// Purpose: The designs every tribe has adopted. Every nation has its own copy of
//          every design, so a design one tribe adopts changes nothing of another's.
//          Each design has a revision, counted up whenever the tribe adopts a new
//          one, by which those who show the design (the renderer) know to show it
//          anew. A pattern also has generations: adopting a design writes the current
//          generation, and starting a new generation leaves the older ones as they
//          are, so what was built with them keeps its look.
// ----------------------------------------------------------------------------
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
    PatternDesign pattern_generation[DESIGN_PATTERN_SLOT_COUNT][NATION_TYPE_COUNT][DESIGN_GENERATION_CAPACITY];
} Culture;

// ----------------------------------------------------------------------------
// Function: culture_init
// Purpose:  Gives every nation the template of every design.
// Params:   culture         - culture to fill
//           asset_directory - the assets directory, ending with a separator
// Returns:  true when every template could be read. A design whose template could
//           not be read is left empty.
// Reads:    the template files, DESIGN_TARGET_TABLE, NATION_TYPE_NAME
// Writes:   culture
// ----------------------------------------------------------------------------
int culture_init(Culture *culture,
                 const char *asset_directory);

// ----------------------------------------------------------------------------
// Function: culture_get_voxel_design
// Purpose:  Finds the voxel design a nation has adopted for a target.
// Params:   culture     - culture to read
//           target      - what the design is for
//           nation_type - nation whose design it is
// Returns:  The design, or NULL when the target's designs are not voxel designs.
// Reads:    DESIGN_TARGET_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
VoxelDesign *culture_get_voxel_design(Culture *culture,
                                      DesignTarget target,
                                      NationType nation_type);

// ----------------------------------------------------------------------------
// Function: culture_get_pattern_design
// Purpose:  Finds the pattern a nation has adopted for a target.
// Params:   culture     - culture to read
//           target      - what the design is for
//           nation_type - nation whose design it is
// Returns:  The pattern, or NULL when the target's designs are not patterns.
// Reads:    DESIGN_TARGET_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
PatternDesign *culture_get_pattern_design(Culture *culture,
                                          DesignTarget target,
                                          NationType nation_type);

// ----------------------------------------------------------------------------
// Function: culture_load_template
// Purpose:  Reads the template of a nation's design for a target.
// Params:   target          - what the design is for
//           nation_type     - nation whose template it is
//           asset_directory - the assets directory, ending with a separator
//           voxel           - receives a voxel design's template; may be NULL for a
//                             pattern
//           pattern         - receives a pattern's template; may be NULL for a
//                             voxel design
// Returns:  true when the template could be read.
// Reads:    the template file, DESIGN_TARGET_TABLE, NATION_TYPE_NAME
// Writes:   voxel or pattern
// ----------------------------------------------------------------------------
int culture_load_template(DesignTarget target,
                          NationType nation_type,
                          const char *asset_directory,
                          VoxelDesign *voxel,
                          PatternDesign *pattern);

// ----------------------------------------------------------------------------
// Function: culture_adopt
// Purpose:  Makes a design a nation's own for a target, in place of the one it
//           had, and counts up the design's revision.
// Params:   culture     - culture to edit
//           target      - what the design is for
//           nation_type - nation that adopts it
//           voxel       - the design, for a target of voxel designs; else unused
//           pattern     - the design, for a target of patterns; else unused
// Returns:  nothing
// Reads:    voxel or pattern, DESIGN_TARGET_TABLE
// Writes:   culture: the nation's design for the target, revision
// ----------------------------------------------------------------------------
void culture_adopt(Culture *culture,
                   DesignTarget target,
                   NationType nation_type,
                   const VoxelDesign *voxel,
                   const PatternDesign *pattern);

// ----------------------------------------------------------------------------
// Function: culture_save
// Purpose:  Writes a nation's design for a target to the target's save file.
// Params:   culture        - culture to read
//           target         - what the design is for
//           nation_type    - nation whose design it is
//           save_directory - directory of the save files, ending with a separator
// Returns:  true when the file was written.
// Reads:    culture, DESIGN_TARGET_TABLE
// Writes:   the save file
// ----------------------------------------------------------------------------
int culture_save(Culture *culture,
                 DesignTarget target,
                 NationType nation_type,
                 const char *save_directory);

// ----------------------------------------------------------------------------
// Function: culture_load_saved
// Purpose:  Adopts the design saved for a target, if there is one, as a nation's.
// Params:   culture        - culture to edit
//           target         - what the design is for
//           nation_type    - nation that adopts it
//           save_directory - directory of the save files, ending with a separator
// Returns:  true when a saved design was read and adopted; the nation keeps the
//           design it had otherwise.
// Reads:    the save file, DESIGN_TARGET_TABLE
// Writes:   culture: the nation's design for the target, revision
// ----------------------------------------------------------------------------
int culture_load_saved(Culture *culture,
                       DesignTarget target,
                       NationType nation_type,
                       const char *save_directory);

// ----------------------------------------------------------------------------
// Function: culture_begin_generation
// Purpose:  Retires the generation of a pattern now in use, so that the next design
//           adopted starts a new generation and leaves the retired one as it is. A
//           nation that has used all of its generations stays on the last.
// Params:   culture     - culture to edit
//           target      - design to retire; a voxel design has no generations
//           nation_type - nation whose design it is
// Returns:  true when a new generation was started.
// Reads:    culture.generation, DESIGN_TARGET_TABLE
// Writes:   culture.generation
// ----------------------------------------------------------------------------
int culture_begin_generation(Culture *culture,
                             DesignTarget target,
                             NationType nation_type);

// ----------------------------------------------------------------------------
// Function: culture_get_insignia_block
// Purpose:  Finds the block a nation sets into what it builds now: the generation of
//           its insignia in use.
// Params:   culture     - culture to read
//           nation_type - nation to query
// Returns:  The block.
// Reads:    culture.generation
// Writes:   nothing
// ----------------------------------------------------------------------------
BlockType culture_get_insignia_block(const Culture *culture,
                                     NationType nation_type);

// ----------------------------------------------------------------------------
// Function: culture_get_insignia_face_type
// Purpose:  Finds the face type that shows a nation's insignia: the block face whose
//           texture is the nation's insignia pattern.
// Params:   nation_type - nation to query
// Returns:  FACE_TYPE_INSIGNIA_<nation>.
// Reads:    arguments only
// Writes:   nothing
// Notes:    The insignia face types are listed in face_types.def in NationType
//           order.
// ----------------------------------------------------------------------------
FaceType culture_get_insignia_face_type(NationType nation_type);

// ----------------------------------------------------------------------------
// Function: culture_get_insignia_block_type
// Purpose:  Finds the block that carries a nation's insignia on its four sides.
// Params:   nation_type - nation to query
// Returns:  BLOCK_TYPE_INSIGNIA_<nation>.
// Reads:    arguments only
// Writes:   nothing
// Notes:    The insignia block types are listed in block_types.def in NationType
//           order.
// ----------------------------------------------------------------------------
BlockType culture_get_insignia_block_type(NationType nation_type);

#endif
