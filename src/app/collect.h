// ============================================================================
// File:    src/app/collect.h
// Layer:   app
// Purpose: The tasks of collecting items: agents wander the roof until they see
//          an item, walk to it and pick it up. Agents compete: any number can go
//          for one item, the first to arrive takes it, and the others give up as
//          soon as it has gone.
// ============================================================================

#ifndef APP_COLLECT_H
#define APP_COLLECT_H

#include "app/task.h"
#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Function: collect_plan
// Purpose:  Gives an agent the tasks that look for one more item: going up to the
//           roof if it is elsewhere, and searching it.
// Params:   population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    actor.position
// Writes:   population.tasks
// ----------------------------------------------------------------------------
void collect_plan(struct Population *population,
                  s32 row,
                  s32 actor_row);

// ----------------------------------------------------------------------------
// Function: collect_update_search
// Purpose:  One step of the search task: looks ahead every so often and moves on
//           as scavenge_search_move says. On seeing an item, the task is replaced
//           by going for it.
// Params:   world      - the world to look through
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  TASK_STATUS_RUNNING.
// Reads:    world.item, world.cell.block_type, world.area, actor.position,
//           actor.movement_yaw, actor.is_kinematic, population.path.status
// Writes:   population.tasks, population.path, population.random,
//           actor.rotation_target
// ----------------------------------------------------------------------------
TaskStatus collect_update_search(struct World *world,
                                 struct Population *population,
                                 s32 row,
                                 s32 actor_row);

// ----------------------------------------------------------------------------
// Function: collect_update_pick_up
// Purpose:  One step of going for an item: walks to the cell it lies in and takes
//           it. If another agent takes it first the attempt is cancelled at once:
//           the agent drops its route there and looks ahead for somewhere to go.
// Params:   world      - the world to take the item from
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE once the item is picked up or has gone, FAILED if there is no way
//           to it or the agent has no room for it, else RUNNING.
// Reads:    the agent's current task, actor.position, world.item,
//           population.path.status, population.inventory
// Writes:   the task's phase, population.path, population.random, world.item,
//           population.inventory, the log
// ----------------------------------------------------------------------------
TaskStatus collect_update_pick_up(struct World *world,
                                  struct Population *population,
                                  s32 row,
                                  s32 actor_row);

#endif
