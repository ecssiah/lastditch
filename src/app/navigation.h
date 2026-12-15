// ============================================================================
// File:    src/app/navigation.h
// Layer:   app
// Purpose: The navigation system and the path table, each self-steering actor's
//          current route: path requests, the corridor searches over the link graph and
//          their scratch storage, the consolidation of a corridor into the waypoints an
//          actor will walk, and the following of those waypoints.
// ============================================================================

#ifndef APP_NAVIGATION_H
#define APP_NAVIGATION_H

#include "app/area.h"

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

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Function: navigation_request
// Purpose:  Asks for a route from an actor's current position to a goal cell,
//           replacing any route it has. The search runs in a later
//           navigation_update.
// Params:   population - population database
//           actor_id   - actor to route; must have a row in the path table
//           goal_x     - goal cell along X
//           goal_y     - goal cell along Y
//           goal_floor - floor of the goal cell
// Returns:  nothing
// Reads:    population.path.actor_id
// Writes:   population.path: status, stage, goal, corridor and waypoint state
// Notes:    An actor in the middle of a floor change finishes it first: the
//           request replaces the route when it lands.
// ----------------------------------------------------------------------------
void navigation_request(struct Population *population,
                        s32 actor_id,
                        s32 goal_x,
                        s32 goal_y,
                        s32 goal_floor);

// ----------------------------------------------------------------------------
// Function: navigation_stop
// Purpose:  Drops an actor's route, so that it stands where it is. An actor in the
//           middle of a floor change finishes it first.
// Params:   population - population database
//           actor_id   - actor to stop; must have a row in the path table
// Returns:  nothing
// Reads:    population.path.actor_id, population.path.stage
// Writes:   population.path: status, waypoint state
// ----------------------------------------------------------------------------
void navigation_stop(struct Population *population,
                     s32 actor_id);

// ----------------------------------------------------------------------------
// Function: navigation_update
// Purpose:  Runs waiting path searches and builds their waypoints, in
//           round-robin order over the path table, until a budget is spent.
// Params:   world            - the world to search
//           population       - population database
//           expansion_budget - search nodes and line samples after which no
//                              new search starts
// Returns:  nothing
// Reads:    world.area, world.link and their indexes, world.cell.block_type;
//           actor.position
// Writes:   population.path, population.search
// Notes:    Each search runs to completion, because one search is short. The
//           budget counts work rather than time so that the simulation stays
//           deterministic.
// ----------------------------------------------------------------------------
void navigation_update(const struct World *world,
                       struct Population *population,
                       s32 expansion_budget);

// ----------------------------------------------------------------------------
// Function: navigation_follow
// Purpose:  Steers every actor with a path row one simulation step along its
//           waypoints: walks to the next one, moves the actor along vertical
//           links, and re-requests a route when it stops making progress.
// Params:   population - population database
// Returns:  nothing
// Reads:    population.path; actor.position, actor.move_speed,
//           actor.is_grounded, actor.collider_radius
// Writes:   population.path; actor.velocity, actor.rotation_target[AXIS_Z],
//           actor.is_kinematic, and actor.position during a floor change
// ----------------------------------------------------------------------------
void navigation_follow(struct Population *population);

// ----------------------------------------------------------------------------
// Function: navigation_link_middle
// Purpose:  Computes the middle of a link in the horizontal plane: the center
//           of a vertical link's column, or the middle of the two cells across
//           a border.
// Params:   link     - link table to read
//           link_row - row of the link
//           x        - receives the position along X
//           y        - receives the position along Y
// Returns:  nothing
// Reads:    link.position, link.axis, link.link_type
// Writes:   x, y
// ----------------------------------------------------------------------------
void navigation_link_middle(const LinkTable *link,
                            s32 link_row,
                            f32 *x,
                            f32 *y);

#endif
