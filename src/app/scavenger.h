// ============================================================================
// File:    src/app/scavenger.h
// Layer:   app
// Purpose: The scavengers of the tower: unaffiliated agents after the same server
//          parts as the tribes, who fight the tribes' agents that come down to
//          their floors. Each keeps to its floor. The deeper the floor, the more of
//          them there are and the higher their level, so that the lower floors are
//          the hardest to scavenge. Small ships bring new ones to the breaches in
//          the outer walls, slowly, to fill the floors back up. Not to be confused
//          with app/scavenge.h, the tribes' own scavenging.
// ============================================================================

#ifndef APP_SCAVENGER_H
#define APP_SCAVENGER_H

#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Function: scavenger_get_floor_quota
// Purpose:  Tells how many scavengers a floor holds when it is full: a few on the
//           floors just below the roof, more on each further down.
// Params:   floor_number - the floor
// Returns:  The number; zero for the roof and above.
// Reads:    the scavenger constants
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 scavenger_get_floor_quota(s32 floor_number);

// ----------------------------------------------------------------------------
// Function: scavenger_get_floor_level
// Purpose:  Tells the level of the scavengers of a floor, and of their firearms and
//           shields: SCAVENGER_LEVEL_BASE just below the roof, one more for each floor
//           further down.
// Params:   floor_number - the floor, below the roof
// Returns:  The level.
// Reads:    the scavenger constants
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 scavenger_get_floor_level(s32 floor_number);

// ----------------------------------------------------------------------------
// Function: scavenger_count_on_floor
// Purpose:  Counts the living scavengers that keep to a floor.
// Params:   population   - population database
//           floor_number - the floor
// Returns:  The number.
// Reads:    actor.actor_type, actor.condition, actor.home_floor
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 scavenger_count_on_floor(const struct Population *population,
                             s32 floor_number);

// ----------------------------------------------------------------------------
// Function: scavenger_spawn
// Purpose:  Puts a new scavenger of a floor's level on that floor, standing in a
//           cell, armed with a firearm and wearing a shield of its level, and gives
//           it the rows every agent that steers itself has.
// Params:   population   - population database
//           floor_number - floor it keeps to
//           x            - cell it stands in along X
//           y            - cell it stands in along Y
//           yaw          - its heading, in degrees
// Returns:  The row of the scavenger in the actor table.
// Reads:    population.actor.id_sequence
// Writes:   population.actor, population.tasks, population.path,
//           population.inventory, population.equipment
// ----------------------------------------------------------------------------
s32 scavenger_spawn(struct Population *population,
                    s32 floor_number,
                    s32 x,
                    s32 y,
                    f32 yaw);

// ----------------------------------------------------------------------------
// Function: scavenger_spawn_at_level
// Purpose:  Puts a new scavenger of a given level on a floor, as scavenger_spawn
//           does, armed and shielded at that level whatever the floor.
// Params:   population   - population database
//           floor_number - floor it keeps to
//           x            - cell it stands in along X
//           y            - cell it stands in along Y
//           yaw          - its heading, in degrees
//           level        - its level, from 1
// Returns:  The row of the scavenger in the actor table.
// Reads:    see scavenger_spawn
// Writes:   see scavenger_spawn
// ----------------------------------------------------------------------------
s32 scavenger_spawn_at_level(struct Population *population,
                             s32 floor_number,
                             s32 x,
                             s32 y,
                             f32 yaw,
                             s32 level);

// ----------------------------------------------------------------------------
// Function: scavenger_update
// Purpose:  One simulation step of the scavengers' coming: the first time, every
//           tower floor is given its full number of them, standing about it; after
//           that, every SCAVENGER_ARRIVAL_STEPS a drop ship is sent to a breach of a
//           floor that has lost some, and each ship flies in, puts its scavenger
//           in through the breach and flies away. Nothing happens while
//           population.scavengers_are_enabled is clear.
// Params:   world      - the world, for its floors and breaches
//           population - population database
// Returns:  nothing
// Reads:    world.area, world.breach, world.cell.block_type
// Writes:   population.drop_ship, population.scavenger_arrival_wait,
//           population.scavengers_are_placed, population.hostile_random; see
//           scavenger_spawn
// ----------------------------------------------------------------------------
void scavenger_update(const struct World *world,
                      struct Population *population);

// ----------------------------------------------------------------------------
// Function: scavenger_plan
// Purpose:  What a scavenger with no tasks does: goes after its enemy if it has one,
//           or else loots a body in view, or else roams its floor and stands a
//           while, looking out for the tribes' agents. One that stays put only
//           stands and fights.
// Params:   world      - the world to look through
//           population - population database
//           row        - row of the scavenger in the task table
//           actor_row  - row of the scavenger in the actor table
// Returns:  nothing
// Reads:    actor.target_id, actor.home_floor; see combat_append_loot_tasks
// Writes:   population.tasks, population.hostile_random
// ----------------------------------------------------------------------------
void scavenger_plan(struct World *world,
                    struct Population *population,
                    s32 row,
                    s32 actor_row);

#endif
