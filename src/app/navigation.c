// ============================================================================
// File:    src/app/navigation.c
// Layer:   app
// Purpose: Implementation of the navigation system declared in
//          app/navigation.h.
// ============================================================================

#include "app/navigation.h"

#include <assert.h>
#include <string.h>

#include "app/constants.h"
#include "app/population.h"
#include "app/world.h"

#include "core/geometry.h"

// Documented in src/app/navigation.h.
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
    column_close_row(
        table->corridor_link_id,
        sizeof(s32) * PATH_CORRIDOR_CAPACITY,
        table->row_count,
        row);
    column_close_row(
        table->corridor_area_id,
        sizeof(s32) * PATH_CORRIDOR_CAPACITY,
        table->row_count,
        row);
    column_close_row(
        table->waypoint_floor,
        sizeof(s32) * PATH_WAYPOINT_CAPACITY,
        table->row_count,
        row);
    column_close_row(
        table->waypoint_kind,
        sizeof(u8) * PATH_WAYPOINT_CAPACITY,
        table->row_count,
        row);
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
        column_close_row(
            table->waypoint[axis],
            sizeof(f32) * PATH_WAYPOINT_CAPACITY,
            table->row_count,
            row);
        column_close_row(table->stuck_position[axis], sizeof(f32), table->row_count, row);
    }

    table->row_count -= 1;
}

// Documented in src/app/navigation.h.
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
    table->corridor_link_id = (s32 *)column_reserve(
        arena,
        sizeof(s32) * PATH_CORRIDOR_CAPACITY,
        capacity);
    table->corridor_area_id = (s32 *)column_reserve(
        arena,
        sizeof(s32) * PATH_CORRIDOR_CAPACITY,
        capacity);
    table->waypoint_floor = (s32 *)column_reserve(
        arena,
        sizeof(s32) * PATH_WAYPOINT_CAPACITY,
        capacity);
    table->waypoint_kind = (u8 *)column_reserve(
        arena,
        sizeof(u8) * PATH_WAYPOINT_CAPACITY,
        capacity);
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
        table->waypoint[axis] = (f32 *)column_reserve(
            arena,
            sizeof(f32) * PATH_WAYPOINT_CAPACITY,
            capacity);
        table->stuck_position[axis] = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    }

    table->row_capacity = capacity;
}

// Documented in src/app/navigation.h.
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

// Documented in src/app/navigation.h.
s32
path_table_find_row(const PathTable *table,
                    const s32 actor_id)
{
    return key_column_find_row(table->actor_id, table->row_count, actor_id);
}

// Documented in src/app/navigation.h.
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

// ----------------------------------------------------------------------------
// Constants: following
// Purpose:   Tolerances of the route follower. A doorway leaves an agent 0.1
//            cells to either side, so the waypoint tolerance must be smaller.
// ----------------------------------------------------------------------------
// Distance at which a waypoint counts as reached.
#define NAVIGATION_WAYPOINT_TOLERANCE 0.05f
// Distance between the samples of a line test.
#define NAVIGATION_LINE_SAMPLE_STEP 0.20f
// Cells searched around an actor for walkable ground.
#define NAVIGATION_START_SEARCH_RADIUS 2
// Cells a leg search may reach beyond its area.
#define NAVIGATION_LEG_BOUNDS_MARGIN 2
// Simulation steps between progress measurements.
#define NAVIGATION_STUCK_CHECK_STEPS STEPS_FROM_SECONDS(1)
// Least movement between two measurements.
#define NAVIGATION_STUCK_DISTANCE 0.10f
// Searches repeated before a goal is given up.
#define NAVIGATION_REPLAN_MAX 3

// ----------------------------------------------------------------------------
// Function: navigation_cell_distance
// Purpose:  Computes the number of grid steps between two cell columns.
// Params:   ax - first column along X
//           ay - first column along Y
//           bx - second column along X
//           by - second column along Y
// Returns:  The Manhattan distance.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
navigation_cell_distance(const s32 ax,
                         const s32 ay,
                         const s32 bx,
                         const s32 by)
{
    return s32_max(ax, bx) - s32_min(ax, bx) + s32_max(ay, by) - s32_min(ay, by);
}

// ----------------------------------------------------------------------------
// Function: navigation_distance
// Purpose:  Computes the distance between two points of the horizontal plane.
// Params:   ax - first point along X
//           ay - first point along Y
//           bx - second point along X
//           by - second point along Y
// Returns:  The distance.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
navigation_distance(const f32 ax,
                    const f32 ay,
                    const f32 bx,
                    const f32 by)
{
    const f32 dx = bx - ax;
    const f32 dy = by - ay;

    return f32_square_root(dx * dx + dy * dy);
}

// ----------------------------------------------------------------------------
// Function: navigation_heap_push
// Purpose:  Adds an entry to the priority queue of the searches.
// Params:   search - scratch storage holding the queue
//           key    - priority; the lowest key pops first
//           g      - cost of the entry when pushed
//           id     - state or cell of the entry
// Returns:  nothing
// Reads:    arguments only
// Writes:   search: heap columns, heap_count, heap_capacity
// ----------------------------------------------------------------------------
static void
navigation_heap_push(NavigationSearch *search,
                     const f32 key,
                     const f32 g,
                     const s32 id)
{
    table_require_room("navigation heap", search->heap_count + 1, search->heap_capacity);

    s32 index = search->heap_count++;

    while (index > 0)
    {
        const s32 parent = (index - 1) / 2;

        // Equal keys order by id, so every platform pops in the same order.
        if (search->heap_key[parent] < key ||
            (search->heap_key[parent] == key && search->heap_id[parent] <= id))
        {
            break;
        }

        search->heap_key[index] = search->heap_key[parent];
        search->heap_g[index] = search->heap_g[parent];
        search->heap_id[index] = search->heap_id[parent];
        index = parent;
    }

    search->heap_key[index] = key;
    search->heap_g[index] = g;
    search->heap_id[index] = id;
}

