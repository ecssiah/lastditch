// ============================================================================
// File:    src/app/data/task.c
// Layer:   app
// Purpose: Storage of the task table declared in app/data/task.h.
// ============================================================================

#include "app/data/task.h"

#include <assert.h>
#include <string.h>

// ----------------------------------------------------------------------------
// Function: task_table_write
// Purpose:  Writes one task into a slot of an agent's list.
// Params:   table        - table to edit
//           offset       - position of the slot in the task columns
//           type         - type of the task
//           x            - column of the task along X
//           y            - column of the task along Y
//           floor_number - floor of the task
//           counter      - starting value of the task's counter
// Returns:  nothing
// Reads:    arguments only
// Writes:   the task columns at offset
// ----------------------------------------------------------------------------
static void
task_table_write(TaskTable *table,
                 const s32 offset,
                 const TaskType type,
                 const s32 x,
                 const s32 y,
                 const s32 floor_number,
                 const s32 counter)
{
    table->type[offset] = (u8)type;
    table->phase[offset] = 0;
    table->x[offset] = x;
    table->y[offset] = y;
    table->floor_number[offset] = floor_number;
    table->counter[offset] = counter;
}

// ----------------------------------------------------------------------------
// Function: task_table_copy
// Purpose:  Copies one task from one slot to another.
// Params:   table - table to edit
//           to    - position of the slot to write
//           from  - position of the slot to read
// Returns:  nothing
// Reads:    the task columns at from
// Writes:   the task columns at to
// ----------------------------------------------------------------------------
static void
task_table_copy(TaskTable *table,
                const s32 to,
                const s32 from)
{
    table->type[to] = table->type[from];
    table->phase[to] = table->phase[from];
    table->x[to] = table->x[from];
    table->y[to] = table->y[from];
    table->floor_number[to] = table->floor_number[from];
    table->counter[to] = table->counter[from];
}

// Documented in src/app/data/task.h.
void
task_table_delete_row(TaskTable *table,
                      const s32 row)
{
    assert(row >= 0 && row < table->row_count);
    column_close_row(table->actor_id, sizeof(s32), table->row_count, row);
    column_close_row(table->task_count, sizeof(s32), table->row_count, row);
    column_close_row(table->type, sizeof(u8) * TASK_CAPACITY, table->row_count, row);
    column_close_row(table->phase, sizeof(u8) * TASK_CAPACITY, table->row_count, row);
    column_close_row(table->x, sizeof(s32) * TASK_CAPACITY, table->row_count, row);
    column_close_row(table->y, sizeof(s32) * TASK_CAPACITY, table->row_count, row);
    column_close_row(table->floor_number, sizeof(s32) * TASK_CAPACITY, table->row_count, row);
    column_close_row(table->counter, sizeof(s32) * TASK_CAPACITY, table->row_count, row);

    table->row_count -= 1;
}

// Documented in src/app/data/task.h.
void
task_table_init(TaskTable *table,
                MemoryArena *arena,
                const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->actor_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->task_count = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->type = (u8 *)column_reserve(arena, sizeof(u8) * TASK_CAPACITY, capacity);
    table->phase = (u8 *)column_reserve(arena, sizeof(u8) * TASK_CAPACITY, capacity);
    table->x = (s32 *)column_reserve(arena, sizeof(s32) * TASK_CAPACITY, capacity);
    table->y = (s32 *)column_reserve(arena, sizeof(s32) * TASK_CAPACITY, capacity);
    table->floor_number = (s32 *)column_reserve(arena, sizeof(s32) * TASK_CAPACITY, capacity);
    table->counter = (s32 *)column_reserve(arena, sizeof(s32) * TASK_CAPACITY, capacity);

    table->row_capacity = capacity;
}

// Documented in src/app/data/task.h.
s32
task_table_insert(TaskTable *table,
                  const s32 actor_id)
{
    const s32 row = table->row_count;

    assert(row == 0 || table->actor_id[row - 1] < actor_id);

    table_require_room("task", row + 1, table->row_capacity);

    table->actor_id[row] = actor_id;
    table->task_count[row] = 0;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/data/task.h.
s32
task_table_find_row(const TaskTable *table,
                    const s32 actor_id)
{
    return key_column_find_row(table->actor_id, table->row_count, actor_id);
}

// Documented in src/app/data/task.h.
void
task_table_append(TaskTable *table,
                  const s32 row,
                  const TaskType type,
                  const s32 x,
                  const s32 y,
                  const s32 floor_number,
                  const s32 counter)
{
    assert(table->task_count[row] < TASK_CAPACITY);

    task_table_write(table, row * TASK_CAPACITY + table->task_count[row], type, x, y, floor_number, counter);

    ++table->task_count[row];
}

// Documented in src/app/data/task.h.
void
task_table_push_front(TaskTable *table,
                      const s32 row,
                      const TaskType type,
                      const s32 x,
                      const s32 y,
                      const s32 floor_number,
                      const s32 counter)
{
    const s32 base = row * TASK_CAPACITY;

    assert(table->task_count[row] < TASK_CAPACITY);

    for (s32 index = table->task_count[row]; index > 0; --index)
    {
        task_table_copy(table, base + index, base + index - 1);
    }

    task_table_write(table, base, type, x, y, floor_number, counter);

    ++table->task_count[row];
}

// Documented in src/app/data/task.h.
void
task_table_pop_front(TaskTable *table,
                     const s32 row)
{
    const s32 base = row * TASK_CAPACITY;

    assert(table->task_count[row] > 0);

    for (s32 index = 1; index < table->task_count[row]; ++index)
    {
        task_table_copy(table, base + index - 1, base + index);
    }

    --table->task_count[row];
}

