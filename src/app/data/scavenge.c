// ============================================================================
// File:    src/app/data/scavenge.c
// Layer:   app
// Purpose: Storage of the scavenge table declared in app/data/scavenge.h.
// ============================================================================

#include "app/data/scavenge.h"

#include <assert.h>
#include <string.h>

// Documented in src/app/data/scavenge.h.
s32
scavenge_table_insert(ScavengeTable* table, const s32 actor_id, const s32 technical_ability)
{
    const s32 row = table->row_count;
    const s32 capacity = table_grow_capacity(table->row_capacity, row + 1);

    assert(row == 0 || table->actor_id[row - 1] < actor_id);

    if (capacity != table->row_capacity)
    {
        table->actor_id = (s32*)column_resize(table->actor_id, sizeof(s32), capacity);
        table->stage = (u8*)column_resize(table->stage, sizeof(u8), capacity);
        table->technical_ability = (s32*)column_resize(table->technical_ability, sizeof(s32), capacity);
        table->gather_progress = (s32*)column_resize(table->gather_progress, sizeof(s32), capacity);
        table->scan_timer = (s32*)column_resize(table->scan_timer, sizeof(s32), capacity);
        table->stash_retry_timer = (s32*)column_resize(table->stash_retry_timer, sizeof(s32), capacity);
        table->target_x = (s32*)column_resize(table->target_x, sizeof(s32), capacity);
        table->target_y = (s32*)column_resize(table->target_y, sizeof(s32), capacity);
        table->row_capacity = capacity;
    }

    table->actor_id[row] = actor_id;
    table->stage[row] = (u8)SCAVENGE_STAGE_DESCEND;
    table->technical_ability[row] = technical_ability;
    table->gather_progress[row] = 0;
    table->scan_timer[row] = 0;
    table->stash_retry_timer[row] = 0;
    table->target_x[row] = 0;
    table->target_y[row] = 0;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/data/scavenge.h.
s32
scavenge_table_find_row(const ScavengeTable* table, const s32 actor_id)
{
    return key_column_find_row(table->actor_id, table->row_count, actor_id);
}

// Documented in src/app/data/scavenge.h.
void
scavenge_table_free(ScavengeTable* table)
{
    column_free(table->actor_id);
    column_free(table->stage);
    column_free(table->technical_ability);
    column_free(table->gather_progress);
    column_free(table->scan_timer);
    column_free(table->stash_retry_timer);
    column_free(table->target_x);
    column_free(table->target_y);

    memset(table, 0, sizeof(*table));
}