// ----------------------------------------------------------------------------
// Function: navigation_heap_pop
// Purpose:  Removes the entry with the lowest key from the priority queue.
// Params:   search - scratch storage holding the queue; must not be empty
//           g      - receives the cost of the entry when pushed
//           id     - receives the state or cell of the entry
// Returns:  nothing
// Reads:    search: heap columns
// Writes:   search: heap columns, heap_count; g, id
// ----------------------------------------------------------------------------
static void
navigation_heap_pop(NavigationSearch *search,
                    f32 *g,
                    s32 *id)
{
    const s32 count = --search->heap_count;
    const f32 last_key = search->heap_key[count];
    const f32 last_g = search->heap_g[count];
    const s32 last_id = search->heap_id[count];
    s32 index = 0;

    *g = search->heap_g[0];
    *id = search->heap_id[0];

    for (;;)
    {
        s32 child = 2 * index + 1;

        if (child >= count)
        {
            break;
        }

        if (child + 1 < count &&
            (search->heap_key[child + 1] < search->heap_key[child] ||
             (search->heap_key[child + 1] == search->heap_key[child] &&
              search->heap_id[child + 1] < search->heap_id[child])))
        {
            ++child;
        }

        if (last_key < search->heap_key[child] ||
            (last_key == search->heap_key[child] && last_id <= search->heap_id[child]))
        {
            break;
        }

        search->heap_key[index] = search->heap_key[child];
        search->heap_g[index] = search->heap_g[child];
        search->heap_id[index] = search->heap_id[child];
        index = child;
    }

    search->heap_key[index] = last_key;
    search->heap_g[index] = last_g;
    search->heap_id[index] = last_id;
}

// Documented in src/app/navigation.h.
void
navigation_link_middle(const LinkTable *link,
                       const s32 link_row,
                       f32 *x,
                       f32 *y)
{
    *x = (f32)link->position[AXIS_X][link_row] + 0.5f;
    *y = (f32)link->position[AXIS_Y][link_row] + 0.5f;

    if (link->link_type[link_row] == LINK_TYPE_WALK)
    {
        if (link->axis[link_row] == AXIS_X)
        {
            *y += 0.5f;
        }
        else
        {
            *x += 0.5f;
        }
    }
}

// ----------------------------------------------------------------------------
// Function: navigation_search_prepare
// Purpose:  Rebuilds the derived link states of the corridor search when the
//           area or link table has changed since they were built, and
//           allocates the leg search storage on first use.
// Params:   world  - the world to search
//           search - scratch storage to prepare
// Returns:  nothing
// Reads:    world.area, world.link
// Writes:   search
// ----------------------------------------------------------------------------
static void
navigation_search_prepare(const World *world,
                          NavigationSearch *search)
{
    const LinkTable *link = &world->link;
    const s32 state_count = 2 * link->row_count;

    if (search->area_revision == world->area.revision &&
        search->link_revision == link->revision)
    {
        return;
    }

    table_require_room("navigation states", state_count + 1, search->state_capacity);

    for (s32 row = 0; row < link->row_count; ++row)
    {
        f32 x;
        f32 y;
        navigation_link_middle(link, row, &x, &y);

        // State 2 * row leads into area 2; state 2 * row + 1 into area 1.
        search->state_x[2 * row] = x;
        search->state_y[2 * row] = y;
        search->state_area_row[2 * row] = area_table_find_row(&world->area, link->area_2_id[row]);
        search->state_x[2 * row + 1] = x;
        search->state_y[2 * row + 1] = y;
        search->state_area_row[2 * row + 1] = area_table_find_row(
            &world->area,
            link->area_1_id[row]);
    }

    memset(search->state_stamp, 0, sizeof(u32) * (size_t)search->state_capacity);

    search->state_count = state_count;
    search->state_stamp_value = 0;
    search->area_revision = world->area.revision;
    search->link_revision = link->revision;
}

// ----------------------------------------------------------------------------
// Function: navigation_search_relax
// Purpose:  Offers a corridor search a route to a state, and queues the state
//           when the route is the best found so far.
// Params:   search     - scratch storage of the search
//           state      - state reached
//           parent     - previous state, or -1
//           g          - cost of the route to the state
//           heuristic  - estimate of the remaining cost
// Returns:  nothing
// Reads:    search: state_stamp, state_g
// Writes:   search: state columns and the queue
// ----------------------------------------------------------------------------
static void
navigation_search_relax(NavigationSearch *search,
                        const s32 state,
                        const s32 parent,
                        const f32 g,
                        const f32 heuristic)
{
    if (search->state_stamp[state] == search->state_stamp_value && search->state_g[state] <= g)
    {
        return;
    }

    search->state_stamp[state] = search->state_stamp_value;
    search->state_g[state] = g;
    search->state_parent[state] = parent;

    navigation_heap_push(search, g + heuristic, g, state);
}

// ----------------------------------------------------------------------------
// Function: navigation_find_ground
// Purpose:  Finds the walkable cell nearest to a position on a floor.
// Params:   world        - the world to search
//           position_x   - position along X
//           position_y   - position along Y
//           floor_number - floor to search
//           cell_x       - receives the cell along X
//           cell_y       - receives the cell along Y
// Returns:  true when a walkable cell lies within the search radius.
// Reads:    world.cell.block_type
// Writes:   cell_x, cell_y
// ----------------------------------------------------------------------------
static int
navigation_find_ground(const World *world,
                       const f32 position_x,
                       const f32 position_y,
                       const s32 floor_number,
                       s32 *cell_x,
                       s32 *cell_y)
{
    const s32 center_x = (s32)f32_floor(position_x);
    const s32 center_y = (s32)f32_floor(position_y);
    f32 best = f32_infinity();

    for (s32 y = center_y - NAVIGATION_START_SEARCH_RADIUS;
         y <= center_y + NAVIGATION_START_SEARCH_RADIUS;
         ++y)
    {
        for (s32 x = center_x - NAVIGATION_START_SEARCH_RADIUS;
             x <= center_x + NAVIGATION_START_SEARCH_RADIUS;
             ++x)
        {
            if (world_is_standable(world, x, y, floor_number))
            {
                const f32 distance = navigation_distance(position_x,
                                                         position_y,
                                                         (f32)x + 0.5f,
                                                         (f32)y + 0.5f);

                if (distance < best)
                {
                    best = distance;
                    *cell_x = x;
                    *cell_y = y;
                }
            }
        }
    }

    return best < f32_infinity();
}

