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
#define PATH_CORRIDOR_CAPACITY 128      // Links one route can pass through.
#define PATH_WAYPOINT_CAPACITY 192      // Waypoints one route can hold.

// ----------------------------------------------------------------------------
// Enum:    PathStatus
// Purpose: Domain of PathTable.status: the life cycle of a route.
// ----------------------------------------------------------------------------
typedef enum PathStatus
{
    PATH_STATUS_IDLE,               // No route: never requested, or the goal was reached.
    PATH_STATUS_PENDING,            // Requested; waiting for its search.
    PATH_STATUS_UNREACHABLE,        // The goal could not be reached.
    PATH_STATUS_READY               // A route was found and is being walked.
} PathStatus;

// ----------------------------------------------------------------------------
// Enum:    PathStage
// Purpose: Domain of PathTable.stage: what the actor is doing along a route.
// ----------------------------------------------------------------------------
typedef enum PathStage
{
    PATH_STAGE_WALK,                // Walking to the next waypoint.
    PATH_STAGE_CLIMB                // Being moved along a vertical link to the next floor.
} PathStage;

// ----------------------------------------------------------------------------
// Enum:    WaypointKind
// Purpose: Domain of PathTable.waypoint_kind: how a waypoint is reached.
// ----------------------------------------------------------------------------
typedef enum WaypointKind
{
    WAYPOINT_KIND_WALK,             // Walked to in a straight line on the current floor.
    WAYPOINT_KIND_CLIMB             // The same column on the next floor, reached along a vertical link.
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
//           navigation_update and navigation_follow; released by
//           path_table_free
// Notes:    corridor_link_id and corridor_area_id hold
//           PATH_CORRIDOR_CAPACITY entries per row, and each waypoint* column
//           PATH_WAYPOINT_CAPACITY entries per row, starting at
//           row * capacity.
// ----------------------------------------------------------------------------
typedef struct PathTable
{
    s32 row_count;                  // Number of rows stored.
    s32 row_capacity;               // Number of rows the columns can hold.
    s32 *actor_id;                  // [PK] [FK -> ActorTable.actor_id] Actor following the route.
    u8 *status;                     // PathStatus of the route.
    u8 *stage;                      // PathStage of the actor along the route.
    s32 *goal_x;                    // Goal cell along X.
    s32 *goal_y;                    // Goal cell along Y.
    s32 *goal_floor;                // Floor of the goal cell.
    s32 *corridor_count;            // Links in the corridor.
    s32 *corridor_link_id;          // [FK -> LinkTable.link_id] Links the route passes, in order.
    s32 *corridor_area_id;          // [FK -> AreaTable.area_id] Area entered by passing each link.
    s32 *waypoint_count;            // Waypoints of the route.
    s32 *waypoint_index;            // Position in the route of the next waypoint.
    f32 *waypoint[2];               // Waypoints of the route, one column per axis: X, Y.
    s32 *waypoint_floor;            // Floor of each waypoint.
    u8 *waypoint_kind;              // WaypointKind of each waypoint.
    s32 *climb_step;                // Simulation steps spent on the current floor change.
    s32 *climb_step_count;          // Simulation steps the current floor change takes.
    s32 *climb_from_floor;          // Floor the current floor change starts on.
    s32 *climb_to_floor;            // Floor the current floor change ends on.
    s32 *stuck_step;                // Simulation steps since progress was last measured.
    f32 *stuck_position[2];         // Position at the last progress measurement, one column per axis: X, Y.
    s32 *replan_count;              // Searches repeated for this request because the actor got stuck.
    s32 finished_count;             // Routes completed since the table was created.
    s32 failed_count;               // Routes given up since the table was created.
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
    u32 area_revision;              // AreaTable.revision the link states were built from.
    u32 link_revision;              // LinkTable.revision the link states were built from.
    s32 state_count;                // Directed link states; the goal is state number state_count.
    s32 state_capacity;             // Number of entries the state arrays can hold.
    f32 *state_x;                   // [derived] Middle of the state's link along X.
    f32 *state_y;                   // [derived] Middle of the state's link along Y.
    s32 *state_area_row;            // [derived] Row of the area the state's link leads into.
    f32 *state_g;                   // Best cost found to the state in this search.
    s32 *state_parent;              // Previous state on the best route, or -1.
    u32 *state_stamp;               // Search in which state_g and state_parent were written.
    u32 state_stamp_value;          // Stamp of the current corridor search.
    s32 heap_count;                 // Entries in the priority queue.
    s32 heap_capacity;              // Number of entries the queue can hold.
    f32 *heap_key;                  // Priority of each entry: estimated total cost.
    f32 *heap_g;                    // Cost of each entry when pushed; a stale entry is skipped.
    s32 *heap_id;                   // State or cell of each entry.
    s32 work_count;                 // Line samples and grid cells visited for the current request.
    s32 *grid_g;                    // Best step count to a cell column in this search.
    s32 *grid_parent;               // Previous cell column on the best route, or -1.
    u32 *grid_stamp;                // Search in which grid_g and grid_parent were written.
    u32 grid_stamp_value;           // Stamp of the current detour search.
    s32 *grid_route;                // Cell columns of the route found by a detour search.
    s32 cursor;                     // Path row at which the next scan for pending requests starts.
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
// Function: path_table_free
// Purpose:  Releases the storage of the table and resets it to empty.
// Params:   table - table to release
// Returns:  nothing
// Reads:    table
// Writes:   table
// ----------------------------------------------------------------------------
void path_table_free(PathTable *table);

// ----------------------------------------------------------------------------
// Function: navigation_search_free
// Purpose:  Releases the scratch storage of the searches and resets it.
// Params:   search - scratch storage to release
// Returns:  nothing
// Reads:    search
// Writes:   search
// ----------------------------------------------------------------------------
void navigation_search_free(NavigationSearch *search);

#endif
