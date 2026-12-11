// ============================================================================
// File:    src/app/data/path.c
// Layer:   app
// Purpose: Storage management of the path table and of the search scratch
//          storage declared in app/data/path.h.
// ============================================================================

#include "app/data/path.h"

#include <assert.h>
#include <string.h>

#include "app/data/constants.h"

// Documented in src/app/data/path.h.
void
path_table_delete_row(PathTable *table,
                      const s32 row)
{
    assert(row >= 0 && row < table->row_count);
    column_close_row(table->actor_id, sizeof(s32), table->row_count, row);
    column_close_row(table->status, sizeof(u8), table->row_count, row);
    column_close_row(table->stage, sizeof(u8), table->row_count, row);
    column_close_row(table->goal_x, sizeof(s32), table->row_count, row);
    column_close_row(table->goal_y, sizeof(s32), table->row_count, row);
    column_close_row(table->goal_floor, sizeof(s32), table->row_count, row);
    column_close_row(table->corridor_count, sizeof(s32), table->row_count, row);
    column_close_row(table->corridor_link_id, sizeof(s32) * PATH_CORRIDOR_CAPACITY, table->row_count, row);
    column_close_row(table->corridor_area_id, sizeof(s32) * PATH_CORRIDOR_CAPACITY, table->row_count, row);
    column_close_row(table->waypoint_floor, sizeof(s32) * PATH_WAYPOINT_CAPACITY, table->row_count, row);
    column_close_row(table->waypoint_kind, sizeof(u8) * PATH_WAYPOINT_CAPACITY, table->row_count, row);
    column_close_row(table->waypoint_count, sizeof(s32), table->row_count, row);
    column_close_row(table->waypoint_index, sizeof(s32), table->row_count, row);
    column_close_row(table->climb_step, sizeof(s32), table->row_count, row);
    column_close_row(table->climb_step_count, sizeof(s32), table->row_count, row);
    column_close_row(table->climb_from_floor, sizeof(s32), table->row_count, row);
    column_close_row(table->climb_to_floor, sizeof(s32), table->row_count, row);
    column_close_row(table->stuck_step, sizeof(s32), table->row_count, row);
    column_close_row(table->replan_count, sizeof(s32), table->row_count, row);
    for (s32 axis = 0; axis < 2; ++axis)
    {
        column_close_row(table->waypoint[axis], sizeof(f32) * PATH_WAYPOINT_CAPACITY, table->row_count, row);
        column_close_row(table->stuck_position[axis], sizeof(f32), table->row_count, row);
    }

    table->row_count -= 1;
}

// Documented in src/app/data/path.h.
void
path_table_init(PathTable *table,
                MemoryArena *arena,
                const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->actor_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->status = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->stage = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->goal_x = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->goal_y = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->goal_floor = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->corridor_count = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->corridor_link_id = (s32 *)column_reserve(arena, sizeof(s32) * PATH_CORRIDOR_CAPACITY, capacity);
    table->corridor_area_id = (s32 *)column_reserve(arena, sizeof(s32) * PATH_CORRIDOR_CAPACITY, capacity);
    table->waypoint_floor = (s32 *)column_reserve(arena, sizeof(s32) * PATH_WAYPOINT_CAPACITY, capacity);
    table->waypoint_kind = (u8 *)column_reserve(arena, sizeof(u8) * PATH_WAYPOINT_CAPACITY, capacity);
    table->waypoint_count = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->waypoint_index = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->climb_step = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->climb_step_count = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->climb_from_floor = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->climb_to_floor = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->stuck_step = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->replan_count = (s32 *)column_reserve(arena, sizeof(s32), capacity);

    for (s32 axis = 0; axis < 2; ++axis)
    {
        table->waypoint[axis] = (f32 *)column_reserve(arena, sizeof(f32) * PATH_WAYPOINT_CAPACITY, capacity);
        table->stuck_position[axis] = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    }


    table->row_capacity = capacity;
}

// Documented in src/app/data/path.h.
s32
path_table_insert(PathTable *table,
                  const s32 actor_id)
{
    const s32 row = table->row_count;

    assert(row == 0 || table->actor_id[row - 1] < actor_id);

    table_require_room("path", row + 1, table->row_capacity);

    table->actor_id[row] = actor_id;
    table->status[row] = (u8)PATH_STATUS_IDLE;
    table->stage[row] = (u8)PATH_STAGE_WALK;
    table->goal_x[row] = 0;
    table->goal_y[row] = 0;
    table->goal_floor[row] = 0;
    table->corridor_count[row] = 0;
    table->waypoint_count[row] = 0;
    table->waypoint_index[row] = 0;
    table->climb_step[row] = 0;
    table->climb_step_count[row] = 0;
    table->climb_from_floor[row] = 0;
    table->climb_to_floor[row] = 0;
    table->stuck_step[row] = 0;
    table->replan_count[row] = 0;

    for (s32 axis = 0; axis < 2; ++axis)
    {
        table->stuck_position[axis][row] = 0.0f;
    }

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/data/path.h.
s32
path_table_find_row(const PathTable *table,
                    const s32 actor_id)
{
    return key_column_find_row(table->actor_id, table->row_count, actor_id);
}

// Documented in src/app/data/path.h.
void
navigation_search_init(NavigationSearch *search,
                       MemoryArena *arena,
                       const s32 link_capacity)
{
    memset(search, 0, sizeof(*search));

    // Two directed states per link, and the goal.
    search->state_capacity = 2 * link_capacity + 1;
    search->state_x = (f32 *)column_reserve(arena, sizeof(f32), search->state_capacity);
    search->state_y = (f32 *)column_reserve(arena, sizeof(f32), search->state_capacity);
    search->state_area_row = (s32 *)column_reserve(arena, sizeof(s32), search->state_capacity);
    search->state_g = (f32 *)column_reserve(arena, sizeof(f32), search->state_capacity);
    search->state_parent = (s32 *)column_reserve(arena, sizeof(s32), search->state_capacity);
    search->state_stamp = (u32 *)column_reserve(arena, sizeof(u32), search->state_capacity);

    search->heap_capacity = NAVIGATION_HEAP_CAPACITY;
    search->heap_key = (f32 *)column_reserve(arena, sizeof(f32), search->heap_capacity);
    search->heap_g = (f32 *)column_reserve(arena, sizeof(f32), search->heap_capacity);
    search->heap_id = (s32 *)column_reserve(arena, sizeof(s32), search->heap_capacity);

    search->grid_g = (s32 *)column_reserve(arena, sizeof(s32), WORLD_AREA_IN_CELLS);
    search->grid_parent = (s32 *)column_reserve(arena, sizeof(s32), WORLD_AREA_IN_CELLS);
    search->grid_stamp = (u32 *)column_reserve(arena, sizeof(u32), WORLD_AREA_IN_CELLS);
    search->grid_route = (s32 *)column_reserve(arena, sizeof(s32), WORLD_AREA_IN_CELLS);

    // No revision of the world matches, so the first search builds its states.
    search->area_revision = (u32)-1;
    search->link_revision = (u32)-1;
}