// ----------------------------------------------------------------------------
// Function: navigation_line_is_clear
// Purpose:  Tests whether an agent-sized collider can walk in a straight line
//           between two points, staying over walkable cells the whole way.
// Params:   world        - the world to test
//           search       - scratch storage that counts the work done
//           floor_number - floor of the line
//           from_x       - start along X
//           from_y       - start along Y
//           to_x         - end along X
//           to_y         - end along Y
// Returns:  true when every sample of the collider's corners is walkable.
// Reads:    world.cell.block_type
// Writes:   search.work_count
// ----------------------------------------------------------------------------
static int
navigation_line_is_clear(const World *world,
                         NavigationSearch *search,
                         const s32 floor_number,
                         const f32 from_x,
                         const f32 from_y,
                         const f32 to_x,
                         const f32 to_y)
{
    const f32 distance = navigation_distance(from_x, from_y, to_x, to_y);
    const s32 sample_count = (s32)f32_ceil(distance / NAVIGATION_LINE_SAMPLE_STEP) + 1;

    for (s32 sample = 0; sample <= sample_count; ++sample)
    {
        const f32 t = (f32)sample / (f32)sample_count;
        const f32 x = from_x + (to_x - from_x) * t;
        const f32 y = from_y + (to_y - from_y) * t;

        ++search->work_count;

        for (s32 corner = 0; corner < 4; ++corner)
        {
            const f32 corner_x = x + ((corner & 1) != 0 ? WALK_RADIUS : -WALK_RADIUS);
            const f32 corner_y = y + ((corner & 2) != 0 ? WALK_RADIUS : -WALK_RADIUS);

            const s32 is_standable =
                world_is_standable(world,
                                   (s32)f32_floor(corner_x),
                                   (s32)f32_floor(corner_y),
                                   floor_number);
            
            if (!is_standable)
            {
                return false;
            }
        }
    }

    return true;
}

// ----------------------------------------------------------------------------
// Function: navigation_append_waypoint
// Purpose:  Appends one waypoint to a route.
// Params:   path         - path table to extend
//           path_row     - row of the route
//           x            - waypoint along X
//           y            - waypoint along Y
//           floor_number - floor of the waypoint
//           kind         - how the waypoint is reached
// Returns:  false when the route already holds PATH_WAYPOINT_CAPACITY waypoints.
// Reads:    path.waypoint_count
// Writes:   path: waypoint columns, waypoint_count
// ----------------------------------------------------------------------------
static int
navigation_append_waypoint(PathTable *path,
                           const s32 path_row,
                           const f32 x,
                           const f32 y,
                           const s32 floor_number,
                           const WaypointKind kind)
{
    const s32 count = path->waypoint_count[path_row];
    const s32 offset = path_row * PATH_WAYPOINT_CAPACITY + count;

    if (count >= PATH_WAYPOINT_CAPACITY)
    {
        return false;
    }

    path->waypoint[0][offset] = x;
    path->waypoint[1][offset] = y;
    path->waypoint_floor[offset] = floor_number;
    path->waypoint_kind[offset] = (u8)kind;
    path->waypoint_count[path_row] = count + 1;

    return true;
}

