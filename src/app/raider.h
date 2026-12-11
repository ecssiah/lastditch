// ============================================================================
// File:    src/app/raider.h
// Layer:   app
// Purpose: The raiders of the tower: unaffiliated agents after the same server
//          parts as the tribes, who fight the tribes' agents that come down to
//          their floors. Each keeps to its floor. The deeper the floor, the more of
//          them there are and the higher their level, so that the lower floors are
//          the hardest to scavenge. Each comes and goes on a hoverbike of its own,
//          through the breaches in the outer walls, so that every floor keeps close
//          to its number of them. The tribes' own scavenging, under the Scavenge
//          rule, is app/scavenge.h.
// ============================================================================

#ifndef APP_RAIDER_H
#define APP_RAIDER_H

#include "app/task.h"
#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Function: raider_get_floor_quota
// Purpose:  Tells how many raiders a floor holds when it is full: a few on the
//           floors just below the roof, more on each further down.
// Params:   floor_number - the floor
// Returns:  The number; zero for the roof and above.
// Reads:    the raider constants
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 raider_get_floor_quota(s32 floor_number);

// ----------------------------------------------------------------------------
// Function: raider_get_floor_level
// Purpose:  Tells the level of the raiders of a floor, and of their firearms and
//           shields: RAIDER_LEVEL_BASE just below the roof, one more for each floor
//           further down.
// Params:   floor_number - the floor, below the roof
// Returns:  The level.
// Reads:    the raider constants
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 raider_get_floor_level(s32 floor_number);

// ----------------------------------------------------------------------------
// Function: raider_count_on_floor
// Purpose:  Counts the living raiders that keep to a floor and are staying on
//           it: those on their way out are left out, so that a newcomer is sent for
//           as soon as one decides to leave, and so are those holding their ground,
//           as debug spawns do.
// Params:   population   - population database
//           floor_number - the floor
// Returns:  The number.
// Reads:    actor.actor_type, actor.condition, actor.home_floor, actor.stays_put,
//           actor.stay_steps
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 raider_count_on_floor(const struct Population *population,
                          s32 floor_number);

// ----------------------------------------------------------------------------
// Function: raider_spawn
// Purpose:  Puts a new raider of a floor's level on that floor, standing in a
//           cell, armed with a firearm and wearing a shield of its level, and gives
//           it the rows every agent that steers itself has.
// Params:   population   - population database
//           floor_number - floor it keeps to
//           x            - cell it stands in along X
//           y            - cell it stands in along Y
//           yaw          - its heading, in degrees
// Returns:  The row of the raider in the actor table.
// Reads:    population.actor.id_sequence
// Writes:   population.actor, population.tasks, population.path,
//           population.inventory, population.equipment
// ----------------------------------------------------------------------------
s32 raider_spawn(struct Population *population,
                 s32 floor_number,
                 s32 x,
                 s32 y,
                 f32 yaw);

// ----------------------------------------------------------------------------
// Function: raider_spawn_at_level
// Purpose:  Puts a new raider of a given level on a floor, as raider_spawn
//           does, armed and shielded at that level whatever the floor.
// Params:   population   - population database
//           floor_number - floor it keeps to
//           x            - cell it stands in along X
//           y            - cell it stands in along Y
//           yaw          - its heading, in degrees
//           level        - its level, from 1
// Returns:  The row of the raider in the actor table.
// Reads:    see raider_spawn
// Writes:   see raider_spawn
// ----------------------------------------------------------------------------
s32 raider_spawn_at_level(struct Population *population,
                          s32 floor_number,
                          s32 x,
                          s32 y,
                          f32 yaw,
                          s32 level);

// ----------------------------------------------------------------------------
// Function: raider_send_hoverbike
// Purpose:  Sends a hoverbike with a new raider of a breach's floor aboard to that
//           breach, whether or not the floor is short of its number; a floor that
//           then holds too many sends the surplus away.
// Params:   world      - the world, for its breaches
//           population - population database
//           breach     - row of the breach
// Returns:  false, sending none, when every hoverbike is out or there is no room
//           left for another actor.
// Reads:    world.breach, population.hoverbike, population.actor
// Writes:   population.hoverbike
// ----------------------------------------------------------------------------
int raider_send_hoverbike(const struct World *world,
                          struct Population *population,
                          s32 breach);

// ----------------------------------------------------------------------------
// Function: raider_update
// Purpose:  One simulation step of the raiders' coming and going, which keeps
//           every floor close to its number of them. The first time, every tower
//           floor is given its full number, standing about it. After that each
//           raider's stay counts down, and a floor holding more than its number
//           sends its surplus away; every RAIDER_ARRIVAL_STEPS a wave of drop
//           hoverbikes brings new raiders to every floor short of its number; and
//           each hoverbike flies in down the street in front of its breach, its
//           rider getting out or the one leaving getting in, and flies off down
//           the street. Nothing happens while population.raiders_are_enabled is clear.
// Params:   world      - the world, for its floors and breaches
//           population - population database
// Returns:  nothing
// Reads:    world.area, world.breach, world.cell.block_type
// Writes:   population.hoverbike, population.raider_arrival_wait,
//           population.raiders_are_placed, population.hostile_random,
//           actor.stay_steps; see raider_spawn and population_remove_actor
// ----------------------------------------------------------------------------
void raider_update(const struct World *world,
                   struct Population *population);

// ----------------------------------------------------------------------------
// Function: raider_plan
// Purpose:  What a raider with no tasks does: goes after its enemy if it has one,
//           or else, its stay over, makes for the nearest breach of its floor to
//           leave, or else loots a body in view, or else roams its floor and stands
//           a while, looking out for the tribes' agents. One that stays put only
//           stands and fights, and never leaves.
// Params:   world      - the world to look through
//           population - population database
//           row        - row of the raider in the task table
//           actor_row  - row of the raider in the actor table
// Returns:  nothing
// Reads:    actor.target_id, actor.home_floor; see combat_append_loot_tasks
// Writes:   population.tasks, population.hostile_random
// ----------------------------------------------------------------------------
void raider_plan(struct World *world,
                 struct Population *population,
                 s32 row,
                 s32 actor_row);

// ----------------------------------------------------------------------------
// Function: raider_update_depart
// Purpose:  Task update for TASK_TYPE_DEPART, whose x is a breach of the
//           raider's floor: walks there, then waits, sending for a hoverbike to
//           take it away whenever none is on its way; the hoverbike removes it when
//           it comes.
// Params:   world      - the world, for its breaches
//           population - population database
//           row        - row of the raider in the task table
//           actor_row  - row of the raider in the actor table
// Returns:  TASK_STATUS_FAILED when the breach cannot be reached, else RUNNING; the
//           task ends with the raider.
// Reads:    the raider's current task, population.path.status,
//           population.hoverbike, world.breach, actor.position
// Writes:   the task's phase, population.path, population.hoverbike
// ----------------------------------------------------------------------------
TaskStatus raider_update_depart(struct World *world,
                                struct Population *population,
                                s32 row,
                                s32 actor_row);

#endif
