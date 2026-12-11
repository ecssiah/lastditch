// ============================================================================
// File:    src/app/held_block.c
// Layer:   app
// Purpose: Implementation of the held block declared in app/held_block.h.
// ============================================================================

#include "app/held_block.h"

#include "app/world.h"

// Documented in src/app/held_block.h.
int
held_block_pick_up(World *world,
                   ActorTable *actor,
                   const s32 row,
                   const s32 x,
                   const s32 y,
                   const s32 z)
{
    if (actor->held_block[row] != BLOCK_TYPE_NONE || !world_is_solid(world, x, y, z))
    {
        return false;
    }

    BlockType block_type = world_get_block_type(world, x, y, z);

    world_edit_block(world, x, y, z, BLOCK_TYPE_NONE);

    actor->held_block[row] = block_type;

    return true;
}

// Documented in src/app/held_block.h.
int
held_block_place(World *world,
                 ActorTable *actor,
                 const s32 row,
                 const s32 x,
                 const s32 y,
                 const s32 z)
{
    if (actor->held_block[row] == BLOCK_TYPE_NONE ||
        !world_cell_coordinate_is_valid(x, y, z) ||
        world_is_solid(world, x, y, z) ||
        held_block_cell_is_occupied(actor, x, y, z))
    {
        return false;
    }

    world_edit_block(world, x, y, z, actor->held_block[row]);

    actor->held_block[row] = BLOCK_TYPE_NONE;

    return true;
}

// Documented in src/app/held_block.h.
int
held_block_cell_is_occupied(const ActorTable *actor,
                            const s32 x,
                            const s32 y,
                            const s32 z)
{
    for (s32 row = 0; row < actor->row_count; ++row)
    {
        // A body is built over, or around.
        if (actor->condition[row] == ACTOR_CONDITION_ALIVE &&
            actor->position[AXIS_X][row] + actor->collider_radius[AXIS_X][row] > (f32)x &&
            actor->position[AXIS_X][row] - actor->collider_radius[AXIS_X][row] < (f32)(x + 1) &&
            actor->position[AXIS_Y][row] + actor->collider_radius[AXIS_Y][row] > (f32)y &&
            actor->position[AXIS_Y][row] - actor->collider_radius[AXIS_Y][row] < (f32)(y + 1) &&
            actor->position[AXIS_Z][row] + actor->collider_radius[AXIS_Z][row] > (f32)z &&
            actor->position[AXIS_Z][row] - actor->collider_radius[AXIS_Z][row] < (f32)(z + 1))
        {
            return true;
        }
    }

    return false;
}

// Documented in src/app/held_block.h.
Vec3
held_block_get_center(const ActorTable *actor,
                      const s32 row)
{
    const Vec2 forward = direction_from_angle(actor->movement_yaw[row]);
    const f32 distance = actor->collider_radius[AXIS_X][row] + CELL_SIZE / 2.0f + HELD_BLOCK_GAP;

    return vec3_make(
        actor->position[AXIS_X][row] + forward.x * distance,
        actor->position[AXIS_Y][row] + forward.y * distance,
        actor->position[AXIS_Z][row] + HELD_BLOCK_HEIGHT
    );
}