// ----------------------------------------------------------------------------
// Function: navigation_append_detour
// Purpose:  Appends the walk around an obstacle: a grid search over walkable
//           cells near the area, shortened by removing every cell a straight
//           line can skip.
// Params:   world        - the world to walk through
//           search       - scratch storage of the search
//           path         - path table to extend
//           path_row     - row of the route
//           floor_number - floor of the walk
//           from_x       - start along X
//           from_y       - start along Y
//           to_x         - target along X
//           to_y         - target along Y
// Returns:  true when a walk was found and fits the route.
// Reads:    world.area, world.cell.block_type
// Writes:   search; path: waypoint columns, waypoint_count
// ----------------------------------------------------------------------------
static int
navigation_append_detour(const World *world,
                         NavigationSearch *search,
                         PathTable *path,
                         const s32 path_row,
                         const s32 floor_number,
                         const f32 from_x,
                         const f32 from_y,
                         const f32 to_x,
                         const f32 to_y)
{
    const s32 target_x = (s32)f32_floor(to_x);
    const s32 target_y = (s32)f32_floor(to_y);
    int found = false;
    s32 route_length = 0;
    f32 anchor_x = from_x;
    f32 anchor_y = from_y;

    s32 start_x;
    s32 start_y;
    if (!navigation_find_ground(world, from_x, from_y, floor_number, &start_x, &start_y))
    {
        return false;
    }

    // The search stays near the areas it starts and ends in. The target can lie just
    // across a border, and the way to it can lead right around something built there.
    s32 min_x = s32_min(start_x, target_x);
    s32 min_y = s32_min(start_y, target_y);
    s32 max_x = s32_max(start_x, target_x);
    s32 max_y = s32_max(start_y, target_y);

    s32 area_row = world_find_area(world, start_x, start_y, floor_number);

    if (area_row != TABLE_ROW_NONE)
    {
        const IBounds2 bounds = area_table_get_bounds(&world->area, area_row);

        min_x = s32_min(min_x, bounds.min.x);
        min_y = s32_min(min_y, bounds.min.y);
        max_x = s32_max(max_x, bounds.max.x - 1);
        max_y = s32_max(max_y, bounds.max.y - 1);
    }

    area_row = world_find_area(world, target_x, target_y, floor_number);

    if (area_row != TABLE_ROW_NONE)
    {
        const IBounds2 bounds = area_table_get_bounds(&world->area, area_row);

        min_x = s32_min(min_x, bounds.min.x);
        min_y = s32_min(min_y, bounds.min.y);
        max_x = s32_max(max_x, bounds.max.x - 1);
        max_y = s32_max(max_y, bounds.max.y - 1);
    }

    min_x -= NAVIGATION_LEG_BOUNDS_MARGIN;
    min_y -= NAVIGATION_LEG_BOUNDS_MARGIN;
    max_x += NAVIGATION_LEG_BOUNDS_MARGIN;
    max_y += NAVIGATION_LEG_BOUNDS_MARGIN;

    s32 start_cell = start_x + start_y * WORLD_SIZE_IN_CELLS;
    s32 target_cell = target_x + target_y * WORLD_SIZE_IN_CELLS;

    ++search->grid_stamp_value;
    search->heap_count = 0;

    search->grid_stamp[start_cell] = search->grid_stamp_value;
    search->grid_g[start_cell] = 0;
    search->grid_parent[start_cell] = -1;

    navigation_heap_push(search,
                         (f32)navigation_cell_distance(target_x, target_y, start_x, start_y),
                         0.0f,
                         start_cell);

    while (search->heap_count > 0)
    {
        f32 g;
        s32 cell;
        navigation_heap_pop(search, &g, &cell);

        if ((s32)g > search->grid_g[cell])
        {
            continue;
        }

        ++search->work_count;

        if (cell == target_cell)
        {
            found = true;
            break;
        }

        s32 cell_x = cell % WORLD_SIZE_IN_CELLS;
        s32 cell_y = cell / WORLD_SIZE_IN_CELLS;

        for (s32 direction = 0; direction < DIRECTION_UP; ++direction)
        {
            const s32 next_x = cell_x + DIRECTION_NORMAL[direction][AXIS_X];
            const s32 next_y = cell_y + DIRECTION_NORMAL[direction][AXIS_Y];
            const s32 next_g = (s32)g + 1;

            if (next_x < min_x || next_x > max_x || next_y < min_y || next_y > max_y ||
                !world_is_standable(world, next_x, next_y, floor_number))
            {
                continue;
            }

            s32 next_cell = next_x + next_y * WORLD_SIZE_IN_CELLS;

            const s32 should_skip =
                search->grid_stamp[next_cell] == search->grid_stamp_value &&
                search->grid_g[next_cell] <= next_g;
            
            if (should_skip)
            {
                continue;
            }

            search->grid_stamp[next_cell] = search->grid_stamp_value;
            search->grid_g[next_cell] = next_g;
            search->grid_parent[next_cell] = cell;

            const s32 cell_distance = navigation_cell_distance(target_x, target_y, next_x, next_y);
            
            navigation_heap_push(search,
                                 (f32)(next_g + cell_distance),
                                 (f32)next_g,
                                 next_cell);
        }
    }

    if (!found)
    {
        return false;
    }

    s32 walk;
    for (walk = target_cell; walk != -1; walk = search->grid_parent[walk])
    {
        ++route_length;
    }

    walk = target_cell;

    s32 next;
    for (next = route_length - 1; next >= 0; --next)
    {
        search->grid_route[next] = walk;
        walk = search->grid_parent[walk];
    }

    // Keep the farthest cell each straight line can reach. The first cell's
    // center is always kept: the actor stands in or next to that cell.
    next = 0;

    while (next < route_length)
    {
        s32 reach = next;

        for (s32 candidate = next + 1; candidate < route_length; ++candidate)
        {
            const f32 x = (f32)(search->grid_route[candidate] % WORLD_SIZE_IN_CELLS) + 0.5f;
            const f32 y = (f32)(search->grid_route[candidate] / WORLD_SIZE_IN_CELLS) + 0.5f;

            if (!navigation_line_is_clear(world, search, floor_number, anchor_x, anchor_y, x, y))
            {
                break;
            }

            reach = candidate;
        }

        anchor_x = (f32)(search->grid_route[reach] % WORLD_SIZE_IN_CELLS) + 0.5f;
        anchor_y = (f32)(search->grid_route[reach] / WORLD_SIZE_IN_CELLS) + 0.5f;

        const s32 waypoint_appended =
            navigation_append_waypoint(path,
                                       path_row,
                                       anchor_x,
                                       anchor_y,
                                       floor_number,
                                       WAYPOINT_KIND_WALK);
        
        if (!waypoint_appended)
        {
            return false;
        }

        next = reach + 1;
    }

    // The route ends at the center of the target's cell, and the target may
    // lie off-center within it.
    return navigation_append_waypoint(path, path_row, to_x, to_y, floor_number, WAYPOINT_KIND_WALK);
}

// ----------------------------------------------------------------------------
// Function: navigation_link_is_open
// Purpose:  Tests whether a link is an open border: one a route may cross
//           anywhere, because no doorway or vertical link fixes the place.
// Params:   world    - the world to read
//           link_row - row of the link
// Returns:  true for a walk link between two areas neither of which is a room.
// Reads:    world.link, world.area
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
navigation_link_is_open(const World *world,
                        const s32 link_row)
{
    const LinkTable *link = &world->link;

    const s32 area_1_row = area_table_find_row(&world->area, link->area_1_id[link_row]);
    const s32 area_2_row = area_table_find_row(&world->area, link->area_2_id[link_row]);

    return (
        link->link_type[link_row] == LINK_TYPE_WALK &&
        world->area.area_type[area_1_row] != AREA_TYPE_ROOM &&
        world->area.area_type[area_2_row] != AREA_TYPE_ROOM
    );
}

// ----------------------------------------------------------------------------
// Function: navigation_door_crossing
// Purpose:  Finds the two points an actor passes through a doorway on: lined up
//           with the opening, one cell either side of its two cell depth.
// Params:   world    - the world to read
//           link_row - row of the doorway's link
//           area_id  - area being entered
//           entry_x  - receives the near side along X
//           entry_y  - receives the near side along Y
//           exit_x   - receives the far side along X
//           exit_y   - receives the far side along Y
// Returns:  nothing
// Reads:    world.area, world.link
// Writes:   entry_x, entry_y, exit_x, exit_y
// ----------------------------------------------------------------------------
static void
navigation_door_crossing(const World *world,
                         const s32 link_row,
                         const s32 area_id,
                         f32 *entry_x,
                         f32 *entry_y,
                         f32 *exit_x,
                         f32 *exit_y)
{
    const LinkTable *link = &world->link;
    const s32 axis = link->axis[link_row];
    const s32 entered_row = area_table_find_row(&world->area, area_id);
    const s32 across = axis == AXIS_X ? AXIS_Y : AXIS_X;
    const s32 boundary = link->position[across][link_row];
    const int is_increasing = world->area.bounds_min[across][entered_row] == boundary + 1;
    const f32 low = (f32)boundary - 0.5f;
    const f32 high = (f32)boundary + 2.5f;
    const f32 along = (f32)link->position[axis][link_row] + 0.5f;

    if (axis == AXIS_X)
    {
        *entry_x = along;
        *exit_x = along;
        *entry_y = is_increasing ? low : high;
        *exit_y = is_increasing ? high : low;
    }
    else
    {
        *entry_y = along;
        *exit_y = along;
        *entry_x = is_increasing ? low : high;
        *exit_x = is_increasing ? high : low;
    }
}

