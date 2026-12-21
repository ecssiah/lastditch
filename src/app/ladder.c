// ============================================================================
// File:    src/app/ladder.c
// Layer:   app
// Purpose: Storage and queries of the ladder list declared in
//          app/ladder.h.
// ============================================================================

#include "app/ladder.h"

#include <assert.h>
#include <string.h>

#include "core/geometry.h"

// Sets up an empty ladder list that can hold capacity ladders, taking its room from the arena.
void
ladder_list_init(LadderList *list,
                 MemoryArena *arena,
                 const s32 capacity)
{
    memset(list, 0, sizeof(*list));

    list->ladder = (Ladder *)memory_arena_push(arena, sizeof(Ladder), capacity);
    list->column_first = (s32 *)memory_arena_push(arena, sizeof(s32), WORLD_AREA_IN_CELLS);

    for (s32 column = 0; column < WORLD_AREA_IN_CELLS; ++column)
    {
        list->column_first[column] = INDEX_NONE;
    }

    list->capacity = capacity;
}

// Gives the key of a column of cells in the column index, or INDEX_NONE for a column outside
// the world.
static s32
ladder_get_column(const s32 x,
                  const s32 y)
{
    if (x < 0 || y < 0 || x >= WORLD_SIZE_IN_CELLS || y >= WORLD_SIZE_IN_CELLS)
    {
        return INDEX_NONE;
    }

    return x + y * WORLD_SIZE_IN_CELLS;
}

// Adds a span of a column to the ladders. Of the ladders of the column that the span touches or
// overlaps, the first added grows to cover it; otherwise a new ladder is added. Returns the ladder
// that holds the span.
Ladder *
ladder_list_add_span(LadderList *list,
                     const s32 x,
                     const s32 y,
                     const s32 z_min,
                     const s32 z_max,
                     const u8 direction)
{
    const s32 column = ladder_get_column(x, y);

    assert(column != INDEX_NONE);

    s32 found = INDEX_NONE;

    for (
        s32 other = list->column_first[column];
        other != INDEX_NONE;
        other = list->ladder[other].column_next
    )
    {
        if (
            z_min <= list->ladder[other].z_max &&
            z_max >= list->ladder[other].z_min &&
            (found == INDEX_NONE || other < found)
        )
        {
            found = other;
        }
    }

    if (found != INDEX_NONE)
    {
        Ladder *ladder = &list->ladder[found];

        ladder->z_min = z_min < ladder->z_min ? z_min : ladder->z_min;
        ladder->z_max = z_max > ladder->z_max ? z_max : ladder->z_max;

        return ladder;
    }

    const s32 index = list->count;

    memory_require_room("ladder", index + 1, list->capacity);

    Ladder *ladder = &list->ladder[index];

    ladder->x = x;
    ladder->y = y;
    ladder->z_min = z_min;
    ladder->z_max = z_max;
    ladder->direction = direction;
    ladder->column_next = list->column_first[column];
    list->column_first[column] = index;

    list->count = index + 1;

    return ladder;
}

// Finds the first added ladder that a box overlaps, or returns NULL when none.
Ladder *
ladder_list_find_touching(const LadderList *list,
                          const f32 x_min,
                          const f32 x_max,
                          const f32 y_min,
                          const f32 y_max,
                          const f32 z_min,
                          const f32 z_max)
{
    // Only the columns under the box can hold a ladder it overlaps.
    const s32 column_x_min = (s32)f32_floor(x_min);
    const s32 column_x_max = (s32)f32_ceil(x_max) - 1;
    const s32 column_y_min = (s32)f32_floor(y_min);
    const s32 column_y_max = (s32)f32_ceil(y_max) - 1;
    s32 found = INDEX_NONE;

    for (s32 y = column_y_min; y <= column_y_max; ++y)
    {
        for (s32 x = column_x_min; x <= column_x_max; ++x)
        {
            const s32 column = ladder_get_column(x, y);

            for (
                s32 index = (
                    column == INDEX_NONE
                        ? INDEX_NONE
                        : list->column_first[column]
                );
                index != INDEX_NONE;
                index = list->ladder[index].column_next
            )
            {
                const Ladder *ladder = &list->ladder[index];

                // The first added of those it overlaps, whichever column it is in.
                if (
                    x_max > (f32)ladder->x && x_min < (f32)(ladder->x + 1) &&
                    y_max > (f32)ladder->y && y_min < (f32)(ladder->y + 1) &&
                    z_max > (f32)ladder->z_min && z_min < (f32)ladder->z_max &&
                    (found == INDEX_NONE || index < found)
                )
                {
                    found = index;
                }
            }
        }
    }

    return found == INDEX_NONE ? NULL : &list->ladder[found];
}

// Finds the ladder of a column that covers a height, or returns NULL when none does.
Ladder *
ladder_list_find_at(const LadderList *list,
                    const s32 x,
                    const s32 y,
                    const s32 z)
{
    const s32 column = ladder_get_column(x, y);

    for (
        s32 index = (
            column == INDEX_NONE
                ? INDEX_NONE
                : list->column_first[column]
        );
        index != INDEX_NONE;
        index = list->ladder[index].column_next
    )
    {
        if (z >= list->ladder[index].z_min && z < list->ladder[index].z_max)
        {
            return &list->ladder[index];
        }
    }

    return NULL;
}
