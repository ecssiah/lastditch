// ============================================================================
// File:    src/app/ladder.c
// Layer:   app
// Purpose: Storage and queries of the ladder table declared in
//          app/ladder.h.
// ============================================================================

#include "app/ladder.h"

#include <assert.h>
#include <string.h>

#include "core/geometry.h"

// Documented in src/app/ladder.h.
void
ladder_table_init(LadderTable *table,
                  MemoryArena *arena,
                  const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->x = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->y = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->z_min = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->z_max = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->direction = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->column_first = (s32 *)column_reserve(arena, sizeof(s32), WORLD_AREA_IN_CELLS);
    table->column_next = (s32 *)column_reserve(arena, sizeof(s32), capacity);

    for (s32 column = 0; column < WORLD_AREA_IN_CELLS; ++column)
    {
        table->column_first[column] = TABLE_ROW_NONE;
    }

    table->row_capacity = capacity;
}

// ----------------------------------------------------------------------------
// Function: ladder_get_column
// Purpose:  Gives the key of a column of cells in the column index.
// Params:   x - column along X
//           y - column along Y
// Returns:  The key, or TABLE_ROW_NONE for a column outside the world.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
ladder_get_column(const s32 x,
                  const s32 y)
{
    if (x < 0 || y < 0 || x >= WORLD_SIZE_IN_CELLS || y >= WORLD_SIZE_IN_CELLS)
    {
        return TABLE_ROW_NONE;
    }

    return x + y * WORLD_SIZE_IN_CELLS;
}

// Documented in src/app/ladder.h.
s32
ladder_table_add_span(LadderTable *table,
                      const s32 x,
                      const s32 y,
                      const s32 z_min,
                      const s32 z_max,
                      const u8 direction)
{
    const s32 column = ladder_get_column(x, y);

    assert(column != TABLE_ROW_NONE);

    // Of the ladders of the column that the span touches or overlaps, the first added
    // grows to cover it.
    s32 found = TABLE_ROW_NONE;

    for (
        s32 other = table->column_first[column];
        other != TABLE_ROW_NONE;
        other = table->column_next[other]
    )
    {
        if (
            z_min <= table->z_max[other] &&
            z_max >= table->z_min[other] &&
            (found == TABLE_ROW_NONE || other < found)
        )
        {
            found = other;
        }
    }

    if (found != TABLE_ROW_NONE)
    {
        table->z_min[found] = z_min < table->z_min[found] ? z_min : table->z_min[found];
        table->z_max[found] = z_max > table->z_max[found] ? z_max : table->z_max[found];

        return found;
    }

    const s32 row = table->row_count;

    table_require_room("ladder", row + 1, table->row_capacity);

    table->x[row] = x;
    table->y[row] = y;
    table->z_min[row] = z_min;
    table->z_max[row] = z_max;
    table->direction[row] = direction;
    table->column_next[row] = table->column_first[column];
    table->column_first[column] = row;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/ladder.h.
s32
ladder_table_find_touching(const LadderTable *table,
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
    s32 found = TABLE_ROW_NONE;

    for (s32 y = column_y_min; y <= column_y_max; ++y)
    {
        for (s32 x = column_x_min; x <= column_x_max; ++x)
        {
            const s32 column = ladder_get_column(x, y);

            for (
                s32 row = (
                    column == TABLE_ROW_NONE
                        ? TABLE_ROW_NONE
                        : table->column_first[column]
                );
                row != TABLE_ROW_NONE;
                row = table->column_next[row]
            )
            {
                // The first added of those it overlaps, whichever column it is in.
                if (x_max > (f32)table->x[row] && x_min < (f32)(table->x[row] + 1) &&
                    y_max > (f32)table->y[row] && y_min < (f32)(table->y[row] + 1) &&
                    z_max > (f32)table->z_min[row] && z_min < (f32)table->z_max[row] &&
                    (found == TABLE_ROW_NONE || row < found))
                {
                    found = row;
                }
            }
        }
    }

    return found;
}

// Documented in src/app/ladder.h.
s32
ladder_table_find_at(const LadderTable *table,
                     const s32 x,
                     const s32 y,
                     const s32 z)
{
    const s32 column = ladder_get_column(x, y);

    for (
        s32 row = (
            column == TABLE_ROW_NONE
                ? TABLE_ROW_NONE
                : table->column_first[column]
        );
        row != TABLE_ROW_NONE;
        row = table->column_next[row]
    )
    {
        if (z >= table->z_min[row] && z < table->z_max[row])
        {
            return row;
        }
    }

    return TABLE_ROW_NONE;
}