// ----------------------------------------------------------------------------
// Function: navigation_gate_point
// Purpose:  Finds the point a route aims for at one position of its corridor:
//           the goal, a doorway's near side, a vertical link's column, or the
//           middle of an open border.
// Params:   world    - the world to read
//           path     - path table to read
//           path_row - row of the route
//           position - position in the corridor; corridor_count means the goal
//           x        - receives the point along X
//           y        - receives the point along Y
// Returns:  nothing
// Reads:    world.area, world.link; path goal and corridor
// Writes:   x, y
// ----------------------------------------------------------------------------
static void
navigation_gate_point(const World *world,
                      const PathTable *path,
                      const s32 path_row,
                      const s32 position,
                      f32 *x,
                      f32 *y)
{
    const s32 offset = path_row * PATH_CORRIDOR_CAPACITY + position;

    if (position == path->corridor_count[path_row])
    {
        *x = (f32)path->goal_x[path_row] + 0.5f;
        *y = (f32)path->goal_y[path_row] + 0.5f;
        return;
    }

    s32 link_row = link_table_find_row(&world->link, path->corridor_link_id[offset]);

    if (world->link.link_type[link_row] == LINK_TYPE_WALK &&
        !navigation_link_is_open(world, link_row))
    {
        f32 exit_x;
        f32 exit_y;
        navigation_door_crossing(world,
                                 link_row,
                                 path->corridor_area_id[offset],
                                 x,
                                 y,
                                 &exit_x,
                                 &exit_y);
    }
    else
    {
        navigation_link_middle(&world->link, link_row, x, y);
    }
}

// ----------------------------------------------------------------------------
// Function: navigation_build_waypoints
// Purpose:  Turns a corridor of links into the waypoints the actor will really
//           walk. Doorways, vertical links and the goal are fixed places the
//           route must pass; open borders are not. From each point the route
//           aims for the farthest gate up to the next fixed place that a
//           straight line can reach, so open floor collapses into one straight
//           line however many areas it crosses. Where no straight line reaches
//           even the next gate, a detour goes around the obstacle.
// Params:   world       - the world to walk through
//           search      - scratch storage of the search
//           path        - path table to fill
//           path_row    - row of the route, with its corridor filled in
//           start_x     - position of the actor along X
//           start_y     - position of the actor along Y
//           start_floor - floor of the actor
// Returns:  true when every part of the route could be walked and it fits.
// Reads:    world.area, world.link, world.cell.block_type; path corridor, goal
// Writes:   search; path: waypoint columns, waypoint_count, waypoint_index
// ----------------------------------------------------------------------------
static int
navigation_build_waypoints(const World *world,
                           NavigationSearch *search,
                           PathTable *path,
                           const s32 path_row,
                           const f32 start_x,
                           const f32 start_y,
                           const s32 start_floor)
{
    const s32 corridor_count = path->corridor_count[path_row];
    f32 x = start_x;
    f32 y = start_y;
    s32 floor_number = start_floor;
    s32 position = 0;

    path->waypoint_count[path_row] = 0;
    path->waypoint_index[path_row] = 0;

    while (position <= corridor_count)
    {
        s32 fixed = position;
        s32 reached = TABLE_ROW_NONE;
        f32 gate_x = x;
        f32 gate_y = y;

        while (fixed < corridor_count &&
               navigation_link_is_open(
                   world,
                   link_table_find_row(
                       &world->link,
                       path->corridor_link_id[path_row * PATH_CORRIDOR_CAPACITY + fixed])))
        {
            ++fixed;
        }

        for (s32 gate = fixed; gate >= position; --gate)
        {
            navigation_gate_point(world, path, path_row, gate, &gate_x, &gate_y);

            if (navigation_line_is_clear(world, search, floor_number, x, y, gate_x, gate_y))
            {
                reached = gate;
                break;
            }
        }

        if (reached != TABLE_ROW_NONE)
        {
            // Consecutive floor changes start and end at the same point.
            if (navigation_distance(x, y, gate_x, gate_y) > NAVIGATION_WAYPOINT_TOLERANCE &&
                !navigation_append_waypoint(
                    path,
                    path_row,
                    gate_x,
                    gate_y,
                    floor_number,
                    WAYPOINT_KIND_WALK))
            {
                return false;
            }
        }
        else
        {
            reached = position;

            navigation_gate_point(world, path, path_row, reached, &gate_x, &gate_y);

            if (!navigation_append_detour(
                    world,
                    search,
                    path,
                    path_row,
                    floor_number,
                    x,
                    y,
                    gate_x,
                    gate_y))
            {
                return false;
            }
        }

        x = gate_x;
        y = gate_y;

        if (reached < corridor_count)
        {
            const s32 offset = path_row * PATH_CORRIDOR_CAPACITY + reached;
            const s32 link_row = link_table_find_row(&world->link, path->corridor_link_id[offset]);

            if (world->link.link_type[link_row] == LINK_TYPE_VERTICAL)
            {
                floor_number = world->area.floor_number[
                    area_table_find_row(&world->area, path->corridor_area_id[offset])];

                if (!navigation_append_waypoint(
                        path,
                        path_row,
                        x,
                        y,
                        floor_number,
                        WAYPOINT_KIND_CLIMB))
                {
                    return false;
                }
            }
            else if (!navigation_link_is_open(world, link_row))
            {
                f32 entry_x;
                f32 entry_y;
                navigation_door_crossing(
                    world,
                    link_row,
                    path->corridor_area_id[offset],
                    &entry_x,
                    &entry_y,
                    &x,
                    &y);

                if (!navigation_append_waypoint(
                        path,
                        path_row,
                        x,
                        y,
                        floor_number,
                        WAYPOINT_KIND_WALK))
                {
                    return false;
                }
            }
        }

        position = reached + 1;
    }

    return true;
}

