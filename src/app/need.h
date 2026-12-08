// ============================================================================
// File:    src/app/need.h
// Layer:   app
// Purpose: The needs of agents over time: food and water run down always, rest
//          runs down or recovers with the rule an agent is under, and low needs
//          weaken it. Resting agents consume rations from their nation's store.
// ============================================================================

#ifndef APP_NEED_H
#define APP_NEED_H

#include "app/task.h"
#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Function: need_update
// Purpose:  Advances every agent's needs by one simulation step and sets its
//           strength from them.
// Params:   population - population database
// Returns:  nothing
// Reads:    population.nation_rule, RULE_TABLE, actor.position, actor.nation_type,
//           actor.specialization
// Writes:   population.need, actor.strength
// ----------------------------------------------------------------------------
void need_update(struct Population *population);

// ----------------------------------------------------------------------------
// Function: need_append_consume_tasks
// Purpose:  Gives a resting agent the tasks that feed it, if it wants a ration its
//           nation's store has: walking beside the storage block and consuming
//           there.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  true when the tasks were added.
// Reads:    population.need, population.nation_rations, population.nation_water,
//           world.cell.block_type, actor.position
// Writes:   population.tasks
// ----------------------------------------------------------------------------
int need_append_consume_tasks(const struct World *world,
                              struct Population *population,
                              s32 row,
                              s32 actor_row);

// ----------------------------------------------------------------------------
// Function: need_update_consume
// Purpose:  One step of consuming at the storage block. After a short while the
//           agent takes one ration if it wants food and one water if it wants a
//           drink, as far as the store has them.
// Params:   world      - not used
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE once it has consumed, else RUNNING.
// Reads:    population.need, the task's counter
// Writes:   population.need, population.nation_rations,
//           population.nation_water, the task's counter
// ----------------------------------------------------------------------------
TaskStatus need_update_consume(struct World *world,
                               struct Population *population,
                               s32 row,
                               s32 actor_row);

#endif
