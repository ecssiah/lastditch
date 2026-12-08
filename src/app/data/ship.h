// ============================================================================
// File:    src/app/data/ship.h
// Layer:   app
// Purpose: The ship table: the trading ship that visits each nation's platform
//          and the trader who steps out of it.
// ============================================================================

#ifndef APP_DATA_SHIP_H
#define APP_DATA_SHIP_H

#include "app/data/actor_reference.h"

#include "core/geometry.h"
#include "core/table.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Enum:    ShipPhase
// Purpose: Domain of ShipTable.phase: where a ship is in its round. The phases
//          follow one another in this order and start over.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Reference: SHIP_PHASE_STEPS, SHIP_PHASE_NAME
// Purpose:   How many simulation steps each phase lasts, and what it is called
//            when shown to the player.
// Key:       ShipPhase
// Order:     rows in ShipPhase order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const s32 SHIP_PHASE_STEPS[SHIP_PHASE_COUNT];
extern const char *const SHIP_PHASE_NAME[SHIP_PHASE_COUNT];

// ----------------------------------------------------------------------------
// Table:    ShipTable
// Purpose:  One ship per nation, serving that nation's platform alone.
// Key:      row number, which is the NationType served
// Order:    rows in NationType order
// Lifetime: filled by population_init; updated by trade_update_ships and by each
//           purchase; released by ship_table_free
// ----------------------------------------------------------------------------
typedef struct ShipTable
{
    // Number of rows stored.
    s32 row_count;
    // Number of rows the columns can hold.
    s32 row_capacity;
    // ShipPhase of the ship.
    u8 *phase;
    // Simulation steps left in the phase.
    s32 *steps_left;
    // Rations left to sell on this visit.
    s32 *ration_stock;
    // Water left to sell on this visit.
    s32 *water_stock;
    // Ticket the next agent to join this trader's line will get. Lower tickets are
    // served first.
    s32 *next_ticket;
    // Heading of the ship and trader, in degrees.
    f32 *yaw;
    // Bottom center of the ship in world space, one column per axis.
    f32 *position[AXIS_COUNT];
    // Center of the trader in world space, one column per axis.
    f32 *trader_position[AXIS_COUNT];
} ShipTable;

// ----------------------------------------------------------------------------
// Function: ship_table_insert
// Purpose:  Appends the ship of the next nation, away with no stock.
// Params:   table      - table to insert into
//           steps_left - simulation steps until it first arrives
//           yaw        - heading of the ship, in degrees
// Returns:  The row at which the ship was stored.
// Reads:    arguments only
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
s32 ship_table_insert(ShipTable *table,
                      s32 steps_left,
                      f32 yaw);

// ----------------------------------------------------------------------------
// Function: ship_table_free
// Purpose:  Releases the storage of the table and resets it to empty.
// Params:   table - table to release
// Returns:  nothing
// Reads:    table
// Writes:   table
// ----------------------------------------------------------------------------
void ship_table_free(ShipTable *table);

#endif
