// ============================================================================
// File:    src/app/data/path.h
// Layer:   app
// Purpose: The path table (each self-steering actor's current route) and the
//          scratch storage of the path searches.
// ============================================================================

#ifndef APP_DATA_PATH_H
#define APP_DATA_PATH_H

#include "core/geometry.h"
#include "core/table.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: path capacities
// Purpose:   Per-actor limits of a route. The routes of the generated world
//            stay far below both limits; a longer route is reported as
//            unreachable.
// ----------------------------------------------------------------------------
// Links one route can pass through.
#define PATH_CORRIDOR_CAPACITY 128
// Waypoints one route can hold.
#define PATH_WAYPOINT_CAPACITY 192

// ----------------------------------------------------------------------------
// Enum:    PathStatus
// Purpose: Domain of PathTable.status: the life cycle of a route.
// ----------------------------------------------------------------------------
typedef enum PathStatus
{
    // No route: never requested, or the goal was reached.
    PATH_STATUS_IDLE,
    // Requested; waiting for its search.
    PATH_STATUS_PENDING,
    // The goal could not be reached.
    PATH_STATUS_UNREACHABLE,
    // A route was found and is being walked.
    PATH_STATUS_READY
} PathStatus;

// ----------------------------------------------------------------------------
// Enum:    PathStage
// Purpose: Domain of PathTable.stage: what the actor is doing along a route.
// ----------------------------------------------------------------------------
typedef enum PathStage
{
    // Walking to the next waypoint.
    PATH_STAGE_WALK,
    // Being moved along a vertical link to the next floor.
    PATH_STAGE_CLIMB
} PathStage;

// ----------------------------------------------------------------------------
// Enum:    WaypointKind
// Purpose: Domain of PathTable.waypoint_kind: how a waypoint is reached.
// ----------------------------------------------------------------------------
typedef enum WaypointKind
{
    // Walked to in a straight line on the current floor.
    WAYPOINT_KIND_WALK,
    // The same column on the next floor, reached along a vertical link.
    WAYPOINT_KIND_CLIMB
} WaypointKind;

// ----------------------------------------------------------------------------
// Table:    PathTable
// Purpose:  The current route of each self-steering actor, in two forms: the
//           corridor of links the search chose, and the waypoints consolidated
//           from it, which are exactly what the actor walks and what the
//           overlay draws. Doorways and vertical links remain waypoints; open
//           borders usually do not, because a straight line passes them.
// Key:      actor_id
// Order:    clustered on actor_id, ascending; rows are only ever appended
// Lifetime: filled by population_init; updated by navigation_request,
//           navigation_update and navigation_follow; room set up by path_table_init
//           from the population's arena, which releases it
// Notes:    corridor_link_id and corridor_area_id hold
//           PATH_CORRIDOR_CAPACITY entries per row, and each waypoint* column
//           PATH_WAYPOINT_CAPACITY entries per row, starting at
//           row * capacity.
// ----------------------------------------------------------------------------
typedef struct PathTable
{
    // Number of rows stored.
    s32 row_count;
    // Number of rows the columns can hold.
    s32 row_capacity;
    // [PK] [FK -> ActorTable.actor_id] Actor following the route.
    s32 *actor_id;
    // PathStatus of the route.
    u8 *status;
    // PathStage of the actor along the route.
    u8 *stage;
    // Goal cell along X.
    s32 *goal_x;
    // Goal cell along Y.
    s32 *goal_y;
    // Floor of the goal cell.
    s32 *goal_floor;
    // Links in the corridor.
    s32 *corridor_count;
    // [FK -> LinkTable.link_id] Links the route passes, in order.
    s32 *corridor_link_id;
    // [FK -> AreaTable.area_id] Area entered by passing each link.
    s32 *corridor_area_id;
    // Waypoints of the route.
    s32 *waypoint_count;
    // Position in the route of the next waypoint.
    s32 *waypoint_index;
    // Waypoints of the route, one column per axis: X, Y.
    f32 *waypoint[2];
    // Floor of each waypoint.
    s32 *waypoint_floor;
    // WaypointKind of each waypoint.
    u8 *waypoint_kind;
    // Simulation steps spent on the current floor change.
    s32 *climb_step;
    // Simulation steps the current floor change takes.
    s32 *climb_step_count;
    // Floor the current floor change starts on.
    s32 *climb_from_floor;
    // Floor the current floor change ends on.
    s32 *climb_to_floor;
    // Simulation steps since progress was last measured.
    s32 *stuck_step;
    // Position at the last progress measurement, one column per axis: X, Y.
    f32 *stuck_position[2];
    // Searches repeated for this request because the actor got stuck.
    s32 *replan_count;
    // Routes completed since the table was created.
    s32 finished_count;
    // Routes given up since the table was created.
    s32 failed_count;
} PathTable;

