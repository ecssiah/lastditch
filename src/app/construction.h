// ============================================================================
// File:    src/app/construction.h
// Layer:   app
// Purpose: The tasks of construction under the Develop rule. A nation first raises
//          a plating station from server blocks. Agents then recover metal plating
//          from server blocks there and grow buildings on its quarter of the roof, a
//          room or a hallway at a time: rooms on to rooms, rooms on rooms' roofs, and
//          hallways between rooms that face each other, each building keeping its
//          distance from the others. They build one vertical slice at a time: an agent
//          gets the parts for a whole slice and then builds it up block by block, so no
//          slice is ever left half done. Nobody tells an agent what to do next: each
//          one looks at what its nation's buildings still lack, and grows them from
//          the rooms it has in sight.
// ============================================================================

#ifndef APP_CONSTRUCTION_H
#define APP_CONSTRUCTION_H

#include "app/data/actor_reference.h"
#include "app/data/block_reference.h"

#include "app/task.h"
#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Function: construction_plan
// Purpose:  What the Develop rule asks of an agent with no tasks: put to use what it
//           holds, put away its provisions and feed itself, and then do the first
//           thing its nation lacks: a plating station, plating or blocks in the
//           building. It fetches server blocks from the platform or the piles, or
//           scavenges for them if there are none.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  false, adding no tasks, when the nation has nothing left to build and the
//           agent holds nothing.
// Reads:    actor.held_block, population.nation_plating, population.structure,
//           population.structure_slice, world.cell.block_type
// Writes:   population.tasks, population.structure, population.structure_slice,
//           population.random
// ----------------------------------------------------------------------------
int construction_plan(struct World *world,
                      struct Population *population,
                      s32 row,
                      s32 actor_row);

// ----------------------------------------------------------------------------
// Function: construction_return_load
// Purpose:  Puts the plating an agent carries back with its nation's, when it has to
//           abandon its tasks, so that no plating is ever lost.
// Params:   population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    the agent's tasks, actor.nation_type
// Writes:   population.nation_plating, population.inventory
// ----------------------------------------------------------------------------
void construction_return_load(struct Population *population,
                              s32 row,
                              s32 actor_row);

// ----------------------------------------------------------------------------
// Function: construction_nation_has_work
// Purpose:  Tests whether a nation has building left to do: a project unfinished, or
//           room to grow its buildings, unless it found none the last time it looked
//           and is waiting to look again.
// Params:   population - population database
//           nation     - nation to query
// Returns:  true when it has.
// Reads:    population.structure, population.nation_construction_wait
// Writes:   nothing
// ----------------------------------------------------------------------------
int construction_nation_has_work(const struct Population *population,
                                 NationType nation);

// ----------------------------------------------------------------------------
// Function: construction_block_is_built
// Purpose:  Tests whether any building has been built with a block chosen when it was
//           set: a generation of an insignia.
// Params:   population - population database
//           block_type - block to look for
// Returns:  true when a slice has taken the block.
// Reads:    population.structure_slice
// Writes:   nothing
// ----------------------------------------------------------------------------
int construction_block_is_built(const struct Population *population,
                                BlockType block_type);

// ----------------------------------------------------------------------------
// Function: construction_describe_work
// Purpose:  Finds what an agent says of the construction work it is doing.
// Params:   population - population database
//           actor_id   - the agent
// Returns:  What it says, or NULL when it is doing no such work.
// Reads:    population.tasks
// Writes:   nothing
// ----------------------------------------------------------------------------
const char *construction_describe_work(const struct Population *population,
                                       s32 actor_id);

// ----------------------------------------------------------------------------
// Function: construction_update_raise
// Purpose:  One step of working a held server block into the nation's plating
//           station. The station stands once it has taken PLATING_STATION_PARTS blocks.
// Params:   world      - the world to edit
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE once the block is used or the station already stands, else RUNNING.
// Reads:    actor.held_block, world.cell.block_type
// Writes:   the task's counter, actor.held_block, population.nation_station_parts,
//           world blocks
// ----------------------------------------------------------------------------
TaskStatus construction_update_raise(struct World *world,
                                     struct Population *population,
                                     s32 row,
                                     s32 actor_row);

// ----------------------------------------------------------------------------
// Function: construction_update_recover
// Purpose:  One step of recovering plating from a held server block at the station.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE once the block is used, FAILED when there is no station, else RUNNING.
// Reads:    actor.held_block, world.cell.block_type
// Writes:   the task's counter, actor.held_block, population.nation_plating
// ----------------------------------------------------------------------------
TaskStatus construction_update_recover(struct World *world,
                                       struct Population *population,
                                       s32 row,
                                       s32 actor_row);

// ----------------------------------------------------------------------------
// Function: construction_update_form
// Purpose:  One step of getting the plating for the agent's chosen slice at the station.
//           When it is done the plating is in its inventory, its hands are still free,
//           and the task becomes building the slice.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE when the plating for the whole slice is no longer there, else RUNNING.
// Reads:    population.nation_plating, population.structure_slice, world.cell.block_type
// Writes:   the agent's tasks, population.inventory, population.nation_plating
// ----------------------------------------------------------------------------
TaskStatus construction_update_form(struct World *world,
                                    struct Population *population,
                                    s32 row,
                                    s32 actor_row);

// ----------------------------------------------------------------------------
// Function: construction_update_build
// Purpose:  One step of building a slice: walks to where it can be built, then adds its
//           cells from the bottom up, taking CONSTRUCTION_SET_STEPS over each. This task
//           finishes when a new rule is given, so no slice is left half built.
// Params:   world      - the world to edit
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE once the slice is built, or abandoned before its first cell, else RUNNING.
// Reads:    population.inventory, population.structure_slice,
//           population.nation_insignia_block, world.cell.block_type
// Writes:   the agent's tasks, population.inventory, population.nation_plating,
//           population.structure, population.structure_slice, world blocks, world.ladder;
//           see world_add_floor_above
// ----------------------------------------------------------------------------
TaskStatus construction_update_build(struct World *world,
                                     struct Population *population,
                                     s32 row,
                                     s32 actor_row);

#endif
