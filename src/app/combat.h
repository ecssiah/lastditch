// ============================================================================
// File:    src/app/combat.h
// Layer:   app
// Purpose: The fighting in the tower and the projectile table. Fighters carry
//          firearms that fire projectiles, and everyone wears a personal shield that
//          takes the hits and loses some of its charge to each. Once it has none left,
//          the next hit kills. A fighter looks out for its enemies, the raiders for the
//          tribes' agents and the tribes' armed agents for the raiders, and shoots at
//          those it sees within range. A tribe's agent with no firearm runs for the roof
//          instead. The dead keep what they had, and any agent, of a tribe or not, can
//          take it from them.
// ============================================================================

#ifndef APP_COMBAT_H
#define APP_COMBAT_H

#include "app/constants.h"
#include "app/item.h"
#include "app/task.h"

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

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Function: combat_make_firearm
// Purpose:  Makes a firearm of a level: the higher it is, the harder and truer it
//           shoots.
// Params:   level - level of the firearm, from 1
// Returns:  The firearm.
// Reads:    the firearm constants
// Writes:   nothing
// ----------------------------------------------------------------------------
Item combat_make_firearm(s32 level);

// ----------------------------------------------------------------------------
// Function: combat_make_shield
// Purpose:  Makes a fully charged personal shield of a level: the higher it is, the
//           more it takes.
// Params:   level - level of the shield, from 1
// Returns:  The shield.
// Reads:    the shield constants
// Writes:   nothing
// ----------------------------------------------------------------------------
Item combat_make_shield(s32 level);

// ----------------------------------------------------------------------------
// Function: combat_get_worn
// Purpose:  Finds an item of a type an actor wears in its slot, to read or change.
// Params:   population - population database
//           actor_row  - row of the actor
//           type       - ITEM_TYPE_FIREARM or ITEM_TYPE_SHIELD
// Returns:  The item, or NULL when the actor wears none.
// Reads:    population.equipment, ITEM_EQUIPMENT_SLOT
// Writes:   nothing
// ----------------------------------------------------------------------------
Item *combat_get_worn(struct Population *population,
                      s32 actor_row,
                      ItemType type);

// ----------------------------------------------------------------------------
// Function: combat_are_enemies
// Purpose:  Tests whether two actors fight each other: both alive, one a raider
//           and the other an agent of a tribe. Judges are not fought.
// Params:   population - population database
//           row        - row of one actor
//           other      - row of the other
// Returns:  true when they are enemies.
// Reads:    actor.actor_type, actor.condition
// Writes:   nothing
// ----------------------------------------------------------------------------
int combat_are_enemies(const struct Population *population,
                       s32 row,
                       s32 other);

// ----------------------------------------------------------------------------
// Function: combat_strike
// Purpose:  Lands a hit on an actor: its shield, if it has charge left, takes the
//           damage and loses that share of its charge; if not, the hit kills it.
//           The hit holds off the shield's recharge (see combat_update). An armed
//           actor hit by an enemy with none of its own in its sights turns on the
//           one who shot it; a tribe's agent with no firearm, or with less than
//           COMBAT_RETREAT_SHARE of its shield's charge left, flees.
// Params:   population  - population database
//           victim_row  - row of the actor hit
//           shooter_row - row of the one who fired
//           damage      - damage of the hit
//           now         - world time, in seconds since the world began
// Returns:  nothing
// Reads:    population.equipment, actor.target_id, population.combat_step
// Writes:   the victim's shield, actor.struck_step, actor.target_id; see
//           combat_kill and combat_flee
// ----------------------------------------------------------------------------
void combat_strike(struct Population *population,
                   s32 victim_row,
                   s32 shooter_row,
                   f32 damage,
                   s64 now);

// ----------------------------------------------------------------------------
// Function: combat_kill
// Purpose:  Kills an actor. It stops where it is, gives up what it was doing and
//           where it was going, and falls; its body keeps everything it had until
//           it decays, LIFE_BODY_DECAY_SECONDS later (see life_update).
// Params:   population - population database
//           row        - row of the actor
//           now        - world time, in seconds since the world began
// Returns:  nothing
// Reads:    population.tasks, population.path
// Writes:   actor.condition, actor.death_seconds, actor.target_id, actor.velocity,
//           actor.is_kinematic, actor.climb_direction, population.tasks,
//           population.path
// ----------------------------------------------------------------------------
void combat_kill(struct Population *population,
                 s32 row,
                 s64 now);

// ----------------------------------------------------------------------------
// Function: combat_flee
// Purpose:  Sends an agent running for the roof: it gives up what it was doing,
//           putting back any plating it carries, walks to the rim of the nearest
//           elevator access on the roof, and stays there FLEE_REST_STEPS before it
//           goes back to work. One already fleeing keeps on, and one that stays
//           put never flees.
// Params:   population - population database
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    actor.position, population.tasks
// Writes:   population.tasks; see construction_return_load
// ----------------------------------------------------------------------------
void combat_flee(struct Population *population,
                 s32 actor_row);

