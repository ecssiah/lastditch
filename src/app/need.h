// ============================================================================
// File:    src/app/need.h
// Layer:   app
// Purpose: The needs of agents: the need table, how fed, watered and rested each agent
//          is, and how those needs change over time. Food and water run down always,
//          rest runs down or recovers with what an agent is doing, and low needs weaken
//          it. Resting agents consume rations from their nation's store.
// ============================================================================

#ifndef APP_NEED_H
#define APP_NEED_H

#include "app/task.h"

#include "core/table.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Table:    NeedTable
// Purpose:  The needs of each agent, each from 0.0, nothing left, to 1.0, full.
// Key:      actor_id
// Order:    clustered on actor_id, ascending; rows are only ever appended
// Lifetime: filled by population_init; updated by need_update and when an agent
//           consumes rations; room set up by need_table_init from the population's
//           arena, which releases it
// Notes:    An agent has a row here exactly when it steers itself, so judges have
//           none and never weaken.
// ----------------------------------------------------------------------------
typedef struct NeedTable
{
    // Number of rows stored.
    s32 row_count;

    // Number of rows the columns can hold.
    s32 row_capacity;

    // [PK] [FK -> ActorTable.actor_id] Agent the needs belong to.
    s32 *actor_id;

    // How fed the agent is.
    f32 *food;

    // How watered the agent is.
    f32 *water;

    // How rested the agent is.
    f32 *energy;
} NeedTable;

// ----------------------------------------------------------------------------
// Function: need_table_insert
// Purpose:  Appends an agent with every need full.
// Params:   table    - table to insert into
//           actor_id - key of the agent; must be greater than every key in the
//                      table
// Returns:  The row at which the entry was stored.
// Reads:    arguments only
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
s32 need_table_insert(NeedTable *table,
                      s32 actor_id);

// ----------------------------------------------------------------------------
// Function: need_table_find_row
// Purpose:  Looks up an agent's needs.
// Params:   table    - table to search
//           actor_id - key to look up
// Returns:  The row, or TABLE_ROW_NONE.
// Reads:    table.actor_id
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 need_table_find_row(const NeedTable *table,
                        s32 actor_id);

// ----------------------------------------------------------------------------
// Function: need_get_strength
// Purpose:  Finds how strong an agent is, going by its lowest need. It is at full
//           strength until that need falls below NEED_WEAK_BELOW, then weakens
//           steadily down to NEED_STRENGTH_MIN when the need runs out.
// Params:   food   - how fed the agent is
//           water  - how watered the agent is
//           energy - how rested the agent is
// Returns:  The strength, from NEED_STRENGTH_MIN to 1.0.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
f32 need_get_strength(f32 food,
                      f32 water,
                      f32 energy);

// ----------------------------------------------------------------------------
// Function: need_table_init
// Purpose:  Sets up an empty need table with room for a number of rows, its columns
//           taken from an arena. The table is released with the arena.
// Params:   table    - table to set up
//           arena    - arena of the table's database
//           capacity - most rows the table will ever hold
// Returns:  nothing
// Reads:    nothing
// Writes:   table: every column, row_capacity; arena.used
// ----------------------------------------------------------------------------
void need_table_init(NeedTable *table,
                     MemoryArena *arena,
                     s32 capacity);

// ----------------------------------------------------------------------------
// Function: need_table_delete_row
// Purpose:  Removes one row, the agent's needs, keeping the order of the rest.
// Params:   table - table to edit
//           row   - row to remove, 0 <= row < row_count
// Returns:  nothing
// Reads:    table.row_count
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
void need_table_delete_row(NeedTable *table,
                           s32 row);

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Function: need_update
// Purpose:  Advances every agent's needs by one simulation step and sets its
//           strength from them.
// Params:   population - population database
// Returns:  nothing
// Reads:    actor.activity, ACTIVITY_TABLE, actor.position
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
