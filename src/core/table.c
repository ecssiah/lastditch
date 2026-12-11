// ============================================================================
// File:    src/core/table.c
// Layer:   core
// Purpose: Implementation of the table storage primitives declared in
//          core/table.h.
// ============================================================================

#include "core/table.h"

#include <assert.h>
#include <string.h>

#include "core/log.h"

// Documented in src/core/table.h.
void *
column_reserve(MemoryArena *arena,
               const size_t element_size,
               const s32 row_capacity)
{
    assert(row_capacity >= 0);

    return memory_arena_push(arena, element_size, row_capacity);
}

// Documented in src/core/table.h.
void
table_require_room(const char *table_name,
                   const s32 row_required,
                   const s32 row_capacity)
{
    if (row_required > row_capacity)
    {
        LOG_FATAL("The %s table is full: it holds %d rows", table_name, (int)row_capacity);
    }
}

// Documented in src/core/table.h.
s32
sequence_next(Sequence *sequence)
{
    return sequence->next_value++;
}

// Documented in src/core/table.h.
s32
key_column_find_insert_row(const s32 *key_column,
                           const s32 row_count,
                           const s32 key)
{
    s32 low = 0;
    s32 high = row_count;

    while (low < high)
    {
        const s32 middle = low + (high - low) / 2;

        if (key_column[middle] < key)
        {
            low = middle + 1;
        }
        else
        {
            high = middle;
        }
    }

    return low;
}

// Documented in src/core/table.h.
s32
key_column_find_row(const s32 *key_column,
                    const s32 row_count,
                    const s32 key)
{
    const s32 row = key_column_find_insert_row(key_column, row_count, key);

    if (row < row_count && key_column[row] == key)
    {
        return row;
    }

    return TABLE_ROW_NONE;
}

// Documented in src/core/table.h.
void
column_open_row(void *column,
                const size_t element_size,
                const s32 row_count,
                const s32 row)
{
    assert(row >= 0 && row <= row_count);

    u8 *bytes = (u8 *)column;

    memmove(
        bytes + (size_t)(row + 1) * element_size,
        bytes + (size_t)row * element_size,
        (size_t)(row_count - row) * element_size
    );
}

// Documented in src/core/table.h.
void
column_close_row(void *column,
                 const size_t element_size,
                 const s32 row_count,
                 const s32 row)
{
    assert(row >= 0 && row < row_count);

    u8 *bytes = (u8 *)column;

    memmove(
        bytes + (size_t)row * element_size,
        bytes + (size_t)(row + 1) * element_size,
        (size_t)(row_count - row - 1) * element_size
    );
}
