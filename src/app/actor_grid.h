// ============================================================================
// File:    src/app/actor_grid.h
// Layer:   app
// Purpose: The actor grid: an index of where the actors are, by floor and by square
//          of cells, so that a search for the actors near a place looks only at the
//          squares around it and never at the whole actor table.
// ============================================================================

#ifndef APP_ACTOR_GRID_H
#define APP_ACTOR_GRID_H

#include "app/actor.h"
#include "app/constants.h"

#include "core/memory.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: actor grid
// Purpose:   The squares the actors are sorted into.
// ----------------------------------------------------------------------------
// Cells along each side of a square.
#define ACTOR_GRID_SQUARE_CELLS 8
// Squares along each side of a floor.
#define ACTOR_GRID_SIDE (WORLD_SIZE_IN_CELLS / ACTOR_GRID_SQUARE_CELLS)
// Squares of every floor.
#define ACTOR_GRID_SQUARE_COUNT (FLOOR_COUNT * ACTOR_GRID_SIDE * ACTOR_GRID_SIDE)

// ----------------------------------------------------------------------------
// Index:    ActorGridIndex
// Purpose:  The actors of each square of each floor, chained from first_row through
//           next_row. An actor below the first floor or above the last is put on the
//           nearest; a search filters what it finds by where each actor really is.
// Key:      square: x / ACTOR_GRID_SQUARE_CELLS + y / ACTOR_GRID_SQUARE_CELLS *
//           ACTOR_GRID_SIDE + floor * ACTOR_GRID_SIDE * ACTOR_GRID_SIDE
// Order:    each chain in ascending actor row
// Lifetime: columns taken by actor_grid_init from the population's arena; derived
//           from the actor table by actor_grid_build, and stale once an actor moves,
//           is added or is removed
// ----------------------------------------------------------------------------
typedef struct ActorGridIndex
{
    // Number of actor rows the last build indexed.
    s32 row_count;
    // [derived] First actor row of each square, or TABLE_ROW_NONE.
    s32 *first_row;
    // [derived] Next actor row of the same square, or TABLE_ROW_NONE; keyed by actor row.
    s32 *next_row;
    // [derived] Square each actor row was put in; keyed by actor row.
    s32 *square;
} ActorGridIndex;

// ----------------------------------------------------------------------------
// Function: actor_grid_init
// Purpose:  Sets up the index, empty, from an arena.
// Params:   index    - index to set up
//           arena    - arena of the population
//           capacity - most actors the actor table holds
// Returns:  nothing
// Reads:    nothing
// Writes:   index; arena.used
// ----------------------------------------------------------------------------
void actor_grid_init(ActorGridIndex *index,
                     MemoryArena *arena,
                     s32 capacity);

// ----------------------------------------------------------------------------
// Function: actor_grid_build
// Purpose:  Sorts every actor into the square it stands in, emptying first only the
//           squares the last build used.
// Params:   index - index to build
//           actor - actor table to index
// Returns:  nothing
// Reads:    actor.position
// Writes:   index
// ----------------------------------------------------------------------------
void actor_grid_build(ActorGridIndex *index,
                      const ActorTable *actor);

// ----------------------------------------------------------------------------
// Function: actor_grid_find
// Purpose:  Lists the actors of the squares of a floor that a rectangle of the floor
//           touches: every actor within it, and others near it, for the caller to
//           look at more closely.
// Params:   index        - the index, built since the actors last moved
//           floor_number - the floor
//           x_min        - west edge of the rectangle
//           y_min        - south edge of the rectangle
//           x_max        - east edge of the rectangle
//           y_max        - north edge of the rectangle
//           rows         - receives the actor rows, square by square, each square's
//                          in ascending order
//           capacity     - room in rows; ACTOR_CAPACITY always suffices
// Returns:  The number of rows listed.
// Reads:    index
// Writes:   rows
// ----------------------------------------------------------------------------
s32 actor_grid_find(const ActorGridIndex *index,
                    s32 floor_number,
                    f32 x_min,
                    f32 y_min,
                    f32 x_max,
                    f32 y_max,
                    s32 *rows,
                    s32 capacity);

#endif