// ----------------------------------------------------------------------------
// Function: navigation_run_search
// Purpose:  Runs one corridor search: A* over directed links, from the actor's
//           position to its goal cell, then turns the corridor into waypoints
//           and stores both in the path row.
// Params:   world      - the world to search
//           population - population database
//           path_row   - row of the route being requested
// Returns:  The number of search nodes expanded.
// Reads:    world.area, world.link and their indexes, world.cell.block_type;
//           actor.position; path goal
// Writes:   population.search; path: status, stage, corridor and waypoints
// ----------------------------------------------------------------------------
static s32
navigation_run_search(const World *world,
                      Population *population,
                      const s32 path_row)
{
    NavigationSearch *search = &population->search;
    PathTable *path = &population->path;
    const AreaTable *area = &world->area;
    const LinkTable *link = &world->link;
    const s32 actor_row = actor_table_find_row(&population->actor, path->actor_id[path_row]);
    const f32 start_x = population->actor.position[AXIS_X][actor_row];
    const f32 start_y = population->actor.position[AXIS_Y][actor_row];
    const s32 start_floor = world_get_floor(
        (s32)f32_floor(population->actor.position[AXIS_Z][actor_row]));
    const s32 goal_floor = path->goal_floor[path_row];
    const f32 goal_x = (f32)path->goal_x[path_row] + 0.5f;
    const f32 goal_y = (f32)path->goal_y[path_row] + 0.5f;
    s32 expansion_count = 0;

    navigation_search_prepare(world, search);

    s32 goal_state = search->state_count;

    path->status[path_row] = (u8)PATH_STATUS_UNREACHABLE;

    s32 start_cell_x;
    s32 start_cell_y;
    if (goal_floor < 0 || goal_floor >= FLOOR_COUNT ||
        start_floor < 0 || start_floor >= FLOOR_COUNT ||
        !world_is_standable(world, path->goal_x[path_row], path->goal_y[path_row], goal_floor) ||
        !navigation_find_ground(world, start_x, start_y, start_floor, &start_cell_x, &start_cell_y))
    {
        return 0;
    }

    s32 start_area_row = world_find_area(world, start_cell_x, start_cell_y, start_floor);
    s32 goal_area_row = world_find_area(
        world,
        path->goal_x[path_row],
        path->goal_y[path_row],
        goal_floor);

    if (start_area_row == TABLE_ROW_NONE || goal_area_row == TABLE_ROW_NONE)
    {
        return 0;
    }

    ++search->state_stamp_value;
    search->heap_count = 0;

    if (start_area_row == goal_area_row)
    {
        path->corridor_count[path_row] = 0;
        path->stage[path_row] = (u8)PATH_STAGE_WALK;

        if (navigation_build_waypoints(
                world,
                search,
                path,
                path_row,
                start_x,
                start_y,
                start_floor))
        {
            path->status[path_row] = (u8)PATH_STATUS_READY;
        }

        return 0;
    }

    s32 link_count;
    const s32 *link_rows = area_link_index_get_rows(
        &world->area_link_index,
        area,
        link,
        start_area_row,
        &link_count);

    for (s32 index = 0; index < link_count; ++index)
    {
        const s32 link_row = link_rows[index];
        const s32 state =
            2 * link_row + (search->state_area_row[2 * link_row] == start_area_row ? 1 : 0);

        // A link whose crossing cannot be walked now, where something is being built
        // across it or has been left on it, leads nowhere.
        if (!world_link_is_walkable(world, link_row))
        {
            continue;
        }

        const s32 next_floor = area->floor_number[search->state_area_row[state]];
        const s32 floor_delta = next_floor > goal_floor
            ? next_floor - goal_floor
            : goal_floor - next_floor;
        const f32 cost =
            navigation_distance(start_x, start_y, search->state_x[state], search->state_y[state]) +
            (link->link_type[link_row] == LINK_TYPE_VERTICAL ? NAVIGATION_FLOOR_COST : 0.0f);

        navigation_search_relax(
            search, state, -1, cost,
            navigation_distance(search->state_x[state], search->state_y[state], goal_x, goal_y) +
                (f32)floor_delta * NAVIGATION_FLOOR_COST
        );
    }

    while (search->heap_count > 0)
    {
        f32 g;
        s32 state;
        navigation_heap_pop(search, &g, &state);

        if (g > search->state_g[state])
        {
            continue;
        }

        ++expansion_count;

        if (state == goal_state)
        {
            s32 route_length = 0;
            s32 walk = search->state_parent[goal_state];

            while (walk != -1)
            {
                ++route_length;
                walk = search->state_parent[walk];
            }

            if (route_length > PATH_CORRIDOR_CAPACITY)
            {
                return expansion_count;
            }

            walk = search->state_parent[goal_state];

            for (s32 position = route_length - 1; position >= 0; --position)
            {
                path->corridor_link_id[path_row * PATH_CORRIDOR_CAPACITY + position] =
                    link->link_id[walk / 2];
                path->corridor_area_id[path_row * PATH_CORRIDOR_CAPACITY + position] =
                    area->area_id[search->state_area_row[walk]];
                walk = search->state_parent[walk];
            }

            path->corridor_count[path_row] = route_length;
            path->stage[path_row] = (u8)PATH_STAGE_WALK;

            if (navigation_build_waypoints(
                    world,
                    search,
                    path,
                    path_row,
                    start_x,
                    start_y,
                    start_floor))
            {
                path->status[path_row] = (u8)PATH_STATUS_READY;
            }

            return expansion_count;
        }

        s32 area_row = search->state_area_row[state];

        if (area_row == goal_area_row)
        {
            navigation_search_relax(
                search,
                goal_state,
                state,
                g + navigation_distance(
                    search->state_x[state],
                    search->state_y[state],
                    goal_x,
                    goal_y),
                0.0f);
        }

        link_rows = area_link_index_get_rows(
            &world->area_link_index,
            area,
            link,
            area_row,
            &link_count);

        for (s32 index = 0; index < link_count; ++index)
        {
            const s32 link_row = link_rows[index];
            const s32 next_state =
                2 * link_row + (search->state_area_row[2 * link_row] == area_row ? 1 : 0);

            if (link_row != state / 2 && world_link_is_walkable(world, link_row))
            {
                const s32 next_floor = area->floor_number[search->state_area_row[next_state]];
                const s32 floor_delta = next_floor > goal_floor
                    ? next_floor - goal_floor
                    : goal_floor - next_floor;
                const f32 cost =
                    g + navigation_distance(
                        search->state_x[state],
                        search->state_y[state],
                        search->state_x[next_state],
                        search->state_y[next_state]) +
                    (link->link_type[link_row] == LINK_TYPE_VERTICAL
                        ? NAVIGATION_FLOOR_COST
                        : 0.0f);

                navigation_search_relax(
                    search,
                    next_state,
                    state,
                    cost,
                    navigation_distance(
                        search->state_x[next_state],
                        search->state_y[next_state],
                        goal_x,
                        goal_y) +
                        (f32)floor_delta * NAVIGATION_FLOOR_COST);
            }
        }
    }

    return expansion_count;
}

