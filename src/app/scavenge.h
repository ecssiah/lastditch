// ============================================================================
// File:    src/app/scavenge.h
// Layer:   app
// Purpose: The scavenging behavior: agents go down the elevator, wander a floor
//          until they see a resource, pick it up, carry it to their temple and
//          stack it with similar blocks they can see there, or start a new pile
//          in the backmost free spot, then go back for more, until released
//          from the rule.
// ============================================================================

#ifndef APP_SCAVENGE_H
#define APP_SCAVENGE_H

#include "app/data/actor_reference.h"

#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Function: scavenge_begin
// Purpose:  Starts an agent scavenging, dropping its current route: an agent
//           still carrying something takes it home first; any other heads for
//           the floor being scavenged.
// Params:   world      - the world to act in
//           population - population database
//           actor_id   - agent to start
// Returns:  nothing
// Reads:    population.inventory, actor.nation_type, world.cell.block_type
// Writes:   population.scavenge, population.path, population.random
// Notes:    Does nothing for an actor without a scavenge row.
// ----------------------------------------------------------------------------
void scavenge_begin(const struct World* world, struct Population* population, s32 actor_id);

// ----------------------------------------------------------------------------
// Function: scavenge_get_stash_spot
// Purpose:  Finds a stash spot of a nation's temple. Spots are one layout
//           rotated to face the nation's direction, numbered from the back row,
//           farthest from the elevator, to the front. They lie two cells apart,
//           so the lanes between them stay walkable however high piles grow.
// Params:   nation_type - nation whose temple is meant
//           spot        - number of the spot,
//                         0 <= spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT
//           x           - receives the spot along X
//           y           - receives the spot along Y
// Returns:  false for a spot kept clear because it is at the nation's home.
// Reads:    NATION_DIRECTION
// Writes:   x, y
// ----------------------------------------------------------------------------
int scavenge_get_stash_spot(NationType nation_type, s32 spot, s32* x, s32* y);

// ----------------------------------------------------------------------------
// Function: scavenge_update
// Purpose:  Advances the trip of every agent whose nation is under Scavenge
//           Resources by one simulation step.
// Params:   world      - the world to act in; items picked up and put down
//                        change its blocks
//           population - population database
// Returns:  nothing
// Reads:    population.nation_rule, population.path, actor.position,
//           world.area, world.cell.block_type
// Writes:   population.scavenge, population.inventory, population.path,
//           population.random, world blocks through world_edit_block
// ----------------------------------------------------------------------------
void scavenge_update(struct World* world, struct Population* population);

#endif