// ----------------------------------------------------------------------------
// State:   NavigationSearch
// Purpose: Scratch storage of the searches. A corridor search has two states
//           per link, one for each direction of travel, plus one for the goal;
//           a detour search has one state per cell column. Stamps let a search
//           start without clearing its arrays.
// ----------------------------------------------------------------------------
typedef struct NavigationSearch
{
    // AreaTable.revision the link states were built from.
    u32 area_revision;
    // LinkTable.revision the link states were built from.
    u32 link_revision;
    // Directed link states; the goal is state number state_count.
    s32 state_count;
    // Number of entries the state arrays can hold.
    s32 state_capacity;
    // [derived] Middle of the state's link along X.
    f32 *state_x;
    // [derived] Middle of the state's link along Y.
    f32 *state_y;
    // [derived] Row of the area the state's link leads into.
    s32 *state_area_row;
    // Best cost found to the state in this search.
    f32 *state_g;
    // Previous state on the best route, or -1.
    s32 *state_parent;
    // Search in which state_g and state_parent were written.
    u32 *state_stamp;
    // Stamp of the current corridor search.
    u32 state_stamp_value;
    // Entries in the priority queue.
    s32 heap_count;
    // Number of entries the queue can hold.
    s32 heap_capacity;
    // Priority of each entry: estimated total cost.
    f32 *heap_key;
    // Cost of each entry when pushed; a stale entry is skipped.
    f32 *heap_g;
    // State or cell of each entry.
    s32 *heap_id;
    // Line samples and grid cells visited for the current request.
    s32 work_count;
    // Best step count to a cell column in this search.
    s32 *grid_g;
    // Previous cell column on the best route, or -1.
    s32 *grid_parent;
    // Search in which grid_g and grid_parent were written.
    u32 *grid_stamp;
    // Stamp of the current detour search.
    u32 grid_stamp_value;
    // Cell columns of the route found by a detour search.
    s32 *grid_route;
    // Path row at which the next scan for pending requests starts.
    s32 cursor;
} NavigationSearch;

// ----------------------------------------------------------------------------
// Function: path_table_insert
// Purpose:  Appends an idle row for a self-steering actor.
// Params:   table    - table to insert into
//           actor_id - key of the actor; must be greater than every key in
//                      the table
// Returns:  The row at which the entry was stored.
// Reads:    arguments only
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
s32 path_table_insert(PathTable *table,
                      s32 actor_id);

// ----------------------------------------------------------------------------
// Function: path_table_find_row
// Purpose:  Looks up a route by the key of its actor.
// Params:   table    - table to search
//           actor_id - key to look up
// Returns:  The row of the route, or TABLE_ROW_NONE.
// Reads:    table.actor_id
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 path_table_find_row(const PathTable *table,
                        s32 actor_id);

// ----------------------------------------------------------------------------
// Function: path_table_init
// Purpose:  Sets up an empty path table with room for a number of rows, its columns
//           taken from an arena. The table is released with the arena.
// Params:   table    - table to set up
//           arena    - arena of the table's database
//           capacity - most rows the table will ever hold
// Returns:  nothing
// Reads:    nothing
// Writes:   table: every column, row_capacity; arena.used
// ----------------------------------------------------------------------------
void path_table_init(PathTable *table,
                     MemoryArena *arena,
                     s32 capacity);

// ----------------------------------------------------------------------------
// Function: path_table_delete_row
// Purpose:  Removes one row, the actor's route, keeping the order of the rest.
// Params:   table - table to edit
//           row   - row to remove, 0 <= row < row_count
// Returns:  nothing
// Reads:    table.row_count
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
void path_table_delete_row(PathTable *table,
                           s32 row);

// ----------------------------------------------------------------------------
// Function: navigation_search_init
// Purpose:  Sets up the scratch storage of the searches, with room for searches
//           over every link the world will ever have, taken from an arena.
// Params:   search        - scratch storage to set up
//           arena         - arena of the population
//           link_capacity - most links the world's link table holds
// Returns:  nothing
// Reads:    nothing
// Writes:   search; arena.used
// ----------------------------------------------------------------------------
void navigation_search_init(NavigationSearch *search,
                            MemoryArena *arena,
                            s32 link_capacity);

#endif
