// ============================================================================
// File:    src/app/ladder.h
// Layer:   app
// Purpose: The ladder table: the columns of cells actors climb between floors.
//          Ladders are models, not blocks: they are not in the cell table and
//          nothing collides with them.
// ============================================================================

#ifndef APP_LADDER_H
#define APP_LADDER_H

#include "app/constants.h"

#include "core/table.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Table:    LadderTable
// Purpose:  One row per ladder: a column of cells over a range of heights.
//           Vertical links that join end to end in one column share a row.
// Key:      row number
// Order:    the order in which the ladders were added
// Lifetime: filled at world generation by world_add_vertical_link, and a cell at a time
//           by the agents who build a ladder; room for LADDER_CAPACITY rows set up
//           by ladder_table_init from the world's arena, which releases it
// Notes:    The ladders of each column of cells are chained from column_first
//           through column_next, so that finding the ladders near a point looks
//           only at the columns under it, never at the whole table.
// ----------------------------------------------------------------------------
typedef struct LadderTable
{
    // Number of rows stored.
    s32 row_count;

    // Number of rows the columns can hold.
    s32 row_capacity;

    // Column of the ladder along X.
    s32 *x;

    // Column of the ladder along Y.
    s32 *y;

    // Lowest cell of the ladder along Z.
    s32 *z_min;

    // Cell above the highest cell of the ladder along Z.
    s32 *z_max;

    // [FK -> Direction] Side of its cells the ladder is mounted on.
    u8 *direction;

    // [derived] First ladder of each column of cells, keyed by x + y *
    // WORLD_SIZE_IN_CELLS, or TABLE_ROW_NONE.
    s32 *column_first;

    // [derived] Next ladder of the same column, or TABLE_ROW_NONE.
    s32 *column_next;
} LadderTable;

// ----------------------------------------------------------------------------
// Function: ladder_table_add_span
// Purpose:  Adds a range of heights to a column: a ladder of that column that
//           the range touches or overlaps grows to cover it, and otherwise a new
//           ladder starts.
// Params:   table - table to edit
//           x     - column along X
//           y     - column along Y
//           z_min - lowest cell of the range
//           z_max - cell above the highest cell of the range
//           direction - side of its cells a new ladder is mounted on
// Returns:  The row of the ladder.
// Reads:    table
// Writes:   table
// ----------------------------------------------------------------------------
s32 ladder_table_add_span(LadderTable *table,
                          s32 x,
                          s32 y,
                          s32 z_min,
                          s32 z_max,
                          u8 direction);

// ----------------------------------------------------------------------------
// Function: ladder_table_find_touching
// Purpose:  Finds a ladder that a box overlaps.
// Params:   table  - table to search
//           x_min  - lower edge of the box along X
//           x_max  - upper edge of the box along X
//           y_min  - lower edge of the box along Y
//           y_max  - upper edge of the box along Y
//           z_min  - lower edge of the box along Z
//           z_max  - upper edge of the box along Z
// Returns:  The row of the ladder, or TABLE_ROW_NONE.
// Reads:    table
// Writes:   nothing
// Notes:    A box that only touches a ladder's face does not overlap it.
// ----------------------------------------------------------------------------
s32 ladder_table_find_touching(const LadderTable *table,
                               f32 x_min,
                               f32 x_max,
                               f32 y_min,
                               f32 y_max,
                               f32 z_min,
                               f32 z_max);

// ----------------------------------------------------------------------------
// Function: ladder_table_find_at
// Purpose:  Finds the ladder in a cell, looking only at the ladders of its column.
// Params:   table - table to search
//           x     - cell along X
//           y     - cell along Y
//           z     - cell along Z
// Returns:  The row of the ladder, or TABLE_ROW_NONE.
// Reads:    table
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 ladder_table_find_at(const LadderTable *table,
                         s32 x,
                         s32 y,
                         s32 z);

// ----------------------------------------------------------------------------
// Function: ladder_table_init
// Purpose:  Sets up an empty ladder table with room for a number of rows, its columns
//           taken from an arena. The table is released with the arena.
// Params:   table    - table to set up
//           arena    - arena of the table's database
//           capacity - most rows the table will ever hold
// Returns:  nothing
// Reads:    nothing
// Writes:   table: every column, row_capacity; arena.used
// ----------------------------------------------------------------------------
void ladder_table_init(LadderTable *table,
                       MemoryArena *arena,
                       s32 capacity);

#endif
