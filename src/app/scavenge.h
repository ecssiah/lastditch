// ============================================================================
// File:    src/app/scavenge.h
// Layer:   app
// Purpose: The tasks of scavenging: agents go down the elevator, wander a floor
//          until they see a resource, pick it up, carry it to their yard behind the
//          temple and stack it with similar blocks they can see there, or start a new
//          pile in the backmost free spot.
// ============================================================================

#ifndef APP_SCAVENGE_H
#define APP_SCAVENGE_H

#include "app/agent.h"
#include "app/nation.h"

#include "app/task.h"
#include "core/types.h"

struct World;
struct Population;

// Value of a limit that lets an agent go anywhere it can see.
// No limit on how far an agent may go.
#define SCAVENGE_LIMIT_NONE (-1)

// What the current task's phase means while the task looks for somewhere to walk.
typedef enum SearchPhase
{
    // Looking ahead for somewhere to walk.
    SEARCH_PHASE_LOOKING,
    // Found nowhere: turning around to look the other way.
    SEARCH_PHASE_TURNING,
    // Found somewhere and walking there, for a task that ends on arrival.
    SEARCH_PHASE_WALKING
} SearchPhase;

void scavenge_plan(struct World *world,
                   struct Population *population,
                   Agent *agent);

int scavenge_append_stash_tasks(const struct World *world,
                                struct Population *population,
                                Agent *agent);

int scavenge_yard_has_room(const struct World *world,
                           NationType nation,
                           BlockType block_type);

int scavenge_line_of_sight(const struct World *world,
                           s32 floor_number,
                           f32 from_x,
                           f32 from_y,
                           s32 to_x,
                           s32 to_y);

int scavenge_can_see(const struct World *world,
                     const Agent *agent,
                     s32 floor_number,
                     f32 x,
                     f32 y);

int scavenge_wander(const struct World *world,
                    struct Population *population,
                    Agent *agent,
                    s32 floor_number,
                    s32 limit_x,
                    s32 limit_y,
                    s32 limit);

int scavenge_search_move(const struct World *world,
                         struct Population *population,
                         Agent *agent,
                         s32 limit_x,
                         s32 limit_y,
                         s32 limit);

TaskStatus scavenge_update_search(struct World *world,
                                  struct Population *population,
                                  Agent *agent);

TaskStatus scavenge_update_gather(struct World *world,
                                  struct Population *population,
                                  Agent *agent);

TaskStatus scavenge_update_stash(struct World *world,
                                 struct Population *population,
                                 Agent *agent);

s32 scavenge_find_top_resource(const struct World *world,
                               s32 x,
                               s32 y,
                               s32 floor_number);

int scavenge_find_beside(const struct World *world,
                         const Agent *agent,
                         s32 x,
                         s32 y,
                         s32 floor_number,
                         s32 *found_x,
                         s32 *found_y);

int scavenge_get_stash_spot(NationType nation_type,
                            s32 spot,
                            s32 *x,
                            s32 *y);

#endif
