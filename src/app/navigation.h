#ifndef APP_NAVIGATION_H
#define APP_NAVIGATION_H

#include "app/area.h"

#include "core/geometry.h"
#include "core/types.h"

#define PATH_CORRIDOR_CAPACITY 128
#define PATH_WAYPOINT_CAPACITY 192

typedef enum PathStatus
{
    PATH_STATUS_IDLE,
    PATH_STATUS_PENDING,
    PATH_STATUS_UNREACHABLE,
    PATH_STATUS_READY
} PathStatus;

typedef enum PathStage
{
    PATH_STAGE_WALK,
    PATH_STAGE_CLIMB
} PathStage;

typedef enum WaypointKind
{
    WAYPOINT_KIND_WALK,
    WAYPOINT_KIND_CLIMB
} WaypointKind;

typedef struct Path
{
    u8 status;
    u8 stage;
    s32 goal_x;
    s32 goal_y;
    s32 goal_floor;
    s32 corridor_count;
    s32 corridor_link_id[PATH_CORRIDOR_CAPACITY];
    s32 corridor_area_id[PATH_CORRIDOR_CAPACITY];
    s32 waypoint_count;
    s32 waypoint_index;
    f32 waypoint_x[PATH_WAYPOINT_CAPACITY];
    f32 waypoint_y[PATH_WAYPOINT_CAPACITY];
    s32 waypoint_floor[PATH_WAYPOINT_CAPACITY];
    u8 waypoint_kind[PATH_WAYPOINT_CAPACITY];
    s32 climb_step;
    s32 climb_step_count;
    s32 climb_from_floor;
    s32 climb_to_floor;
    s32 stuck_step;
    f32 stuck_x;
    f32 stuck_y;
    s32 replan_count;
} Path;

typedef struct NavigationSearch
{
    u32 area_revision;
    u32 link_revision;
    s32 state_count;
    s32 state_capacity;
    f32 *state_x;
    f32 *state_y;
    s32 *state_area_index;
    f32 *state_g;
    s32 *state_parent;
    u32 *state_stamp;
    u32 state_stamp_value;
    s32 heap_count;
    s32 heap_capacity;
    f32 *heap_key;
    f32 *heap_g;
    s32 *heap_id;
    s32 work_count;
    s32 *grid_g;
    s32 *grid_parent;
    u32 *grid_stamp;
    u32 grid_stamp_value;
    s32 *grid_route;
    s32 cursor;
    s32 finished_count;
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
