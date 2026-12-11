// ============================================================================
// File:    src/app/data/combat.h
// Layer:   app
// Purpose: The tables of the fighting in the tower: the projectiles in flight, the
//          small ships that bring scavengers to the breaches in the outer walls,
//          and the breaches themselves. Each is a pool of fixed capacity, held
//          whole in the database that owns it, so fighting never allocates.
// ============================================================================

#ifndef APP_DATA_COMBAT_H
#define APP_DATA_COMBAT_H

#include "app/data/constants.h"
#include "core/geometry.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Table:    ProjectileTable
// Purpose:  One row per projectile in flight, fired from a firearm. A projectile
//           flies straight until it strikes an enemy of its shooter or a block, or
//           runs out of range.
// Key:      slot number; a slot is free while is_active is zero
// Order:    none; a new projectile takes the first free slot
// Lifetime: starts empty, all slots free; a slot is taken when a firearm fires and
//           freed when its projectile stops; never allocated or released
// ----------------------------------------------------------------------------
typedef struct ProjectileTable
{
    // Non-zero while the slot holds a projectile in flight.
    u8 is_active[PROJECTILE_CAPACITY];
    // [FK -> ActorTable.actor_id] Who fired it.
    s32 shooter_id[PROJECTILE_CAPACITY];
    // Damage it does to what it strikes.
    f32 damage[PROJECTILE_CAPACITY];
    // Simulation steps it may still fly.
    s32 steps_left[PROJECTILE_CAPACITY];
    // Where it is, in world space, one column per axis.
    f32 position[AXIS_COUNT][PROJECTILE_CAPACITY];
    // Its velocity in cells per second, one column per axis.
    f32 velocity[AXIS_COUNT][PROJECTILE_CAPACITY];
} ProjectileTable;

// ----------------------------------------------------------------------------
// Enum:    DropShipPhase
// Purpose: Domain of DropShipTable.phase: where a drop ship is in its one trip.
// ----------------------------------------------------------------------------
typedef enum DropShipPhase
{
    // Flying in from out over the city to a breach.
    DROP_SHIP_PHASE_ARRIVING,
    // Hanging at the breach while its scavenger steps out.
    DROP_SHIP_PHASE_UNLOADING,
    // Flying away again.
    DROP_SHIP_PHASE_LEAVING
} DropShipPhase;

// ----------------------------------------------------------------------------
// Table:    DropShipTable
// Purpose:  One row per small ship bringing a scavenger to a breach in the tower's
//           outer wall. Each makes one trip: in, a scavenger out, and away.
// Key:      slot number; a slot is free while is_active is zero
// Order:    none; a new trip takes the first free slot
// Lifetime: starts empty, all slots free; a slot is taken when a scavenger is sent
//           for and freed when its ship has flown away; never allocated or released
// ----------------------------------------------------------------------------
typedef struct DropShipTable
{
    // Non-zero while the slot holds a ship on its trip.
    u8 is_active[DROP_SHIP_CAPACITY];
    // DropShipPhase of the ship.
    u8 phase[DROP_SHIP_CAPACITY];
    // Simulation steps left in the phase.
    s32 steps_left[DROP_SHIP_CAPACITY];
    // [FK -> BreachTable row] Breach it flies to.
    s32 breach[DROP_SHIP_CAPACITY];
    // Heading of the ship, in degrees: towards the tower.
    f32 yaw[DROP_SHIP_CAPACITY];
    // Bottom center of the ship in world space, one column per axis.
    f32 position[AXIS_COUNT][DROP_SHIP_CAPACITY];
} DropShipTable;

// ----------------------------------------------------------------------------
// Constants: breach capacity
// Purpose:   How many breaches the tower's outer walls have.
// ----------------------------------------------------------------------------
// Breaches in the walls of all the tower's floors.
#define BREACH_CAPACITY (TOWER_FLOOR_COUNT * BREACHES_PER_FLOOR)

// ----------------------------------------------------------------------------
// Table:    BreachTable
// Purpose:  The gaps broken through the outer walls of the tower's floors, where
//           drop ships put scavengers in. Each is BREACH_WIDTH cells wide and open
//           from the floor up to the beam under the floor above.
// Key:      row number
// Order:    by floor from the bottom, BREACHES_PER_FLOOR to a floor
// Lifetime: filled by world_init; read-only after; never allocated or released
// ----------------------------------------------------------------------------
typedef struct BreachTable
{
    // Number of rows stored.
    s32 row_count;
    // Floor the breach is on.
    s32 floor_number[BREACH_CAPACITY];
    // [FK -> Direction] Way out through the breach: the side of the tower it is in.
    u8 direction[BREACH_CAPACITY];
    // Cell just inside the breach along X, where a scavenger steps in.
    s32 x[BREACH_CAPACITY];
    // Cell just inside the breach along Y.
    s32 y[BREACH_CAPACITY];
} BreachTable;

#endif
