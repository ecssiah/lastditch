// ============================================================================
// File:    src/app/navigation.c
// Layer:   app
// Purpose: Implementation of the navigation system declared in
//          app/navigation.h.
// ============================================================================

#include "app/navigation.h"

#include <assert.h>
#include <string.h>

#include "app/agent.h"
#include "app/constants.h"
#include "app/population.h"
#include "app/world.h"

#include "core/geometry.h"

// Sets up the scratch storage of the searches, with room for searches over every link the world
// will ever have, taken from an arena.
void
navigation_search_init(NavigationSearch *search,
                       MemoryArena *arena,
                       const s32 link_capacity)
{
    memset(search, 0, sizeof(*search));

    // Two directed states per link, and the goal.
    search->state_capacity = 2 * link_capacity + 1;
    search->state_x = (f32 *)memory_arena_push(arena, sizeof(f32), search->state_capacity);
    search->state_y = (f32 *)memory_arena_push(arena, sizeof(f32), search->state_capacity);
    search->state_area_index = (s32 *)memory_arena_push(arena, sizeof(s32), search->state_capacity);
    search->state_g = (f32 *)memory_arena_push(arena, sizeof(f32), search->state_capacity);
    search->state_parent = (s32 *)memory_arena_push(arena, sizeof(s32), search->state_capacity);
    search->state_stamp = (u32 *)memory_arena_push(arena, sizeof(u32), search->state_capacity);

    search->heap_capacity = NAVIGATION_HEAP_CAPACITY;
    search->heap_key = (f32 *)memory_arena_push(arena, sizeof(f32), search->heap_capacity);
    search->heap_g = (f32 *)memory_arena_push(arena, sizeof(f32), search->heap_capacity);
    search->heap_id = (s32 *)memory_arena_push(arena, sizeof(s32), search->heap_capacity);

    search->grid_g = (s32 *)memory_arena_push(arena, sizeof(s32), WORLD_AREA_IN_CELLS);
    search->grid_parent = (s32 *)memory_arena_push(arena, sizeof(s32), WORLD_AREA_IN_CELLS);
    search->grid_stamp = (u32 *)memory_arena_push(arena, sizeof(u32), WORLD_AREA_IN_CELLS);
    search->grid_route = (s32 *)memory_arena_push(arena, sizeof(s32), WORLD_AREA_IN_CELLS);

    // No revision of the world matches, so the first search builds its states.
    search->area_revision = (u32)-1;
    search->link_revision = (u32)-1;
}

// Tolerances of the route follower. A doorway leaves an agent 0.1 cells to either side, so the
// waypoint tolerance must be smaller.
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

// Computes the number of grid steps between two cell columns. Returns the Manhattan distance.
static s32
navigation_cell_distance(const s32 ax,
                         const s32 ay,
                         const s32 bx,
                         const s32 by)
{
    return s32_max(ax, bx) - s32_min(ax, bx) + s32_max(ay, by) - s32_min(ay, by);
}

// Computes the distance between two points of the horizontal plane. Returns the distance.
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

