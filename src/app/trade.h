// ============================================================================
// File:    src/app/trade.h
// Layer:   app
// Purpose: Trading, and the ships: a ship visits each nation's platform in turn
//          with a stock of rations and water, and docks beside it, and its trader steps
//          out. Economic agents dealing with it carry server blocks to the trader, from
//          the stock on the platform first and then from the nation's piles, and wait
//          their turn in line. The trader deals with one at a time, crediting components
//          to the nation and selling provisions, and they carry what they bought to the
//          nation's storage block.
// ============================================================================

#ifndef APP_TRADE_H
#define APP_TRADE_H

#include "app/nation.h"
#include "app/task.h"

#include "core/geometry.h"
#include "core/types.h"

// Domain of Ship.phase: where a ship is in its round. The phases follow one another in this
// order and start over.
typedef enum ShipPhase
{
    // Out of sight, on its way back with fresh stock.
    SHIP_PHASE_AWAY,
    // Flying down from one side to the dock beside the platform.
    SHIP_PHASE_ARRIVING,
    // Docked: the trader walks out of the hold onto the platform.
    SHIP_PHASE_UNLOADING,
    // The trader stands on the platform and trades.
    SHIP_PHASE_OPEN,
    // The trader walks back into the hold.
    SHIP_PHASE_LOADING,
    // Flying away out the other side.
    SHIP_PHASE_LEAVING,
    // Number of phases.
    SHIP_PHASE_COUNT
} ShipPhase;

extern const s32 SHIP_PHASE_STEPS[SHIP_PHASE_COUNT];
extern const char *const SHIP_PHASE_NAME[SHIP_PHASE_COUNT];

// A ship serving one nation's platform alone. Population.ship holds one per nation, in NationType
// order.
typedef struct Ship
{
    // ShipPhase of the ship.
    u8 phase;

    // Simulation steps left in the phase.
    s32 steps_left;

    // Rations left to sell on this visit.
    s32 ration_stock;

    // Water left to sell on this visit.
    s32 water_stock;

    // Ticket the next agent to join this trader's line will get. Lower tickets are served first.
    s32 next_ticket;

    // Heading of the ship, in degrees.
    f32 yaw;

    // Bottom center of the ship in world space.
    Vec3 position;

    // [derived] Bottom center of the ship at the start of the last simulation step, to draw it
    // between steps.
    Vec3 previous_position;

    // [FK -> Agent.id] The ship's trader, an AGENT_ROLE_TRADER of the nation served, which the
    // ship system moves.
    s32 trader_id;
} Ship;

struct Agent;
struct World;
struct Population;

void trade_init_ships(struct Population *population);

void trade_update_ships(struct Population *population);

s32 trade_steps_until_open(const struct Population *population,
                           NationType nation);

s32 trade_get_pile_value(const struct World *world,
                         NationType nation);

int trade_agent_carries_provisions(const struct Population *population,
                                   const struct Agent *agent);

void trade_append_store_tasks(const struct World *world,
                              struct Population *population,
                              struct Agent *agent);

int trade_find_platform_stock(const struct World *world,
                              NationType nation,
                              s32 *found_x,
                              s32 *found_y);

void trade_plan(struct World *world,
                struct Population *population,
                struct Agent *agent);

TaskStatus trade_update_take_block(struct World *world,
                                   struct Population *population,
                                   struct Agent *agent);

s32 trade_get_line_place(const struct Population *population,
                         const struct Agent *agent,
                         NationType nation);

IVec2 trade_get_line_spot(NationType nation,
                          s32 place);

TaskStatus trade_update_offer(struct World *world,
                              struct Population *population,
                              struct Agent *agent);

TaskStatus trade_update_store(struct World *world,
                              struct Population *population,
                              struct Agent *agent);

#endif
