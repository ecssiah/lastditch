// ============================================================================
// File:    src/app/ladder.h
// Layer:   app
// Purpose: The ladders: the columns of cells agents climb between floors. Ladders
//          are models, not blocks: they are not in the cells and nothing collides
//          with them.
// ============================================================================

#ifndef APP_LADDER_H
#define APP_LADDER_H

#include "app/constants.h"

#include "core/memory.h"
#include "core/types.h"

// One ladder: a column of cells over a range of heights. Vertical links that join end to end in one
// column share a ladder.
typedef struct Ladder
{
    // Column of the ladder along X.
    s32 x;

    // Column of the ladder along Y.
    s32 y;

    // Lowest cell of the ladder along Z.
    s32 z_min;

    // Cell above the highest cell of the ladder along Z.
    s32 z_max;

    // [FK -> Direction] Side of its cells the ladder is mounted on.
    u8 direction;

    // [derived] Index in LadderList.ladder of the next ladder of the same column, or -1.
    s32 column_next;
} Ladder;

// Every ladder. The ladders of each column of cells are chained from column_first through
// Ladder.column_next, so that finding the ladders near a point looks only at the columns under it,
// never at all of them.
typedef struct LadderList
{
    // The ladders, count of them in use.
    Ladder *ladder;

    // Number of ladders in the list.
    s32 count;

    // Number of ladders the list can hold.
    s32 capacity;

    // [derived] Index of the first ladder of each column of cells, keyed by x + y *
    // WORLD_SIZE_IN_CELLS, or -1.
    s32 *column_first;
} LadderList;

Ladder *ladder_list_add_span(LadderList *list,
                             s32 x,
                             s32 y,
                             s32 z_min,
                             s32 z_max,
                             u8 direction);

Ladder *ladder_list_find_touching(const LadderList *list,
                                  f32 x_min,
                                  f32 x_max,
                                  f32 y_min,
                                  f32 y_max,
                                  f32 z_min,
                                  f32 z_max);

Ladder *ladder_list_find_at(const LadderList *list,
                            s32 x,
                            s32 y,
                            s32 z);

void ladder_list_init(LadderList *list,
                      MemoryArena *arena,
                      s32 capacity);

#endif