// Adds an entry to the priority queue of the searches.
static void
navigation_heap_push(NavigationSearch *search,
                     const f32 key,
                     const f32 g,
                     const s32 id)
{
    memory_require_room("navigation heap", search->heap_count + 1, search->heap_capacity);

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

// Removes the entry with the lowest key from the priority queue.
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

// Computes the middle of a link in the horizontal plane: the center of a vertical link's column, or
// the middle of the two cells across a border.
void
navigation_link_middle(const Link *link,
                       f32 *x,
                       f32 *y)
{
    *x = (f32)link->position.x + 0.5f;
    *y = (f32)link->position.y + 0.5f;

    if (link->link_type == LINK_TYPE_WALK)
    {
        if (link->axis == AXIS_X)
        {
            *y += 0.5f;
        }
        else
        {
            *x += 0.5f;
        }
    }
}

// Rebuilds the derived link states of the corridor search when the area or link list has changed
// since they were built, and allocates the leg search storage on first use.
static void
navigation_search_prepare(const World *world,
                          NavigationSearch *search)
{
    const LinkList *link = &world->link;
    const s32 state_count = 2 * link->count;

    if (search->area_revision == world->area.revision &&
        search->link_revision == link->revision)
    {
        return;
    }

    memory_require_room("navigation states", state_count + 1, search->state_capacity);

    for (s32 row = 0; row < link->count; ++row)
    {
        f32 x;
        f32 y;
        navigation_link_middle(&link->link[row], &x, &y);

        // State 2 * row leads into area 2; state 2 * row + 1 into area 1.
        search->state_x[2 * row] = x;
        search->state_y[2 * row] = y;
        search->state_area_index[2 * row] = area_list_get_index(
            &world->area,
            area_list_find(&world->area, link->link[row].area_2_id));
        search->state_x[2 * row + 1] = x;
        search->state_y[2 * row + 1] = y;
        search->state_area_index[2 * row + 1] = area_list_get_index(
            &world->area,
            area_list_find(&world->area, link->link[row].area_1_id));
    }

    memset(search->state_stamp, 0, sizeof(u32) * (size_t)search->state_capacity);

    search->state_count = state_count;
    search->state_stamp_value = 0;
    search->area_revision = world->area.revision;
    search->link_revision = link->revision;
}

// Offers a corridor search a route to a state, and queues the state when the route is the best
// found so far.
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

// Finds the walkable cell nearest to a position on a floor. Returns true when a walkable cell lies
// within the search radius.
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

// Tests whether an agent-sized collider can walk in a straight line between two points, staying
// over walkable cells the whole way. Returns true when every sample of the collider's corners is
// walkable.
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

// Appends one waypoint to a route. Returns false when the route already holds
// PATH_WAYPOINT_CAPACITY waypoints.
static int
navigation_append_waypoint(Path *path,
                           const f32 x,
                           const f32 y,
                           const s32 floor_number,
                           const WaypointKind kind)
{
    const s32 count = path->waypoint_count;

    if (count >= PATH_WAYPOINT_CAPACITY)
    {
        return false;
    }

    path->waypoint_x[count] = x;
    path->waypoint_y[count] = y;
    path->waypoint_floor[count] = floor_number;
    path->waypoint_kind[count] = (u8)kind;
    path->waypoint_count = count + 1;

    return true;
}

// Appends the walk around an obstacle: a grid search over walkable cells near the area, shortened
// by removing every cell a straight line can skip. Returns true when a walk was found and fits the
// route.
static int
navigation_append_detour(const World *world,
                         NavigationSearch *search,
                         Path *path,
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

    const Area *area = world_find_area(world, start_x, start_y, floor_number);

    if (area != NULL)
    {
        const IBounds2 bounds = area->bounds;

        min_x = s32_min(min_x, bounds.min.x);
        min_y = s32_min(min_y, bounds.min.y);
        max_x = s32_max(max_x, bounds.max.x - 1);
        max_y = s32_max(max_y, bounds.max.y - 1);
    }

    area = world_find_area(world, target_x, target_y, floor_number);

    if (area != NULL)
    {
        const IBounds2 bounds = area->bounds;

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
    return navigation_append_waypoint(path, to_x, to_y, floor_number, WAYPOINT_KIND_WALK);
}

// Tests whether a link is an open border: one a route may cross anywhere, because no doorway or
// vertical link fixes the place. Returns true for a walk link between two areas neither of which is
// a room.
static int
navigation_link_is_open(const World *world,
                        const Link *link)
{
    const Area *area_1 = area_list_find(&world->area, link->area_1_id);
    const Area *area_2 = area_list_find(&world->area, link->area_2_id);

    return (
        link->link_type == LINK_TYPE_WALK &&
        area_1->area_type != AREA_TYPE_ROOM &&
        area_2->area_type != AREA_TYPE_ROOM
    );
}

// Finds the two points an actor passes through a doorway on: lined up with the opening, one cell
// either side of its two cell depth.
static void
navigation_door_crossing(const World *world,
                         const Link *link,
                         const s32 area_id,
                         f32 *entry_x,
                         f32 *entry_y,
                         f32 *exit_x,
                         f32 *exit_y)
{
    const Axis axis = link->axis;
    const Area *entered = area_list_find(&world->area, area_id);
    const int is_along_x = axis == AXIS_X;
    const s32 boundary = is_along_x ? link->position.y : link->position.x;
    const s32 entered_min = is_along_x ? entered->bounds.min.y : entered->bounds.min.x;
    const int is_increasing = entered_min == boundary + 1;
    const f32 low = (f32)boundary - 0.5f;
    const f32 high = (f32)boundary + 2.5f;
    const f32 along = (f32)(is_along_x ? link->position.x : link->position.y) + 0.5f;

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

// Finds the point a route aims for at one position of its corridor: the goal, a doorway's near
// side, a vertical link's column, or the middle of an open border.
static void
navigation_gate_point(const World *world,
                      const Path *path,
                      const s32 position,
                      f32 *x,
                      f32 *y)
{
    const s32 offset = position;

    if (position == path->corridor_count)
    {
        *x = (f32)path->goal_x + 0.5f;
        *y = (f32)path->goal_y + 0.5f;
        return;
    }

    const Link *link = link_list_find(&world->link, path->corridor_link_id[offset]);

    if (link->link_type == LINK_TYPE_WALK &&
        !navigation_link_is_open(world, link))
    {
        f32 exit_x;
        f32 exit_y;
        navigation_door_crossing(world,
                                 link,
                                 path->corridor_area_id[offset],
                                 x,
                                 y,
                                 &exit_x,
                                 &exit_y);
    }
    else
    {
        navigation_link_middle(link, x, y);
    }
}

// Turns a corridor of links into the waypoints the actor will really walk. Doorways, vertical links
// and the goal are fixed places the route must pass; open borders are not. From each point the
// route aims for the farthest gate up to the next fixed place that a straight line can reach, so
// open floor collapses into one straight line however many areas it crosses. Where no straight line
// reaches even the next gate, a detour goes around the obstacle. Returns true when every part of
// the route could be walked and it fits.
static int
navigation_build_waypoints(const World *world,
                           NavigationSearch *search,
                           Path *path,
                           const f32 start_x,
                           const f32 start_y,
                           const s32 start_floor)
{
    const s32 corridor_count = path->corridor_count;
    f32 x = start_x;
    f32 y = start_y;
    s32 floor_number = start_floor;
    s32 position = 0;

    path->waypoint_count = 0;
    path->waypoint_index = 0;

    while (position <= corridor_count)
    {
        s32 fixed = position;
        s32 reached = INDEX_NONE;
        f32 gate_x = x;
        f32 gate_y = y;

        while (fixed < corridor_count &&
               navigation_link_is_open(
                   world,
                   link_list_find(&world->link, path->corridor_link_id[fixed])))
        {
            ++fixed;
        }

        for (s32 gate = fixed; gate >= position; --gate)
        {
            navigation_gate_point(world, path, gate, &gate_x, &gate_y);

            if (navigation_line_is_clear(world, search, floor_number, x, y, gate_x, gate_y))
            {
                reached = gate;
                break;
            }
        }

        if (reached != INDEX_NONE)
        {
            // Consecutive floor changes start and end at the same point.
            if (navigation_distance(x, y, gate_x, gate_y) > NAVIGATION_WAYPOINT_TOLERANCE &&
                !navigation_append_waypoint(
                    path,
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

            navigation_gate_point(world, path, reached, &gate_x, &gate_y);

            if (!navigation_append_detour(
                    world,
                    search,
                    path,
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
            const s32 offset = reached;
            const Link *link = link_list_find(&world->link, path->corridor_link_id[offset]);

            if (link->link_type == LINK_TYPE_VERTICAL)
            {
                floor_number = area_list_find(
                    &world->area,
                    path->corridor_area_id[offset])->floor_number;

                if (!navigation_append_waypoint(
                        path,
                        x,
                        y,
                        floor_number,
                        WAYPOINT_KIND_CLIMB))
                {
                    return false;
                }
            }
            else if (!navigation_link_is_open(world, link))
            {
                f32 entry_x;
                f32 entry_y;
                navigation_door_crossing(
                    world,
                    link,
                    path->corridor_area_id[offset],
                    &entry_x,
                    &entry_y,
                    &x,
                    &y);

                if (!navigation_append_waypoint(
                        path,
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

// Runs one corridor search: A* over directed links, from the actor's position to its goal cell,
// then turns the corridor into waypoints and stores both in the agent's path. Returns the number
// of search nodes expanded.
static s32
navigation_run_search(const World *world,
                      Population *population,
                      Agent *agent)
{
    NavigationSearch *search = &population->search;
    Path *path = &agent->path;
    const AreaList *area = &world->area;
    const LinkList *link = &world->link;
    const f32 start_x = agent->position.x;
    const f32 start_y = agent->position.y;
    const s32 start_floor = world_get_floor((s32)f32_floor(agent->position.z));
    const s32 goal_floor = path->goal_floor;
    const f32 goal_x = (f32)path->goal_x + 0.5f;
    const f32 goal_y = (f32)path->goal_y + 0.5f;
    s32 expansion_count = 0;

    navigation_search_prepare(world, search);

    s32 goal_state = search->state_count;

    path->status = (u8)PATH_STATUS_UNREACHABLE;

    s32 start_cell_x;
    s32 start_cell_y;
    if (goal_floor < 0 || goal_floor >= FLOOR_COUNT ||
        start_floor < 0 || start_floor >= FLOOR_COUNT ||
        !world_is_standable(world, path->goal_x, path->goal_y, goal_floor) ||
        !navigation_find_ground(world, start_x, start_y, start_floor, &start_cell_x, &start_cell_y))
    {
        return 0;
    }

    const Area *start_area = world_find_area(world, start_cell_x, start_cell_y, start_floor);
    const Area *goal_area = world_find_area(world, path->goal_x, path->goal_y, goal_floor);

    if (start_area == NULL || goal_area == NULL)
    {
        return 0;
    }

    const s32 start_area_index = area_list_get_index(area, start_area);
    const s32 goal_area_index = area_list_get_index(area, goal_area);

    ++search->state_stamp_value;
    search->heap_count = 0;

    if (start_area == goal_area)
    {
        path->corridor_count = 0;
        path->stage = (u8)PATH_STAGE_WALK;

        if (navigation_build_waypoints(
                world,
                search,
                path,
                start_x,
                start_y,
                start_floor))
        {
            path->status = (u8)PATH_STATUS_READY;
        }

        return 0;
    }

    s32 link_count;
    const s32 *link_indices = area_link_index_get_indices(
        &world->area_link_index,
        area,
        link,
        start_area,
        &link_count);

    for (s32 index = 0; index < link_count; ++index)
    {
        const s32 link_index = link_indices[index];
        const Link *link_entry = &link->link[link_index];
        const s32 state =
            2 * link_index + (search->state_area_index[2 * link_index] == start_area_index ? 1 : 0);

        // A link whose crossing cannot be walked now, where something is being built
        // across it or has been left on it, leads nowhere.
        if (!world_link_is_walkable(world, link_entry))
        {
            continue;
        }

        const s32 next_floor = area->area[search->state_area_index[state]].floor_number;
        const s32 floor_delta = next_floor > goal_floor
            ? next_floor - goal_floor
            : goal_floor - next_floor;
        const f32 cost =
            navigation_distance(start_x, start_y, search->state_x[state], search->state_y[state]) +
            (link_entry->link_type == LINK_TYPE_VERTICAL ? NAVIGATION_FLOOR_COST : 0.0f);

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
                path->corridor_link_id[position] =
                    link->link[walk / 2].link_id;
                path->corridor_area_id[position] =
                    area->area[search->state_area_index[walk]].area_id;
                walk = search->state_parent[walk];
            }

            path->corridor_count = route_length;
            path->stage = (u8)PATH_STAGE_WALK;

            if (navigation_build_waypoints(
                    world,
                    search,
                    path,
                    start_x,
                    start_y,
                    start_floor))
            {
                path->status = (u8)PATH_STATUS_READY;
            }

            return expansion_count;
        }

        s32 area_index = search->state_area_index[state];

        if (area_index == goal_area_index)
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

        link_indices = area_link_index_get_indices(
            &world->area_link_index,
            area,
            link,
            &area->area[area_index],
            &link_count);

        for (s32 index = 0; index < link_count; ++index)
        {
            const s32 link_index = link_indices[index];
            const Link *link_entry = &link->link[link_index];
            const s32 next_state =
                2 * link_index + (search->state_area_index[2 * link_index] == area_index ? 1 : 0);

            if (link_index != state / 2 && world_link_is_walkable(world, link_entry))
            {
                const s32 next_floor =
                    area->area[search->state_area_index[next_state]].floor_number;
                const s32 floor_delta = next_floor > goal_floor
                    ? next_floor - goal_floor
                    : goal_floor - next_floor;
                const f32 cost =
                    g + navigation_distance(
                        search->state_x[state],
                        search->state_y[state],
                        search->state_x[next_state],
                        search->state_y[next_state]) +
                    (link_entry->link_type == LINK_TYPE_VERTICAL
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

// Asks for a route from an actor's current position to a goal cell, replacing any route it has. The
// search runs in a later navigation_update. An actor in the middle of a floor change finishes it
// first: the request replaces the route when it lands.
void
navigation_request(Population *population,
                   Agent *agent,
                   const s32 goal_x,
                   const s32 goal_y,
                   const s32 goal_floor)
{
    Path *path = &agent->path;

    (void)population;

    path->goal_x = goal_x;
    path->goal_y = goal_y;
    path->goal_floor = goal_floor;
    path->replan_count = 0;

    // A floor change finishes first; the follower then sees the new goal
    // through this mark when the actor lands.
    if (path->status == PATH_STATUS_READY && path->stage == PATH_STAGE_CLIMB)
    {
        path->corridor_count = INDEX_NONE;
        return;
    }

    path->status = (u8)PATH_STATUS_PENDING;
    path->stage = (u8)PATH_STAGE_WALK;
    path->waypoint_count = 0;
    path->waypoint_index = 0;
    path->stuck_step = 0;
}

// Drops an actor's route, so that it stands where it is. An actor in the middle of a floor change
// finishes it first.
void
navigation_stop(Population *population,
                Agent *agent)
{
    Path *path = &agent->path;

    (void)population;

    if (path->status == PATH_STATUS_READY && path->stage == PATH_STAGE_CLIMB)
    {
        return;
    }

    path->status = (u8)PATH_STATUS_IDLE;
    path->waypoint_count = 0;
    path->waypoint_index = 0;
    path->stuck_step = 0;
}

// Tells whether an agent has a route to look after: those that steer themselves, and any other
// agent that has been given a route to walk.
static int
navigation_agent_steers(const Agent *agent)
{
    return agent_has_tasks(agent) || agent->path.status != (u8)PATH_STATUS_IDLE;
}

// Runs waiting path searches and builds their waypoints, in round-robin order over the agents that
// steer themselves, until a budget is spent. Each search runs to completion, because one search is
// short. The budget counts work rather than time so that the simulation stays deterministic.
void
navigation_update(const World *world,
                  Population *population,
                  const s32 expansion_budget)
{
    AgentList *agents = &population->agents;
    NavigationSearch *search = &population->search;
    s32 steering_count = 0;
    s32 spent = 0;

    for (s32 index = 0; index < agents->count; ++index)
    {
        steering_count += navigation_agent_steers(&agents->agent[index]);
    }

    if (steering_count == 0)
    {
        return;
    }

    s32 index = search->cursor % agents->count;

    for (s32 visited = 0; visited < steering_count && spent < expansion_budget; ++visited)
    {
        s32 looked = 0;

        while (!navigation_agent_steers(&agents->agent[index]) && looked < agents->count)
        {
            index = (index + 1) % agents->count;
            looked += 1;
        }

        if (looked == agents->count)
        {
            break;
        }

        Agent *agent = &agents->agent[index];

        if (agent->path.status == PATH_STATUS_PENDING)
        {
            // One unit per search keeps even trivial searches accountable.
            search->work_count = 0;
            spent +=
                navigation_run_search(world, population, agent) +
                search->work_count +
                1;
            search->failed_count += agent->path.status == PATH_STATUS_UNREACHABLE;
        }

        index = (index + 1) % agents->count;
    }

    search->cursor = index;
}

// Reacts to a route that cannot be continued: asks for a new search from where the agent stands, or
// gives the goal up when too many searches for this request have already failed.
static void
navigation_fail(NavigationSearch *search,
                Path *path)
{
    ++path->replan_count;

    path->status = (u8)(
        path->replan_count > NAVIGATION_REPLAN_MAX
            ? PATH_STATUS_UNREACHABLE
            : PATH_STATUS_PENDING);
    search->failed_count += path->status == PATH_STATUS_UNREACHABLE;
    path->stage = (u8)PATH_STAGE_WALK;
    path->waypoint_count = 0;
    path->waypoint_index = 0;
    path->stuck_step = 0;
}

// Advances an agent one simulation step along a vertical link: a straight interpolation between
// two floor levels, ending with the agent standing on the new floor.
static void
navigation_update_climb(Agent *agent)
{
    Path *path = &agent->path;
    const s32 step = ++path->climb_step;
    const s32 step_count = path->climb_step_count;
    const s32 from_floor = path->climb_from_floor;
    const s32 to_floor = path->climb_to_floor;
    const f32 floor_position =
        (f32)from_floor + (f32)(to_floor - from_floor) * ((f32)step / (f32)step_count);

    agent->position.z =
        floor_position * (f32)FLOOR_SIZE_Z + 1.0f + agent->collider_radius.z;

    if (step < step_count)
    {
        return;
    }

    agent->is_kinematic = 0;

    path->stage = (u8)PATH_STAGE_WALK;
    path->stuck_step = 0;
    path->stuck_x = agent->position.x;
    path->stuck_y = agent->position.y;

    // navigation_request leaves this mark when a new goal arrived during the
    // floor change; the route now restarts from the floor the agent landed on.
    if (path->corridor_count == INDEX_NONE)
    {
        path->status = (u8)PATH_STATUS_PENDING;
        path->waypoint_count = 0;
        path->waypoint_index = 0;
    }
    else
    {
        ++path->waypoint_index;
    }
}

// Starts a floor change: the agent stops, stands exactly in the link's column and leaves physics
// until it lands. The change takes as long as walking the height of a floor, so each cell climbed
// takes as long as each cell walked.
static void
navigation_begin_climb(Agent *agent,
                       const s32 offset)
{
    Path *path = &agent->path;

    path->stage = (u8)PATH_STAGE_CLIMB;
    path->climb_step = 0;
    path->climb_step_count = s32_max(
        1,
        (s32)f32_ceil(
            (f32)FLOOR_SIZE_Z /
            (agent->move_speed * agent->strength * FIXED_FRAME_TIME_32)));
    path->climb_from_floor = world_get_floor((s32)f32_floor(agent->position.z));
    path->climb_to_floor = path->waypoint_floor[offset];

    agent->is_kinematic = 1;
    agent->velocity.x = 0.0f;
    agent->velocity.y = 0.0f;
    agent->velocity.z = 0.0f;
    agent->position.x = path->waypoint_x[offset];
    agent->position.y = path->waypoint_y[offset];
}

// Steers every agent that steers itself one simulation step along its waypoints: walks to the next
// one, moves the agent along vertical links, and re-requests a route when it stops making progress.
void
navigation_follow(Population *population)
{
    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];
        Path *path = &agent->path;
        s32 offset = INDEX_NONE;

        if (!navigation_agent_steers(agent))
        {
            continue;
        }

        if (path->status == PATH_STATUS_READY && path->stage == PATH_STAGE_CLIMB)
        {
            navigation_update_climb(agent);
            continue;
        }

        // An agent without a route stands still, and one still falling into
        // the world waits until it lands. The dead go nowhere.
        if (path->status != PATH_STATUS_READY ||
            !agent->is_grounded ||
            agent->condition != AGENT_CONDITION_ALIVE)
        {
            agent->velocity.x = 0.0f;
            agent->velocity.y = 0.0f;
            continue;
        }

        f32 x = agent->position.x;
        f32 y = agent->position.y;

        while (path->waypoint_index < path->waypoint_count)
        {
            const s32 candidate = path->waypoint_index;

            if (path->waypoint_kind[candidate] == WAYPOINT_KIND_CLIMB ||
                navigation_distance(
                    x,
                    y,
                    path->waypoint_x[candidate],
                    path->waypoint_y[candidate]) > NAVIGATION_WAYPOINT_TOLERANCE)
            {
                offset = candidate;
                break;
            }

            ++path->waypoint_index;

            // Reaching a waypoint is progress. Without this, an agent walking back the
            // way it came can return to where it was last measured and look stuck.
            path->stuck_step = 0;
            path->stuck_x = x;
            path->stuck_y = y;
        }

        if (offset == INDEX_NONE)
        {
            path->status = (u8)PATH_STATUS_IDLE;
            path->replan_count = 0;
            ++population->search.finished_count;

            agent->velocity.x = 0.0f;
            agent->velocity.y = 0.0f;
            continue;
        }

        if (path->waypoint_kind[offset] == WAYPOINT_KIND_CLIMB)
        {
            navigation_begin_climb(agent, offset);
            continue;
        }

        {
            const f32 dx = path->waypoint_x[offset] - x;
            const f32 dy = path->waypoint_y[offset] - y;
            const f32 distance = f32_square_root(dx * dx + dy * dy);
            const f32 speed = f32_min(
                agent->move_speed * agent->strength,
                distance / FIXED_FRAME_TIME_32);
            f32 yaw = f32_to_degrees(f32_atan2(dy, dx));

            if (yaw < 0.0f)
            {
                yaw += 360.0f;
            }

            agent->velocity.x = dx / distance * speed;
            agent->velocity.y = dy / distance * speed;
            agent->rotation_target.z = yaw;
        }

        if (++path->stuck_step >= NAVIGATION_STUCK_CHECK_STEPS)
        {
            const f32 moved = navigation_distance(x, y, path->stuck_x, path->stuck_y);

            path->stuck_step = 0;
            path->stuck_x = x;
            path->stuck_y = y;

            if (moved < NAVIGATION_STUCK_DISTANCE)
            {
                navigation_fail(&population->search, path);
            }
        }
    }
}
