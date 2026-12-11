// ============================================================================
// File:    src/app/data/cell.h
// Layer:   app
// Purpose: The cell table: the voxel grid of the world, one row per cell.
// ============================================================================

#ifndef APP_DATA_CELL_H
#define APP_DATA_CELL_H

#include "app/data/block_reference.h"

#include "app/data/constants.h"
#include "core/memory.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Table:    CellTable
// Purpose:  What occupies every cell of the world. The faces a cell shows
//           are not stored per cell: they follow from its block type through
//           the BLOCK_FACE_TYPE reference table.
// Key:      cell index, implicit: the row number. The cell at coordinate
//           (x, y, z) is row x + y * WORLD_STRIDE_Y + z * WORLD_STRIDE_Z.
// Order:    by cell index; the table always has WORLD_VOLUME_IN_CELLS rows
// Lifetime: set up by cell_table_init from the world's arena, which releases it;
//           written during world generation, read-only afterwards
// ----------------------------------------------------------------------------
typedef struct CellTable
{
    // [FK -> BLOCK_TYPE_NAME] Block occupying the cell; BLOCK_TYPE_NONE when empty.
    BlockType *block_type;
    // [derived] Direction bits whose neighbouring cell is empty or outside the world.
    u8 *direction_mask;
} CellTable;

// ----------------------------------------------------------------------------
// Function: cell_table_init
// Purpose:  Takes the cell table's columns from an arena, a row for every cell
//           of the world, and makes every cell empty.
// Params:   table - table to initialise
//           arena - arena of the world
// Returns:  nothing
// Reads:    nothing
// Writes:   table, all rows of block_type and direction_mask; arena.used
// ----------------------------------------------------------------------------
void cell_table_init(CellTable *table,
                     MemoryArena *arena);

#endif
