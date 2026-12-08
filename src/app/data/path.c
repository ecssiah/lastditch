// ============================================================================
// File:    src/app/data/path.c
// Layer:   app
// Purpose: Storage management of the path table and of the search scratch
//          storage declared in app/data/path.h.
// ============================================================================

#include "app/data/path.h"

#include <assert.h>
#include <string.h>

// Documented in src/app/data/path.h.
s32
path_table_insert(PathTable *table,
                  const s32 actor_id)
{
    const s32 row = table->row_count;
    const s32 capacity = table_grow_capacity(table->row_capacity, row + 1);

    assert(row == 0 || table->actor_id[row - 1] < actor_id);

    if (capacity != table->row_capacity)
    {
        table->actor_id = (s32 *)column_resize(table->actor_id, sizeof(s32), capacity);
        table->status = (u8 *)column_resize(table->status, sizeof(u8), capacity);
        table->stage = (u8 *)column_resize(table->stage, sizeof(u8), capacity);
        table->goal_x = (s32 *)column_resize(table->goal_x, sizeof(s32), capacity);
        table->goal_y = (s32 *)column_resize(table->goal_y, sizeof(s32), capacity);
        table->goal_floor = (s32 *)column_resize(table->goal_floor, sizeof(s32), capacity);
        table->corridor_count = (s32 *)column_resize(table->corridor_count, sizeof(s32), capacity);
        table->corridor_link_id = (s32 *)column_resize(table->corridor_link_id, sizeof(s32) * PATH_CORRIDOR_CAPACITY, capacity);
        table->corridor_area_id = (s32 *)column_resize(table->corridor_area_id, sizeof(s32) * PATH_CORRIDOR_CAPACITY, capacity);
        table->waypoint_floor = (s32 *)column_resize(table->waypoint_floor, sizeof(s32) * PATH_WAYPOINT_CAPACITY, capacity);
        table->waypoint_kind = (u8 *)column_resize(table->waypoint_kind, sizeof(u8) * PATH_WAYPOINT_CAPACITY, capacity);
        table->waypoint_count = (s32 *)column_resize(table->waypoint_count, sizeof(s32), capacity);
        table->waypoint_index = (s32 *)column_resize(table->waypoint_index, sizeof(s32), capacity);
        table->climb_step = (s32 *)column_resize(table->climb_step, sizeof(s32), capacity);
        table->climb_step_count = (s32 *)column_resize(table->climb_step_count, sizeof(s32), capacity);
        table->climb_from_floor = (s32 *)column_resize(table->climb_from_floor, sizeof(s32), capacity);
        table->climb_to_floor = (s32 *)column_resize(table->climb_to_floor, sizeof(s32), capacity);
        table->stuck_step = (s32 *)column_resize(table->stuck_step, sizeof(s32), capacity);
        table->replan_count = (s32 *)column_resize(table->replan_count, sizeof(s32), capacity);

        for (s32 axis = 0; axis < 2; ++axis)
        {
            table->waypoint[axis] = (f32 *)column_resize(table->waypoint[axis], sizeof(f32) * PATH_WAYPOINT_CAPACITY, capacity);
            table->stuck_position[axis] = (f32 *)column_resize(table->stuck_position[axis], sizeof(f32), capacity);
        }

        table->row_capacity = capacity;
    }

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
path_table_free(PathTable *table)
{
    column_free(table->actor_id);
    column_free(table->status);
    column_free(table->stage);
    column_free(table->goal_x);
    column_free(table->goal_y);
    column_free(table->goal_floor);
    column_free(table->corridor_count);
    column_free(table->corridor_link_id);
    column_free(table->corridor_area_id);
    column_free(table->waypoint_floor);
    column_free(table->waypoint_kind);
    column_free(table->waypoint_count);
    column_free(table->waypoint_index);
    column_free(table->climb_step);
    column_free(table->climb_step_count);
    column_free(table->climb_from_floor);
    column_free(table->climb_to_floor);
    column_free(table->stuck_step);
    column_free(table->replan_count);

    for (s32 axis = 0; axis < 2; ++axis)
    {
        column_free(table->waypoint[axis]);
        column_free(table->stuck_position[axis]);
    }

    memset(table, 0, sizeof(*table));
}

// Documented in src/app/data/path.h.
void
navigation_search_free(NavigationSearch *search)
{
    column_free(search->state_x);
    column_free(search->state_y);
    column_free(search->state_area_row);
    column_free(search->state_g);
    column_free(search->state_parent);
    column_free(search->state_stamp);
    column_free(search->heap_key);
    column_free(search->heap_g);
    column_free(search->heap_id);
    column_free(search->grid_g);
    column_free(search->grid_parent);
    column_free(search->grid_stamp);
    column_free(search->grid_route);

    memset(search, 0, sizeof(*search));
}
