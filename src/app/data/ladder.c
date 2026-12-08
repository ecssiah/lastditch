// ============================================================================
// File:    src/app/data/ladder.c
// Layer:   app
// Purpose: Storage and queries of the ladder table declared in
//          app/data/ladder.h.
// ============================================================================

#include "app/data/ladder.h"

#include <string.h>

// Documented in src/app/data/ladder.h.
s32
ladder_table_add_span(LadderTable *table,
                      const s32 x,
                      const s32 y,
                      const s32 z_min,
                      const s32 z_max,
                      const u8 direction)
{
    s32 row;
    for (row = 0; row < table->row_count; ++row)
    {
        if (table->x[row] == x && table->y[row] == y && z_min <= table->z_max[row] && z_max >= table->z_min[row])
        {
            table->z_min[row] = z_min < table->z_min[row] ? z_min : table->z_min[row];
            table->z_max[row] = z_max > table->z_max[row] ? z_max : table->z_max[row];

            return row;
        }
    }

    s32 capacity = table_grow_capacity(table->row_capacity, row + 1);

    if (capacity != table->row_capacity)
    {
        table->x = (s32 *)column_resize(table->x, sizeof(s32), capacity);
        table->y = (s32 *)column_resize(table->y, sizeof(s32), capacity);
        table->z_min = (s32 *)column_resize(table->z_min, sizeof(s32), capacity);
        table->z_max = (s32 *)column_resize(table->z_max, sizeof(s32), capacity);
        table->direction = (u8 *)column_resize(table->direction, sizeof(u8), capacity);
        table->row_capacity = capacity;
    }

    table->x[row] = x;
    table->y[row] = y;
    table->z_min[row] = z_min;
    table->z_max[row] = z_max;
    table->direction[row] = direction;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/data/ladder.h.
s32
ladder_table_find_touching(const LadderTable *table,
                           const f32 x_min,
                           const f32 x_max,
                           const f32 y_min,
                           const f32 y_max,
                           const f32 z_min,
                           const f32 z_max)
{
    for (s32 row = 0; row < table->row_count; ++row)
    {
        if (x_max > (f32)table->x[row] && x_min < (f32)(table->x[row] + 1) &&
            y_max > (f32)table->y[row] && y_min < (f32)(table->y[row] + 1) &&
            z_max > (f32)table->z_min[row] && z_min < (f32)table->z_max[row])
        {
            return row;
        }
    }

    return TABLE_ROW_NONE;
}

// Documented in src/app/data/ladder.h.
void
ladder_table_free(LadderTable *table)
{
    column_free(table->x);
    column_free(table->y);
    column_free(table->z_min);
    column_free(table->z_max);
    column_free(table->direction);

    memset(table, 0, sizeof(*table));
}
