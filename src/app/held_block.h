// ============================================================================
// File:    src/app/held_block.h
// Layer:   app
// Purpose: The block an actor holds. An actor holds at most one, in front of it
//          where it can be seen, and these functions are the only way a block
//          moves between the world and an actor's hands. A held block has
//          nothing to do with an agent's personal possessions.
// ============================================================================

#ifndef APP_HELD_BLOCK_H
#define APP_HELD_BLOCK_H

#include "app/actor.h"
#include "app/actor_grid.h"

#include "core/geometry.h"
#include "core/types.h"

struct World;

// ----------------------------------------------------------------------------
// Function: held_block_pick_up
// Purpose:  Moves a block from the world into an actor's hands.
// Params:   world - world to take the block from
//           actor - actor table to update
//           row   - row of the actor
//           x     - cell of the block along X
//           y     - cell of the block along Y
//           z     - cell of the block along Z
// Returns:  false, changing nothing, when the actor already holds a block or
//           the cell holds none.
// Reads:    actor.held_block, world.cell.block_type
// Writes:   actor.held_block; the world through world_edit_block
// ----------------------------------------------------------------------------
int held_block_pick_up(struct World *world,
                       ActorTable *actor,
                       s32 row,
                       s32 x,
                       s32 y,
                       s32 z);

// ----------------------------------------------------------------------------
// Function: held_block_place
// Purpose:  Moves an actor's held block into the world.
// Params:   world - world to put the block in
//           actor - actor table to update
//           grid  - the actor grid, built since the actors last moved
//           row   - row of the actor
//           x     - cell to fill along X
//           y     - cell to fill along Y
//           z     - cell to fill along Z
// Returns:  false, changing nothing, when the actor holds no block or the cell
//           cannot take one: it is outside the world, filled or occupied.
// Reads:    actor.held_block, actor.position, actor.collider_radius, grid,
//           world.cell.block_type
// Writes:   actor.held_block; the world through world_edit_block
// ----------------------------------------------------------------------------
int held_block_place(struct World *world,
                     ActorTable *actor,
                     const ActorGridIndex *grid,
                     s32 row,
                     s32 x,
                     s32 y,
                     s32 z);

// ----------------------------------------------------------------------------
// Function: held_block_cell_is_occupied
// Purpose:  Tests whether a block in a cell would overlap any living actor's collider,
//           looking only at the actors the grid has about the cell, and at any added
//           since it was built.
// Params:   actor - actor table to read
//           grid  - the actor grid, built since the actors last moved
//           x     - cell along X
//           y     - cell along Y
//           z     - cell along Z
// Returns:  true when an actor is in the way.
// Reads:    actor.position, actor.collider_radius, actor.condition, grid
// Writes:   nothing
// ----------------------------------------------------------------------------
int held_block_cell_is_occupied(const ActorTable *actor,
                                const ActorGridIndex *grid,
                                s32 x,
                                s32 y,
                                s32 z);

// ----------------------------------------------------------------------------
// Function: held_block_get_center
// Purpose:  Finds where a held block is drawn: in front of the actor, along the
//           heading its model faces.
// Params:   actor - actor table to read
//           row   - row of the actor
// Returns:  The center of the block in world space.
// Reads:    actor.position, actor.movement_yaw, actor.collider_radius
// Writes:   nothing
// ----------------------------------------------------------------------------
Vec3 held_block_get_center(const ActorTable *actor,
                           s32 row);

#endif