// Documented in src/app/navigation.h.
void
navigation_request(Population *population,
                   const s32 actor_id,
                   const s32 goal_x,
                   const s32 goal_y,
                   const s32 goal_floor)
{
    PathTable *path = &population->path;
    const s32 row = path_table_find_row(path, actor_id);

    assert(row != TABLE_ROW_NONE);

    path->goal_x[row] = goal_x;
    path->goal_y[row] = goal_y;
    path->goal_floor[row] = goal_floor;
    path->replan_count[row] = 0;

    // A floor change finishes first; the follower then sees the new goal
    // through this mark when the actor lands.
    if (path->status[row] == PATH_STATUS_READY && path->stage[row] == PATH_STAGE_CLIMB)
    {
        path->corridor_count[row] = TABLE_ROW_NONE;
        return;
    }

    path->status[row] = (u8)PATH_STATUS_PENDING;
    path->stage[row] = (u8)PATH_STAGE_WALK;
    path->waypoint_count[row] = 0;
    path->waypoint_index[row] = 0;
    path->stuck_step[row] = 0;
}

// Documented in src/app/navigation.h.
void
navigation_stop(Population *population,
                const s32 actor_id)
{
    PathTable *path = &population->path;
    const s32 row = path_table_find_row(path, actor_id);

    assert(row != TABLE_ROW_NONE);

    if (path->status[row] == PATH_STATUS_READY && path->stage[row] == PATH_STAGE_CLIMB)
    {
        return;
    }

    path->status[row] = (u8)PATH_STATUS_IDLE;
    path->waypoint_count[row] = 0;
    path->waypoint_index[row] = 0;
    path->stuck_step[row] = 0;
}

// Documented in src/app/navigation.h.
void
navigation_update(const World *world,
                  Population *population,
                  const s32 expansion_budget)
{
    PathTable *path = &population->path;
    s32 spent = 0;
    s32 visited;

    for (visited = 0; visited < path->row_count && spent < expansion_budget; ++visited)
    {
        const s32 row = (population->search.cursor + visited) % path->row_count;

        if (path->status[row] == PATH_STATUS_PENDING)
        {
            // One unit per search keeps even trivial searches accountable.
            population->search.work_count = 0;
            spent +=
                navigation_run_search(world, population, row) +
                population->search.work_count +
                1;
            path->failed_count += path->status[row] == PATH_STATUS_UNREACHABLE;
        }
    }

    if (path->row_count > 0)
    {
        population->search.cursor = (population->search.cursor + visited) % path->row_count;
    }
}

// ----------------------------------------------------------------------------
// Function: navigation_fail
// Purpose:  Reacts to a route that cannot be continued: asks for a new search
//           from where the actor stands, or gives the goal up when too many
//           searches for this request have already failed.
// Params:   path     - path table to update
//           path_row - row of the route
// Returns:  nothing
// Reads:    path.replan_count
// Writes:   path: status, stage, replan_count, waypoint_count, waypoint_index,
//           stuck_step, failed_count
// ----------------------------------------------------------------------------
static void
navigation_fail(PathTable *path,
                const s32 path_row)
{
    ++path->replan_count[path_row];

    path->status[path_row] = (u8)(
        path->replan_count[path_row] > NAVIGATION_REPLAN_MAX
            ? PATH_STATUS_UNREACHABLE
            : PATH_STATUS_PENDING);
    path->failed_count += path->status[path_row] == PATH_STATUS_UNREACHABLE;
    path->stage[path_row] = (u8)PATH_STAGE_WALK;
    path->waypoint_count[path_row] = 0;
    path->waypoint_index[path_row] = 0;
    path->stuck_step[path_row] = 0;
}

// ----------------------------------------------------------------------------
// Function: navigation_update_climb
// Purpose:  Advances an actor one simulation step along a vertical link: a
//           straight interpolation between two floor levels, ending with the
//           actor standing on the new floor.
// Params:   population - population database
//           path_row   - row of the route
//           actor_row  - row of the actor
// Returns:  nothing
// Reads:    path: climb_step_count, climb_from_floor, climb_to_floor;
//           actor.collider_radius
// Writes:   path: climb_step, stage, waypoint_index, status, stuck_step,
//           stuck_position; actor.position[AXIS_Z], actor.is_kinematic
// ----------------------------------------------------------------------------
static void
navigation_update_climb(Population *population,
                        const s32 path_row,
                        const s32 actor_row)
{
    PathTable *path = &population->path;
    ActorTable *actor = &population->actor;
    const s32 step = ++path->climb_step[path_row];
    const s32 step_count = path->climb_step_count[path_row];
    const s32 from_floor = path->climb_from_floor[path_row];
    const s32 to_floor = path->climb_to_floor[path_row];
    const f32 floor_position =
        (f32)from_floor + (f32)(to_floor - from_floor) * ((f32)step / (f32)step_count);

    actor->position[AXIS_Z][actor_row] =
        floor_position * (f32)FLOOR_SIZE_Z + 1.0f + actor->collider_radius[AXIS_Z][actor_row];

    if (step < step_count)
    {
        return;
    }

    actor->is_kinematic[actor_row] = 0;

    path->stage[path_row] = (u8)PATH_STAGE_WALK;
    path->stuck_step[path_row] = 0;
    path->stuck_position[0][path_row] = actor->position[AXIS_X][actor_row];
    path->stuck_position[1][path_row] = actor->position[AXIS_Y][actor_row];

    // navigation_request leaves this mark when a new goal arrived during the
    // floor change; the route now restarts from the floor the actor landed on.
    if (path->corridor_count[path_row] == TABLE_ROW_NONE)
    {
        path->status[path_row] = (u8)PATH_STATUS_PENDING;
        path->waypoint_count[path_row] = 0;
        path->waypoint_index[path_row] = 0;
    }
    else
    {
        ++path->waypoint_index[path_row];
    }
}

