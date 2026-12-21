// ============================================================================
// File:    src/app/navigation.h
// Layer:   app
// Purpose: The navigation system and the route of each self-steering agent,
//          current route: path requests, the corridor searches over the link graph and
//          their scratch storage, the consolidation of a corridor into the waypoints an
//          actor will walk, and the following of those waypoints.
// ============================================================================

#ifndef APP_NAVIGATION_H
#define APP_NAVIGATION_H

#include "app/area.h"

#include "core/geometry.h"
#include "core/types.h"

// Per-actor limits of a route; a longer route is reported as unreachable.
// Links one route can pass through.
#define PATH_CORRIDOR_CAPACITY 128
// Waypoints one route can hold.
#define PATH_WAYPOINT_CAPACITY 192

// Domain of Path.status: the life cycle of a route.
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

// Domain of Path.stage: what the actor is doing along a route.
typedef enum PathStage
{
    // Walking to the next waypoint.
    PATH_STAGE_WALK,
    // Being moved along a vertical link to the next floor.
    PATH_STAGE_CLIMB
} PathStage;

// Domain of Path.waypoint_kind: how a waypoint is reached.
typedef enum WaypointKind
{
    // Walked to in a straight line on the current floor.
    WAYPOINT_KIND_WALK,
    // The same column on the next floor, reached along a vertical link.
    WAYPOINT_KIND_CLIMB
} WaypointKind;

// The current route of an agent that steers itself, in two forms: the corridor of links the search
// chose, and the waypoints consolidated from it, which are exactly what the agent walks and what
// the overlay draws. Doorways and vertical links remain waypoints; open borders usually do not,
// because a straight line passes them. It is kept in Agent.path.
typedef struct Path
{
    // PathStatus of the route.
    u8 status;

    // PathStage of the agent along the route.
    u8 stage;

    // Goal cell along X.
    s32 goal_x;

    // Goal cell along Y.
    s32 goal_y;

    // Floor of the goal cell.
    s32 goal_floor;

    // Links in the corridor.
    s32 corridor_count;

    // [FK -> Link.link_id] Links the route passes, in order.
    s32 corridor_link_id[PATH_CORRIDOR_CAPACITY];

    // [FK -> Area.area_id] Area entered by passing each link.
    s32 corridor_area_id[PATH_CORRIDOR_CAPACITY];

    // Waypoints of the route.
    s32 waypoint_count;

    // Position in the route of the next waypoint.
    s32 waypoint_index;

    // Position of each waypoint along X.
    f32 waypoint_x[PATH_WAYPOINT_CAPACITY];

    // Position of each waypoint along Y.
    f32 waypoint_y[PATH_WAYPOINT_CAPACITY];

    // Floor of each waypoint.
    s32 waypoint_floor[PATH_WAYPOINT_CAPACITY];

    // WaypointKind of each waypoint.
    u8 waypoint_kind[PATH_WAYPOINT_CAPACITY];

    // Simulation steps spent on the current floor change.
    s32 climb_step;

    // Simulation steps the current floor change takes.
    s32 climb_step_count;

    // Floor the current floor change starts on.
    s32 climb_from_floor;

    // Floor the current floor change ends on.
    s32 climb_to_floor;

    // Simulation steps since progress was last measured.
    s32 stuck_step;

    // Position at the last progress measurement along X.
    f32 stuck_x;

    // Position at the last progress measurement along Y.
    f32 stuck_y;

    // Searches repeated for this request because the agent got stuck.
    s32 replan_count;
} Path;

// Scratch storage of the searches. A corridor search has two states per link, one for each
// direction of travel, plus one for the goal; a detour search has one state per cell column. Stamps
// let a search start without clearing its arrays.
typedef struct NavigationSearch
{
    // AreaList.revision the link states were built from.
    u32 area_revision;

    // LinkList.revision the link states were built from.
    u32 link_revision;

    // Directed link states; the goal is state number state_count.
    s32 state_count;

    // Number of entries the state arrays can hold.
    s32 state_capacity;

    // [derived] Middle of the state's link along X.
    f32 *state_x;

    // [derived] Middle of the state's link along Y.
    f32 *state_y;

    // [derived] Index in AreaList.area of the area the state's link leads into.
    s32 *state_area_index;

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

    // Index in the agent list at which the next scan for pending requests starts.
    s32 cursor;

    // Routes completed since the search was set up.
    s32 finished_count;

    // Routes given up since the search was set up.
    s32 failed_count;
} NavigationSearch;

void navigation_search_init(NavigationSearch *search,
                            MemoryArena *arena,
                            s32 link_capacity);

struct Agent;
struct World;
struct Population;

void navigation_request(struct Population *population,
                        struct Agent *agent,
                        s32 goal_x,
                        s32 goal_y,
                        s32 goal_floor);

void navigation_stop(struct Population *population,
                     struct Agent *agent);

void navigation_update(const struct World *world,
                       struct Population *population,
                       s32 expansion_budget);

void navigation_follow(struct Population *population);

void navigation_link_middle(const Link *link,
                            f32 *x,
                            f32 *y);

#endif
