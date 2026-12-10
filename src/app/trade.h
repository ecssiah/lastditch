// ============================================================================
// File:    src/app/trade.h
// Layer:   app
// Purpose: Trading: a ship visits each nation's platform in turn with a stock of
//          rations and water, and docks beside it. Under the Trade rule agents carry
//          server blocks to the trader, from the stock on the platform first and then
//          from the nation's piles, and wait their turn in line. The trader deals with
//          one at a time, crediting components to the nation and selling provisions, and
//          they carry what they bought to the nation's storage block.
// ============================================================================

#ifndef APP_TRADE_H
#define APP_TRADE_H

#include "app/data/actor_reference.h"
#include "app/task.h"
#include "core/geometry.h"
#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Function: trade_init_ships
// Purpose:  Puts every nation's ship into its round, each at a different point so
//           that they do not all dock at once.
// Params:   population - population database
// Returns:  nothing
// Reads:    NATION_DIRECTION
// Writes:   population.ship
// ----------------------------------------------------------------------------
void trade_init_ships(struct Population *population);

// ----------------------------------------------------------------------------
// Function: trade_update_ships
// Purpose:  Advances every ship and trader by one simulation step. A ship restocks
//           while it is away, comes down from one side to dock beside its nation's
//           platform; its trader walks out of the hold, waits to trade and walks back, and the
//           ship carries on out the other side. The player is warned as the ship of
//           its own nation draws near.
// Params:   population - population database
// Returns:  nothing
// Reads:    SHIP_PHASE_STEPS, SHIP_WARNING_TABLE, NATION_DIRECTION, population.judge_id
// Writes:   population.ship, population.message
// ----------------------------------------------------------------------------
void trade_update_ships(struct Population *population);

// ----------------------------------------------------------------------------
// Function: trade_steps_until_open
// Purpose:  Finds how long a nation has until its trader is ready.
// Params:   population - population database
//           nation     - nation served
// Returns:  The simulation steps left, or 0 while the trader is trading. A ship
//           that has closed counts the steps to its next visit.
// Reads:    population.ship, SHIP_PHASE_STEPS
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 trade_steps_until_open(const struct Population *population,
                           NationType nation);

// ----------------------------------------------------------------------------
// Function: trade_get_pile_value
// Purpose:  Adds up the components of the server blocks a nation has to trade: those
//           in its stash piles and those standing on its platform.
// Params:   world  - the world to read
//           nation - nation whose temple and platform are meant
// Returns:  The number of components.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 trade_get_pile_value(const struct World *world,
                         NationType nation);

// ----------------------------------------------------------------------------
// Function: trade_agent_carries_provisions
// Purpose:  Tests whether an agent carries rations or water.
// Params:   population - population database
//           actor_id   - the agent
// Returns:  true when it has provisions to store. An actor without an inventory
//           row has none.
// Reads:    population.inventory
// Writes:   nothing
// ----------------------------------------------------------------------------
int trade_agent_carries_provisions(const struct Population *population,
                                   s32 actor_id);

// ----------------------------------------------------------------------------
// Function: trade_append_store_tasks
// Purpose:  Gives an agent the tasks that take its provisions to the storage block.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    world.cell.block_type, actor.position, actor.nation_type
// Writes:   population.tasks
// ----------------------------------------------------------------------------
void trade_append_store_tasks(const struct World *world,
                              struct Population *population,
                              s32 row,
                              s32 actor_row);

// ----------------------------------------------------------------------------
// Function: trade_find_platform_stock
// Purpose:  Finds a column of server blocks standing on a nation's platform: the
//           stock it starts with, a few steps from the trader.
// Params:   world   - the world to read
//           nation  - nation whose platform is meant
//           found_x - receives the column along X
//           found_y - receives the column along Y
// Returns:  false when none is left.
// Reads:    world.cell.block_type
// Writes:   found_x, found_y
// ----------------------------------------------------------------------------
int trade_find_platform_stock(const struct World *world,
                              NationType nation,
                              s32 *found_x,
                              s32 *found_y);