// ----------------------------------------------------------------------------
// Function: navigation_begin_climb
// Purpose:  Starts a floor change: the actor stops, stands exactly in the link's
//           column and leaves physics until it lands. The change takes as long as
//           walking the height of a floor, so each cell climbed takes as long as
//           each cell walked.
// Params:   population - population database
//           path_row   - row of the route
//           actor_row  - row of the actor
//           offset     - position of the climb waypoint in the waypoint columns
// Returns:  nothing
// Reads:    path waypoint columns; actor.move_speed, actor.position[AXIS_Z]
// Writes:   path: stage and climb columns; actor.is_kinematic, actor.velocity,
//           actor.position[AXIS_X], actor.position[AXIS_Y]
// ----------------------------------------------------------------------------
static void
navigation_begin_climb(Population *population,
                       const s32 path_row,
                       const s32 actor_row,
                       const s32 offset)
{
    PathTable *path = &population->path;
    ActorTable *actor = &population->actor;

    path->stage[path_row] = (u8)PATH_STAGE_CLIMB;
    path->climb_step[path_row] = 0;
    path->climb_step_count[path_row] = s32_max(
        1,
        (s32)f32_ceil(
            (f32)FLOOR_SIZE_Z /
            (actor->move_speed[actor_row] * actor->strength[actor_row] * FIXED_FRAME_TIME_32)));
    path->climb_from_floor[path_row] = world_get_floor(
        (s32)f32_floor(actor->position[AXIS_Z][actor_row]));
    path->climb_to_floor[path_row] = path->waypoint_floor[offset];

    actor->is_kinematic[actor_row] = 1;
    actor->velocity[AXIS_X][actor_row] = 0.0f;
    actor->velocity[AXIS_Y][actor_row] = 0.0f;
    actor->velocity[AXIS_Z][actor_row] = 0.0f;
    actor->position[AXIS_X][actor_row] = path->waypoint[0][offset];
    actor->position[AXIS_Y][actor_row] = path->waypoint[1][offset];
}

// Documented in src/app/navigation.h.
void
navigation_follow(Population *population)
{
    PathTable *path = &population->path;
    ActorTable *actor = &population->actor;

    for (s32 row = 0; row < path->row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, path->actor_id[row]);
        s32 offset = TABLE_ROW_NONE;

        assert(actor_row != TABLE_ROW_NONE);

        if (path->status[row] == PATH_STATUS_READY && path->stage[row] == PATH_STAGE_CLIMB)
        {
            navigation_update_climb(population, row, actor_row);
            continue;
        }

        // An actor without a route stands still, and one still falling into
        // the world waits until it lands. The dead go nowhere.
        if (path->status[row] != PATH_STATUS_READY ||
            !actor->is_grounded[actor_row] ||
            actor->condition[actor_row] != ACTOR_CONDITION_ALIVE)
        {
            actor->velocity[AXIS_X][actor_row] = 0.0f;
            actor->velocity[AXIS_Y][actor_row] = 0.0f;
            continue;
        }

        f32 x = actor->position[AXIS_X][actor_row];
        f32 y = actor->position[AXIS_Y][actor_row];

        while (path->waypoint_index[row] < path->waypoint_count[row])
        {
            const s32 candidate = row * PATH_WAYPOINT_CAPACITY + path->waypoint_index[row];

            if (path->waypoint_kind[candidate] == WAYPOINT_KIND_CLIMB ||
                navigation_distance(
                    x,
                    y,
                    path->waypoint[0][candidate],
                    path->waypoint[1][candidate]) > NAVIGATION_WAYPOINT_TOLERANCE)
            {
                offset = candidate;
                break;
            }

            ++path->waypoint_index[row];

            // Reaching a waypoint is progress. Without this, an agent walking back the
            // way it came can return to where it was last measured and look stuck.
            path->stuck_step[row] = 0;
            path->stuck_position[0][row] = x;
            path->stuck_position[1][row] = y;
        }

        if (offset == TABLE_ROW_NONE)
        {
            path->status[row] = (u8)PATH_STATUS_IDLE;
            path->replan_count[row] = 0;
            ++path->finished_count;

            actor->velocity[AXIS_X][actor_row] = 0.0f;
            actor->velocity[AXIS_Y][actor_row] = 0.0f;
            continue;
        }

        if (path->waypoint_kind[offset] == WAYPOINT_KIND_CLIMB)
        {
            navigation_begin_climb(population, row, actor_row, offset);
            continue;
        }

        {
            const f32 dx = path->waypoint[0][offset] - x;
            const f32 dy = path->waypoint[1][offset] - y;
            const f32 distance = f32_square_root(dx * dx + dy * dy);
            const f32 speed = f32_min(
                actor->move_speed[actor_row] * actor->strength[actor_row],
                distance / FIXED_FRAME_TIME_32);
            f32 yaw = f32_to_degrees(f32_atan2(dy, dx));

            if (yaw < 0.0f)
            {
                yaw += 360.0f;
            }

            actor->velocity[AXIS_X][actor_row] = dx / distance * speed;
            actor->velocity[AXIS_Y][actor_row] = dy / distance * speed;
            actor->rotation_target[AXIS_Z][actor_row] = yaw;
        }

        if (++path->stuck_step[row] >= NAVIGATION_STUCK_CHECK_STEPS)
        {
            const f32 moved = navigation_distance(
                x,
                y,
                path->stuck_position[0][row],
                path->stuck_position[1][row]);

            path->stuck_step[row] = 0;
            path->stuck_position[0][row] = x;
            path->stuck_position[1][row] = y;

            if (moved < NAVIGATION_STUCK_DISTANCE)
            {
                navigation_fail(path, row);
            }
        }
    }
}
