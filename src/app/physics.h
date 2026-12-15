// ============================================================================
// File:    src/app/physics.h
// Layer:   app
// Purpose: Actor physics: gravity and collision of actor box colliders
//          against the voxel grid.
// ============================================================================

#ifndef APP_PHYSICS_H
#define APP_PHYSICS_H

#include "app/actor.h"
#include "app/world.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Function: physics_update_actor
// Purpose:  Advances one actor by one simulation step: applies gravity to its
//           vertical velocity, then moves it by its motion. An actor of
//           ACTOR_MOTION_GRID, every unit the simulation steers, moves over the cells,
//           looking only at the column under its middle: it walks along its
//           velocity, stops short of a block in its way, lands on the first block
//           top below it and stops under one above; one standing still on a block,
//           which a step would leave exactly as it is, is not stepped at all. The
//           actor the player drives,
//           ACTOR_MOTION_PHYSICS, moves as a capsule with continuous collision,
//           pushed back out of the blocks it meets, keeping only the share of its
//           velocity along their surfaces, so that it slides around an edge it
//           catches on. Either moves in sub-steps short enough not to pass through
//           a block. An actor touching a ladder has no gravity: it stays at its
//           height, counts as grounded, and moves vertically only as its
//           climb_direction says.
// Params:   world - world to collide against
//           actor - actor table to update
//           row   - row of the actor to advance
// Returns:  nothing
// Reads:    world.cell.block_type, world.ladder; actor.velocity, actor.position,
//           actor.collider_radius, actor.motion, actor.collision_enabled,
//           actor.climb_direction
// Writes:   actor.velocity, actor.position, actor.is_grounded
// ----------------------------------------------------------------------------
void physics_update_actor(const World *world,
                          ActorTable *actor,
                          s32 row);

#endif
