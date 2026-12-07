// ============================================================================
// File:    src/app/scavenge.h
// Layer:   app
// Purpose: The tasks of scavenging: agents go down the elevator, wander a floor
//          until they see a resource, pick it up, carry it to their temple and
//          stack it with similar blocks they can see there, or start a new pile
//          in the backmost free spot.
// ============================================================================

#ifndef APP_SCAVENGE_H
#define APP_SCAVENGE_H

#include "app/data/actor_reference.h"

#include "app/task.h"
#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Function: scavenge_plan
// Purpose:  What the Scavenge Resources rule asks of an agent with no tasks: put
//           away the block it holds, or else go to the floor being scavenged
//           and search it.
// Params:   world      - not used
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    actor.held_block, actor.position, actor.nation_type
// Writes:   population.tasks
// ----------------------------------------------------------------------------
void scavenge_plan(struct World* world, struct Population* population, s32 row, s32 actor_row);

// ----------------------------------------------------------------------------
// Function: scavenge_append_stash_tasks
// Purpose:  Adds the tasks that put a held block away: walking to the temple's
//           entrance, from where the agent can see what is stacked inside, and
//           then choosing a spot and placing the block there.
// Params:   population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    actor.nation_type, NATION_DIRECTION
// Writes:   population.tasks
// ----------------------------------------------------------------------------
void scavenge_append_stash_tasks(struct Population* population, s32 row, s32 actor_row);

// ----------------------------------------------------------------------------
// Function: scavenge_update_search
// Purpose:  One step of the search task: looks around every so often and keeps
//           wandering the floor. On seeing a resource, the task is replaced by
//           walking beside it and gathering it.
// Params:   world      - the world to look through
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  TASK_STATUS_RUNNING.
// Reads:    actor.position, actor.is_kinematic, world.cell.block_type,
//           world.area, population.path.status
// Writes:   population.tasks, population.path, population.random
// ----------------------------------------------------------------------------
TaskStatus scavenge_update_search(struct World* world, struct Population* population, s32 row, s32 actor_row);

// ----------------------------------------------------------------------------
// Function: scavenge_update_gather
// Purpose:  One step of work on a resource. When the work reaches the block's
//           gathering cost, the agent picks up the top block of the stack.
// Params:   world      - the world to edit
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE once the block is picked up or the resource has gone, FAILED if
//           it cannot be picked up, else RUNNING.
// Reads:    world.cell.block_type, actor.technical_ability
// Writes:   the task's counter, actor.held_block, world blocks
// ----------------------------------------------------------------------------
TaskStatus scavenge_update_gather(struct World* world, struct Population* population, s32 row, s32 actor_row);

// ----------------------------------------------------------------------------
// Function: scavenge_update_stash
// Purpose:  One step of putting a held block away: chooses a spot, walks beside
//           it and places the block. It chooses again only if the spot can no
//           longer take the block; someone standing there only makes it wait.
//           This task finishes when a new rule is given, so an agent never
//           walks off with a block it was about to put down.
// Params:   world      - the world to edit
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE once the agent holds nothing, else RUNNING.
// Reads:    actor.held_block, actor.position, world.cell.block_type,
//           population.tasks
// Writes:   population.tasks, actor.held_block, world blocks
// ----------------------------------------------------------------------------
TaskStatus scavenge_update_stash(struct World* world, struct Population* population, s32 row, s32 actor_row);

// ----------------------------------------------------------------------------
// Function: scavenge_get_stash_spot
// Purpose:  Finds a stash spot of a nation's temple. Spots are one layout
//           rotated to face the nation's direction, numbered from the back row,
//           farthest from the elevator, to the front. They lie two cells apart,
//           so the lanes between them stay walkable however high piles grow.
// Params:   nation_type - nation whose temple is meant
//           spot        - number of the spot,
//                         0 <= spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT
//           x           - receives the spot along X
//           y           - receives the spot along Y
// Returns:  false for a spot kept clear because it is at the nation's home.
// Reads:    NATION_DIRECTION
// Writes:   x, y
// ----------------------------------------------------------------------------
int scavenge_get_stash_spot(NationType nation_type, s32 spot, s32* x, s32* y);

#endif
