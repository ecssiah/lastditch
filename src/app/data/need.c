// ============================================================================
// File:    src/app/data/need.c
// Layer:   app
// Purpose: Storage of the need table declared in app/data/need.h.
// ============================================================================

#include "app/data/need.h"

#include <assert.h>
#include <string.h>

#include "app/data/constants.h"

// Documented in src/app/data/need.h.
void
need_table_delete_row(NeedTable *table,
                      const s32 row)
{
    assert(row >= 0 && row < table->row_count);
    column_close_row(table->actor_id, sizeof(s32), table->row_count, row);
    column_close_row(table->food, sizeof(f32), table->row_count, row);
    column_close_row(table->water, sizeof(f32), table->row_count, row);
    column_close_row(table->energy, sizeof(f32), table->row_count, row);

    table->row_count -= 1;
}

// Documented in src/app/data/need.h.
void
need_table_init(NeedTable *table,
                MemoryArena *arena,
                const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->actor_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->food = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    table->water = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    table->energy = (f32 *)column_reserve(arena, sizeof(f32), capacity);

    table->row_capacity = capacity;
}

// Documented in src/app/data/need.h.
s32
need_table_insert(NeedTable *table,
                  const s32 actor_id)
{
    const s32 row = table->row_count;

    assert(row == 0 || table->actor_id[row - 1] < actor_id);

    table_require_room("need", row + 1, table->row_capacity);

    table->actor_id[row] = actor_id;
    table->food[row] = 1.0f;
    table->water[row] = 1.0f;
    table->energy[row] = 1.0f;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/data/need.h.
s32
need_table_find_row(const NeedTable *table,
                    const s32 actor_id)
{
    return key_column_find_row(table->actor_id, table->row_count, actor_id);
}

// Documented in src/app/data/need.h.
f32
need_get_strength(const f32 food,
                  const f32 water,
                  const f32 energy)
{
    f32 lowest = food < water ? food : water;

    lowest = lowest < energy ? lowest : energy;

    if (lowest >= NEED_WEAK_BELOW)
    {
        return 1.0f;
    }

    lowest = lowest < 0.0f ? 0.0f : lowest;

    return NEED_STRENGTH_MIN + (1.0f - NEED_STRENGTH_MIN) * lowest / NEED_WEAK_BELOW;
}

