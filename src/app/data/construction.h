// ============================================================================
// File:    src/app/data/construction.h
// Layer:   app
// Purpose: The construction tables: the buildings each nation has planned and the
//          vertical slices each of them is made of. A slice is the unit of building
//          work: an agent gets the parts for one whole slice and then builds it, from
//          the bottom up, and never leaves one half done.
// ============================================================================

#ifndef APP_DATA_CONSTRUCTION_H
#define APP_DATA_CONSTRUCTION_H

#include "app/data/actor_reference.h"
#include "app/data/block_reference.h"

#include "core/geometry.h"
#include "core/table.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Enum:    SliceKind
// Purpose: Domain of StructureSliceTable.kind: what a slice is.
// ----------------------------------------------------------------------------
typedef enum SliceKind
{
    // A column of wall, or what is left of one above a door. It is built from beside it.
    SLICE_KIND_WALL,
    // A ladder up to the next floor, a cell of ladder for each part. It is built from beside
    // it, and when it is done the floor above can be walked to.
    SLICE_KIND_LADDER,
    // One block of the next floor. It is built from next to it, standing on that floor.
    SLICE_KIND_FLOOR
} SliceKind;

// ----------------------------------------------------------------------------
// Table:    StructureTable
// Purpose:  One row per building a nation has planned, on one of its plots.
// Key:      structure_id, a surrogate key issued by id_sequence
// Order:    clustered on structure_id, ascending; rows are only ever appended
// Lifetime: starts empty; a row is added when a nation starts a building; released
//           by structure_table_free
// ----------------------------------------------------------------------------
typedef struct StructureTable
{
    // Number of rows stored.
    s32 row_count;
    // Number of rows the columns can hold.
    s32 row_capacity;
    // Issues structure_id values.
    Sequence id_sequence;
    // [PK] Key of the building.
    s32 *structure_id;
    // [FK -> NationTypeId] Nation building it.
    u8 *nation_type;
    // [FK -> StructureSliceTable row] First slice of the building.
    s32 *first_slice;
    // Number of slices in the building.
    s32 *slice_count;
    // Non-zero once every slice has been built.
    u8 *is_complete;
    // Lower corner along X of the floor on top of the building's rooms.
    s32 *top_min_x;
    // Lower corner along Y of the floor on top of the building's rooms.
    s32 *top_min_y;
    // Exclusive upper corner along X of the floor on top of the building's rooms.
    s32 *top_max_x;
    // Exclusive upper corner along Y of the floor on top of the building's rooms.
    s32 *top_max_y;
    // Non-zero when the building has an upper room.
    u8 *has_upper_room;
    // Lower corner along X of the upper room.
    s32 *upper_min_x;
    // Lower corner along Y of the upper room.
    s32 *upper_min_y;
    // Exclusive upper corner along X of the upper room.
    s32 *upper_max_x;
    // Exclusive upper corner along Y of the upper room.
    s32 *upper_max_y;
} StructureTable;

// ----------------------------------------------------------------------------
// Table:    StructureSliceTable
// Purpose:  The vertical slices of every building. A slice of a later stage cannot be
//           started until every slice of the stages before it is built. Its cost in
//           parts is its height.
// Key:      row number
// Order:    grouped by building, in the order of StructureTable; rows are only ever
//           appended
// Lifetime: starts empty; rows are added when a nation starts a building; released
//           by structure_slice_table_free
// ----------------------------------------------------------------------------
typedef struct StructureSliceTable
{
    // Number of rows stored.
    s32 row_count;
    // Number of rows the columns can hold.
    s32 row_capacity;
    // [FK -> StructureTable row] Building the slice belongs to.
    s32 *structure;
    // SliceKind of the slice.
    u8 *kind;
    // Column along X.
    s32 *x;
    // Column along Y.
    s32 *y;
    // Lowest cell of the slice along Z.
    s32 *z_min;
    // Cells in the slice, which is also the parts it takes.
    s32 *height;
    // Floor an agent stands on to build it.
    s32 *stand_floor;
    // Stage of the building the slice belongs to, from 0.
    u8 *stage;
    // Block of the slice's lowest cell.
    BlockType *base_block;
    // Block of the slice's other cells.
    BlockType *block_type;
    // Cell along Z that shows the nation's insignia, or TABLE_ROW_NONE.
    s32 *insignia_z;
    // Generation of the insignia set there; BLOCK_TYPE_NONE until it is set.
    BlockType *insignia_block;
    // [FK -> Direction] Wall of its cell a ladder is mounted on.
    u8 *ladder_direction;
    // Non-zero once every cell of the slice is built.
    u8 *is_built;
} StructureSliceTable;

// ----------------------------------------------------------------------------
// Function: structure_table_insert
// Purpose:  Appends a building with no slices and no upper room.
// Params:   table       - table to insert into
//           nation_type - nation building it
//           first_slice - row at which its slices will start
// Returns:  The row at which the building was stored.
// Reads:    table.id_sequence
// Writes:   table: every column, row_count, id_sequence
// ----------------------------------------------------------------------------
s32 structure_table_insert(StructureTable *table,
                           NationType nation_type,
                           s32 first_slice);

// ----------------------------------------------------------------------------
// Function: structure_table_free
// Purpose:  Releases the storage of the table and resets it to empty.
// Params:   table - table to release
// Returns:  nothing
// Reads:    table
// Writes:   table
// ----------------------------------------------------------------------------
void structure_table_free(StructureTable *table);

// ----------------------------------------------------------------------------
// Function: structure_slice_table_insert
// Purpose:  Appends one slice of a building, not yet built and showing no insignia.
// Params:   table       - table to insert into
//           structure   - row of the building
//           kind        - what the slice is
//           cell        - lowest cell of the slice
//           height      - cells in the slice
//           stand_floor - floor an agent stands on to build it
//           stage       - stage of the building the slice belongs to
//           base_block  - block of its lowest cell
//           block_type  - block of its other cells
// Returns:  The row at which the slice was stored.
// Reads:    arguments only
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
s32 structure_slice_table_insert(StructureSliceTable *table,
                                 s32 structure,
                                 SliceKind kind,
                                 IVec3 cell,
                                 s32 height,
                                 s32 stand_floor,
                                 u8 stage,
                                 BlockType base_block,
                                 BlockType block_type);

// ----------------------------------------------------------------------------
// Function: structure_slice_table_free
// Purpose:  Releases the storage of the table and resets it to empty.
// Params:   table - table to release
// Returns:  nothing
// Reads:    table
// Writes:   table
// ----------------------------------------------------------------------------
void structure_slice_table_free(StructureSliceTable *table);

#endif
