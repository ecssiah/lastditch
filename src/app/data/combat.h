// ============================================================================
// File:    src/app/data/combat.h
// Layer:   app
// Purpose: The tables of the fighting in the tower: the projectiles in flight, the
//          hoverbikes the raiders ride to and from the breaches in the outer
//          walls, and the breaches themselves. Each is a pool of fixed capacity, held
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
// Enum:    HoverbikePhase
// Purpose: Domain of HoverbikeTable.phase: where a hoverbike is in its one trip.
// ----------------------------------------------------------------------------
typedef enum HoverbikePhase
{
    // Flying in down the street in front of its breach, and turning in to it.
    HOVERBIKE_PHASE_ARRIVING,
    // Hanging at the breach while its rider gets out, or in.
    HOVERBIKE_PHASE_UNLOADING,
    // Backing out into the street and flying away down it.
    HOVERBIKE_PHASE_LEAVING
} HoverbikePhase;

// ----------------------------------------------------------------------------
// Table:    HoverbikeTable
// Purpose:  One row per hoverbike on a trip to a breach in the tower's outer wall,
//           each the raider's own: a small enclosed craft that flies down the street
//           in front of the breach, among the city's towers, and turns in to it. It
//           makes one trip, in and away: a new raider rides it in and gets out into
//           the tower, or it comes in empty for one waiting at the breach, who gets
//           in and rides it away.
// Key:      slot number; a slot is free while is_active is zero
// Order:    none; a new trip takes the first free slot
// Lifetime: starts empty, all slots free; a slot is taken when a raider is sent
//           for and freed when its hoverbike has flown away; never allocated or released
// ----------------------------------------------------------------------------
typedef struct HoverbikeTable
{
    // Non-zero while the slot holds a hoverbike on its trip.
    u8 is_active[HOVERBIKE_CAPACITY];
    // HoverbikePhase of the hoverbike.
    u8 phase[HOVERBIKE_CAPACITY];
    // Simulation steps left in the phase.
    s32 steps_left[HOVERBIKE_CAPACITY];
    // [FK -> BreachTable row] Breach it flies to.
    s32 breach[HOVERBIKE_CAPACITY];
    // [FK -> ActorTable.actor_id] Raider it comes to take away, or TABLE_KEY_NONE
    // for a hoverbike that brings a new one.
    s32 passenger_id[HOVERBIKE_CAPACITY];
    // Non-zero while a raider rides it: a new one on the way in, or one taken
    // away on the way out.
    u8 has_rider[HOVERBIKE_CAPACITY];
    // Which way down the street in front of its breach the hoverbike comes from, or
    // goes to: 1 or -1, along the street's axis.
    s8 street_side[HOVERBIKE_CAPACITY];
    // Heading of the hoverbike, in degrees, turning smoothly towards the way it flies.
    f32 yaw[HOVERBIKE_CAPACITY];
    // Bottom center of the hoverbike in world space, one column per axis.
    f32 position[AXIS_COUNT][HOVERBIKE_CAPACITY];
} HoverbikeTable;

// ----------------------------------------------------------------------------
// Constants: breach capacity
// Purpose:   How many breaches the tower's outer walls have.
// ----------------------------------------------------------------------------
// Breaches in the walls of all the tower's floors.
#define BREACH_CAPACITY (TOWER_FLOOR_COUNT * BREACHES_PER_FLOOR)

// ----------------------------------------------------------------------------
// Table:    BreachTable
// Purpose:  The gaps broken through the outer walls of the tower's floors, where
//           hoverbikes put raiders in. Each is BREACH_WIDTH cells wide and open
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
    // Cell just inside the breach along X, where a raider steps in.
    s32 x[BREACH_CAPACITY];
    // Cell just inside the breach along Y.
    s32 y[BREACH_CAPACITY];
} BreachTable;

#endif