// ----------------------------------------------------------------------------
// Function: trade_plan
// Purpose:  What the Trade rule asks of an agent with no tasks: store the
//           provisions it carries, or else join the trader's line with its held block
//           or, when the nation can still pay for something, empty-handed, or else
//           fetch a block, from the platform's stock while it lasts and then from a
//           pile. An agent with nothing to offer waits on the platform.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    actor, population.inventory, population.nation_components,
//           world.cell.block_type
// Writes:   population.tasks, population.random
// ----------------------------------------------------------------------------
void trade_plan(struct World *world,
                struct Population *population,
                s32 row,
                s32 actor_row);

// ----------------------------------------------------------------------------
// Function: trade_update_take_block
// Purpose:  Takes the top server block of a pile into an agent's hands.
// Params:   world      - the world to edit
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE, whether the block was taken or someone else was first.
// Reads:    the task's cell, world.cell.block_type
// Writes:   actor.held_block, world blocks
// ----------------------------------------------------------------------------
TaskStatus trade_update_take_block(struct World *world,
                                   struct Population *population,
                                   s32 row,
                                   s32 actor_row);

// ----------------------------------------------------------------------------
// Function: trade_get_line_place
// Purpose:  Finds an agent's place in its trader's line: how many of its nation's agents
//           in line hold a lower ticket. An agent that leaves the line for any reason,
//           a new rule included, stops counting, so those behind it move up.
// Params:   population - population database
//           row        - row of the agent in the task table; its current task must be
//                        an offer that has taken a ticket
//           nation     - nation of the agent
// Returns:  The place, 0 for the front of the line.
// Reads:    population.tasks, actor.nation_type
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 trade_get_line_place(const struct Population *population,
                         s32 row,
                         NationType nation);

// ----------------------------------------------------------------------------
// Function: trade_get_line_spot
// Purpose:  Finds where a place in a trader's line stands. The line runs straight back
//           from the trader towards the tower.
// Params:   nation - nation served
//           place  - place in line, 0 for the front
// Returns:  The cell.
// Reads:    NATION_DIRECTION
// Writes:   nothing
// ----------------------------------------------------------------------------
IVec2 trade_get_line_spot(NationType nation,
                          s32 place);

// ----------------------------------------------------------------------------
// Function: trade_update_offer
// Purpose:  One step of standing in the trader's line. The agent takes a ticket, walks
//           to its place and faces the trader, moving up as those ahead finish. The
//           trader deals with one agent at a time: at the front, once the trader is at
//           its post, it takes TRADE_DEAL_STEPS to hand over the held block for its
//           components and to buy all the agent can carry of whichever provision the
//           nation has least of. Everyone waits while a sold out trader is there, for
//           the next ship.
// Params:   world      - not used
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE after dealing, or when it reaches the front with nothing to pay with,
//           FAILED when there is no way to its place, else RUNNING.
// Reads:    population.ship, population.tasks, population.path,
//           population.nation_components, actor.held_block
// Writes:   population.ship, population.nation_components, population.inventory,
//           population.path, actor.held_block, actor.rotation_target, the task
// ----------------------------------------------------------------------------
TaskStatus trade_update_offer(struct World *world,
                              struct Population *population,
                              s32 row,
                              s32 actor_row);

// ----------------------------------------------------------------------------
// Function: trade_update_store
// Purpose:  Moves all the provisions an agent carries into its nation's store.
//           This task finishes when a new rule is given, so bought provisions
//           always reach the store.
// Params:   world      - not used
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  TASK_STATUS_DONE.
// Reads:    population.inventory
// Writes:   population.inventory, population.nation_rations,
//           population.nation_water
// ----------------------------------------------------------------------------
TaskStatus trade_update_store(struct World *world,
                              struct Population *population,
                              s32 row,
                              s32 actor_row);

#endif