// ----------------------------------------------------------------------------
// Function: combat_update
// Purpose:  One simulation step of the fighting: every living shield that has gone
//           SHIELD_RECHARGE_DELAY_STEPS unhit recharges, filling from empty in
//           SHIELD_RECHARGE_SECONDS; every armed fighter keeps its eye
//           on its enemy, or looks out for one, and fires at it when its firearm
//           is ready; a tribe's agent with no firearm that sees a raider flees;
//           then every projectile flies on, and strikes what it meets. A raider
//           that finds an enemy drops what it was doing to go after it.
// Params:   world      - the world to look and shoot through
//           population - population database
// Returns:  nothing
// Reads:    world.cell.block_type, actor.position, actor.movement_yaw,
//           actor.struck_step, population.equipment
// Writes:   the shields, actor.target_id, actor.fire_cooldown, actor.rotation_target,
//           population.projectile, population.hostile_random, population.combat_step;
//           see combat_strike
// ----------------------------------------------------------------------------
void combat_update(struct World *world,
                   struct Population *population);

// ----------------------------------------------------------------------------
// Function: combat_can_loot
// Purpose:  Tests whether an agent would take anything from a body: a firearm or a
//           shield it lacks or that is better than its own, or anything the body
//           carries that it has room for. Hats and crowns are left on the dead.
// Params:   population - population database
//           looter_row - row of the agent
//           body_row   - row of the body
// Returns:  true when it would.
// Reads:    population.equipment, population.inventory, actor.condition
// Writes:   nothing
// ----------------------------------------------------------------------------
int combat_can_loot(const struct Population *population,
                    s32 looter_row,
                    s32 body_row);

// ----------------------------------------------------------------------------
// Function: combat_loot
// Purpose:  Has an agent take from a body what combat_can_loot says it would: it
//           wears a firearm or shield it lacks, swaps its own for a better one,
//           leaving its old one on the body, and carries everything else it has
//           room for.
// Params:   population - population database
//           looter_row - row of the agent
//           body_row   - row of the body
// Returns:  The number of items taken.
// Reads:    population.equipment, population.inventory
// Writes:   population.equipment, population.inventory
// ----------------------------------------------------------------------------
s32 combat_loot(struct Population *population,
                s32 looter_row,
                s32 body_row);

// ----------------------------------------------------------------------------
// Function: combat_append_loot_tasks
// Purpose:  Sends an agent to the nearest body in its view, on its floor, that it
//           would take something from and that nobody else is on the way to.
// Params:   world      - the world to look through
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  true when it was sent, with a walk to the body and the looting after.
// Reads:    population.actor_grid; actor.position, actor.movement_yaw, actor.condition,
//           population.tasks; see combat_can_loot
// Writes:   population.tasks
// ----------------------------------------------------------------------------
int combat_append_loot_tasks(const struct World *world,
                             struct Population *population,
                             s32 row,
                             s32 actor_row);

// ----------------------------------------------------------------------------
// Function: combat_update_loot
// Purpose:  Task update for TASK_TYPE_LOOT, whose x is the body's actor_id: takes
//           what the agent would from the body, once it stands beside it.
// Params:   world      - not used
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  TASK_STATUS_DONE once it has looked; TASK_STATUS_FAILED when the body is
//           out of reach.
// Reads:    the agent's current task, actor.position
// Writes:   see combat_loot
// ----------------------------------------------------------------------------
TaskStatus combat_update_loot(struct World *world,
                              struct Population *population,
                              s32 row,
                              s32 actor_row);

// ----------------------------------------------------------------------------
// Function: combat_update_engage
// Purpose:  Task update for TASK_TYPE_ENGAGE: closes on the actor's enemy until it
//           is near enough and in sight, and then stands and faces it, while
//           combat_update does the shooting. One that stays put only turns to face it.
//           Routes after an enemy that moves are asked for again every COMBAT_CHASE_STEPS,
//           the task's counter.
// Params:   world      - the world to look through
//           population - population database
//           row        - row of the actor in the task table
//           actor_row  - row of the actor in the actor table
// Returns:  TASK_STATUS_DONE once the enemy is dead, gone from the floor, too far
//           off or out of reach.
// Reads:    actor.target_id, actor.position, population.path.status
// Writes:   the task's counter, actor.target_id, actor.rotation_target,
//           population.path
// ----------------------------------------------------------------------------
TaskStatus combat_update_engage(struct World *world,
                                struct Population *population,
                                s32 row,
                                s32 actor_row);

// ----------------------------------------------------------------------------
// Function: combat_update_flee
// Purpose:  Task update for TASK_TYPE_FLEE: walks to the task's cell on the roof.
// Params:   world      - not used
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - not used
// Returns:  DONE on arrival, FAILED when there is no way there, else RUNNING.
// Reads:    the agent's current task, population.path.status
// Writes:   the task's phase, population.path
// ----------------------------------------------------------------------------
TaskStatus combat_update_flee(struct World *world,
                              struct Population *population,
                              s32 row,
                              s32 actor_row);

#endif
