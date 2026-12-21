// ============================================================================
// File:    src/app/physics.c
// Layer:   app
// Purpose: Implementation of actor physics declared in app/physics.h.
// ============================================================================

#include "app/physics.h"

#include <string.h>

#include "app/constants.h"
#include "core/geometry.h"

// ----------------------------------------------------------------------------
// Function: physics_get_collider_bounds
// Purpose:  Computes the box an actor's collider occupies, clipped to the
//           extent of the world.
// Params:   actor      - actor table to read
//           row        - row of the actor
//           bounds_min - receives the lower corner, one value per axis
//           bounds_max - receives the upper corner, one value per axis
// Returns:  nothing
// Reads:    actor.position, actor.collider_radius
// Writes:   bounds_min, bounds_max
// ----------------------------------------------------------------------------
static void
physics_get_collider_bounds(const ActorTable *actor,
                            const s32 row,
                            f32 *bounds_min,
                            f32 *bounds_max)
{
    const f32 world_size = (f32)WORLD_SIZE_IN_CELLS;

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        const f32 lower = actor->position[axis][row] - actor->collider_radius[axis][row];
        const f32 upper = actor->position[axis][row] + actor->collider_radius[axis][row];

        bounds_min[axis] = lower > 0.0f ? lower : 0.0f;
        bounds_max[axis] = upper < world_size ? upper : world_size;
    }
}

// ----------------------------------------------------------------------------
// Function: physics_get_grid_overlap
// Purpose:  Finds the range of cells that a world-space box touches.
// Params:   bounds_min - lower corner of the box, one value per axis
//           bounds_max - upper corner of the box, one value per axis
//           cell_min   - receives the first cell touched, per axis
//           cell_max   - receives the last cell touched (inclusive), per axis
// Returns:  nothing
// Reads:    bounds_min, bounds_max
// Writes:   cell_min, cell_max
// ----------------------------------------------------------------------------
static void
physics_get_grid_overlap(const f32 *bounds_min,
                         const f32 *bounds_max,
                         s32 *cell_min,
                         s32 *cell_max)
{
    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        cell_min[axis] = s32_max((s32)f32_floor(bounds_min[axis]), 0);
        cell_max[axis] = s32_min((s32)f32_ceil(bounds_max[axis]) - 1, WORLD_SIZE_IN_CELLS - 1);
    }
}

// ----------------------------------------------------------------------------
// Function: physics_find_ladder
// Purpose:  Finds the ladder an actor's collider touches. The dead hold on to
//           nothing: one killed on a ladder falls down it, and a body falling past
//           one is not caught.
// Params:   world - world to search
//           actor - actor table to read
//           row   - row of the actor
// Returns:  The row of the ladder, or TABLE_ROW_NONE.
// Reads:    world.ladder; actor.condition, actor.position, actor.collider_radius
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
physics_find_ladder(const World *world,
                    const ActorTable *actor,
                    const s32 row)
{
    if (actor->condition[row] != ACTOR_CONDITION_ALIVE)
    {
        return TABLE_ROW_NONE;
    }

    return ladder_table_find_touching(
        &world->ladder,
        actor->position[AXIS_X][row] - actor->collider_radius[AXIS_X][row],
        actor->position[AXIS_X][row] + actor->collider_radius[AXIS_X][row],
        actor->position[AXIS_Y][row] - actor->collider_radius[AXIS_Y][row],
        actor->position[AXIS_Y][row] + actor->collider_radius[AXIS_Y][row],
        actor->position[AXIS_Z][row] - actor->collider_radius[AXIS_Z][row],
        actor->position[AXIS_Z][row] + actor->collider_radius[AXIS_Z][row]
    );
}

// ----------------------------------------------------------------------------
// Function: physics_get_ladder_velocity
// Purpose:  Finds the vertical velocity of an actor on a ladder. Climbing up stops
//           with its feet level with the floor at the top, from where it can walk
//           off, since the ladder reaches WALK_CLEARANCE_Z cells above that.
// Params:   world      - world to read
//           actor      - actor table to read
//           row        - row of the actor
//           ladder_row - row of the ladder
// Returns:  The velocity along Z, in cells per second.
// Reads:    world.ladder.z_max; actor.climb_direction, actor.position,
//           actor.collider_radius
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
physics_get_ladder_velocity(const World *world,
                            const ActorTable *actor,
                            const s32 row,
                            const s32 ladder_row)
{
    const f32 velocity = actor->climb_direction[row] * LADDER_CLIMB_SPEED;
    const f32 feet = actor->position[AXIS_Z][row] - actor->collider_radius[AXIS_Z][row];
    const f32 room = (f32)(world->ladder.z_max[ladder_row] - WALK_CLEARANCE_Z) - feet;

    if (velocity <= 0.0f)
    {
        return velocity;
    }

    return f32_min(velocity, f32_max(room, 0.0f) / FIXED_FRAME_TIME_32);
}

// ----------------------------------------------------------------------------
// Function: physics_get_capsule_contact
// Purpose:  Finds how far an actor's capsule collider reaches into a block, and
//           the way out. The capsule is the points within collider_radius[AXIS_X]
//           of an upright segment, ending that radius short of the top and bottom
//           of the collider's box.
// Params:   actor  - actor table to read
//           row    - row of the actor
//           cell   - the block's cell
//           normal - receives the way out of the block, a unit vector
//           depth  - receives how far the capsule must move along normal to clear it
// Returns:  true when the capsule reaches into the block.
// Reads:    actor.position, actor.collider_radius
// Writes:   normal, depth
// ----------------------------------------------------------------------------
static int
physics_get_capsule_contact(const ActorTable *actor,
                            const s32 row,
                            const s32 cell[AXIS_COUNT],
                            Vec3 *normal,
                            f32 *depth)
{
    const f32 radius = actor->collider_radius[AXIS_X][row];
    const f32 x = actor->position[AXIS_X][row];
    const f32 y = actor->position[AXIS_Y][row];
    const f32 reach = actor->collider_radius[AXIS_Z][row] - radius;
    const f32 low = actor->position[AXIS_Z][row] - reach;
    const f32 high = actor->position[AXIS_Z][row] + reach;
    const f32 cell_x = (f32)cell[AXIS_X];
    const f32 cell_y = (f32)cell[AXIS_Y];
    const f32 cell_z = (f32)cell[AXIS_Z];
    // The segment is upright and the block is square to the axes, so the nearest
    // points of the two are found one axis at a time.
    const f32 dx = x - f32_clamp(x, cell_x, cell_x + 1.0f);
    const f32 dy = y - f32_clamp(y, cell_y, cell_y + 1.0f);
    const f32 dz = low > cell_z + 1.0f
        ? low - (cell_z + 1.0f)
        : high < cell_z
            ? high - cell_z
            : 0.0f;
    const f32 distance_squared = dx * dx + dy * dy + dz * dz;

    if (distance_squared >= radius * radius)
    {
        return false;
    }

    if (distance_squared > EPSILON_SQUARED)
    {
        const f32 distance = f32_square_root(distance_squared);

        *normal = vec3_make(dx / distance, dy / distance, dz / distance);
        *depth = radius - distance;

        return true;
    }

    // The segment itself runs through the block: it leaves by the shortest way
    // out of the six.
    const f32 way_out[6] = {
        cell_x + 1.0f - x + radius,
        x - cell_x + radius,
        cell_y + 1.0f - y + radius,
        y - cell_y + radius,
        cell_z + 1.0f + radius - low,
        high - (cell_z - radius),
    };
    s32 best = 0;

    for (s32 index = 1; index < 6; ++index)
    {
        best = way_out[index] < way_out[best] ? index : best;
    }

    const f32 sign = best % 2 == 0 ? 1.0f : -1.0f;

    *normal = vec3_make(
        best / 2 == AXIS_X ? sign : 0.0f,
        best / 2 == AXIS_Y ? sign : 0.0f,
        best / 2 == AXIS_Z ? sign : 0.0f);
    *depth = way_out[best];

    return true;
}

// ----------------------------------------------------------------------------
// Function: physics_push_capsule
// Purpose:  Pushes an actor's capsule collider out of the blocks it reaches into,
//           the deepest first, up to CAPSULE_PUSH_COUNT of them. Each push takes
//           away the share of the actor's velocity that heads into the block,
//           leaving what runs along its surface, and a push mostly upward lands it
//           on the ground.
// Params:   world - world to collide against
//           actor - actor table to update
//           row   - row of the actor
// Returns:  nothing
// Reads:    world.cell.block_type; actor.position, actor.collider_radius,
//           actor.velocity
// Writes:   actor.position, actor.velocity, actor.is_grounded
// ----------------------------------------------------------------------------
static void
physics_push_capsule(const World *world,
                     ActorTable *actor,
                     const s32 row)
{
    for (s32 push = 0; push < CAPSULE_PUSH_COUNT; ++push)
    {
        f32 bounds_min[AXIS_COUNT];
        f32 bounds_max[AXIS_COUNT];
        s32 cell_min[AXIS_COUNT];
        s32 cell_max[AXIS_COUNT];
        s32 cell[AXIS_COUNT];
        Vec3 deepest_normal = vec3_make(0.0f, 0.0f, 0.0f);
        f32 deepest = 0.0f;

        physics_get_collider_bounds(actor, row, bounds_min, bounds_max);
        physics_get_grid_overlap(bounds_min, bounds_max, cell_min, cell_max);

        for (cell[AXIS_Z] = cell_min[AXIS_Z]; cell[AXIS_Z] <= cell_max[AXIS_Z]; ++cell[AXIS_Z])
        {
            for (cell[AXIS_Y] = cell_min[AXIS_Y]; cell[AXIS_Y] <= cell_max[AXIS_Y]; ++cell[AXIS_Y])
            {
                for (
                    cell[AXIS_X] = cell_min[AXIS_X];
                    cell[AXIS_X] <= cell_max[AXIS_X];
                    ++cell[AXIS_X])
                {
                    Vec3 normal;
                    f32 depth;

                    if (!world_cell_coordinate_is_valid(cell[AXIS_X], cell[AXIS_Y], cell[AXIS_Z]) ||
                        world_get_block_type(
                            world,
                            cell[AXIS_X],
                            cell[AXIS_Y],
                            cell[AXIS_Z]) == BLOCK_TYPE_NONE)
                    {
                        continue;
                    }

                    if (physics_get_capsule_contact(actor, row, cell, &normal, &depth) &&
                        depth > deepest)
                    {
                        deepest = depth;
                        deepest_normal = normal;
                    }
                }
            }
        }

        if (deepest <= 0.0f)
        {
            return;
        }

        const Vec3 velocity = vec3_make(
            actor->velocity[AXIS_X][row],
            actor->velocity[AXIS_Y][row],
            actor->velocity[AXIS_Z][row]);
        const f32 into = vec3_dot(velocity, deepest_normal);

        actor->position[AXIS_X][row] += deepest_normal.x * deepest;
        actor->position[AXIS_Y][row] += deepest_normal.y * deepest;
        actor->position[AXIS_Z][row] += deepest_normal.z * deepest;

        if (into < 0.0f)
        {
            actor->velocity[AXIS_X][row] -= into * deepest_normal.x;
            actor->velocity[AXIS_Y][row] -= into * deepest_normal.y;
            actor->velocity[AXIS_Z][row] -= into * deepest_normal.z;
        }

        if (deepest_normal.z >= CAPSULE_GROUND_NORMAL_Z)
        {
            actor->is_grounded[row] = 1;
        }
    }
}

// ----------------------------------------------------------------------------
// Function: physics_move_capsule
// Purpose:  Moves an actor with a capsule collider by one simulation step, in
//           sub-steps of no more than CAPSULE_STEP_LENGTH, pushing it out of the
//           blocks it meets after each.
// Params:   world - world to collide against
//           actor - actor table to update
//           row   - row of the actor
// Returns:  nothing
// Reads:    world.cell.block_type; actor.velocity, actor.position,
//           actor.collider_radius
// Writes:   actor.position, actor.velocity, actor.is_grounded
// ----------------------------------------------------------------------------
static void
physics_move_capsule(const World *world,
                     ActorTable *actor,
                     const s32 row)
{
    f32 max_move = 0.0f;

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        max_move = f32_max(max_move, f32_abs(FIXED_FRAME_TIME_32 * actor->velocity[axis][row]));
    }

    const s32 step_count = s32_max((s32)f32_ceil(max_move / CAPSULE_STEP_LENGTH), 1);
    const f32 step_delta_time = FIXED_FRAME_TIME_32 / (f32)step_count;

    for (s32 step_index = 0; step_index < step_count; ++step_index)
    {
        for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
        {
            actor->position[axis][row] += step_delta_time * actor->velocity[axis][row];
        }

        physics_push_capsule(world, actor, row);
    }
}

// ----------------------------------------------------------------------------
// Constants: grid motion
// Purpose:   How an actor moving over the cells is moved.
// ----------------------------------------------------------------------------
// Longest move across the floor in one sub-step, in cells: short enough that no
// column of cells is passed over unlooked at.
#define PHYSICS_GRID_STEP_LENGTH 0.5f

// ----------------------------------------------------------------------------
// Function: physics_column_is_blocked
// Purpose:  Tests whether a block stands in a column of cells at the height of an
//           actor's body, from its feet to its head.
// Params:   world  - world to look in
//           x      - column along X
//           y      - column along Y
//           bottom - height of the actor's feet
//           top    - height of the actor's head
// Returns:  true when a block is in the way.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
physics_column_is_blocked(const World *world,
                          const s32 x,
                          const s32 y,
                          const f32 bottom,
                          const f32 top)
{
    const s32 low = (s32)f32_floor(bottom);
    const s32 high = (s32)f32_ceil(top) - 1;

    for (s32 z = low; z <= high; ++z)
    {
        if (world_cell_coordinate_is_valid(x, y, z) &&
            world_get_block_type(world, x, y, z) != BLOCK_TYPE_NONE)
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: physics_cell_is_solid
// Purpose:  Tests whether a cell holds a block.
// Params:   world - world to look in
//           x     - cell along X
//           y     - cell along Y
//           z     - cell along Z
// Returns:  true for a block; false for an empty cell or one outside the world.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
physics_cell_is_solid(const World *world,
                      const s32 x,
                      const s32 y,
                      const s32 z)
{
    return (
        world_cell_coordinate_is_valid(x, y, z) &&
        world_get_block_type(world, x, y, z) != BLOCK_TYPE_NONE
    );
}

// ----------------------------------------------------------------------------
// Function: physics_get_gravity_step
// Purpose:  Gives the change in an actor's vertical velocity from gravity in one
//           simulation step: stronger falling than rising.
// Params:   velocity_z - the actor's vertical velocity, in cells per second
// Returns:  The change, in cells per second.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
physics_get_gravity_step(const f32 velocity_z)
{
    return velocity_z <= 0.0f
        ? FIXED_FRAME_TIME_32 * FALLING_GRAVITY_MODIFIER * GRAVITY
        : FIXED_FRAME_TIME_32 * RISING_GRAVITY_MODIFIER * GRAVITY;
}

// ----------------------------------------------------------------------------
// Function: physics_is_standing
// Purpose:  Tests whether a step over the cells would leave an actor exactly as it is:
//           it stands still, not climbing, with its feet exactly on the top of the
//           block under its middle. Gravity would only land it where it stands, and a
//           ladder it touched would hold it there just the same.
// Params:   world - world to look in
//           actor - actor table to read
//           row   - row of the actor
// Returns:  true when the step can be left out.
// Reads:    world.cell.block_type; actor.velocity, actor.climb_direction,
//           actor.is_grounded, actor.position, actor.collider_radius
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
physics_is_standing(const World *world,
                    const ActorTable *actor,
                    const s32 row)
{
    if (!actor->is_grounded[row] ||
        actor->climb_direction[row] != 0.0f ||
        actor->velocity[AXIS_X][row] != 0.0f ||
        actor->velocity[AXIS_Y][row] != 0.0f ||
        actor->velocity[AXIS_Z][row] != 0.0f)
    {
        return false;
    }

    const f32 radius_z = actor->collider_radius[AXIS_Z][row];
    const f32 level = f32_floor(actor->position[AXIS_Z][row] - radius_z);

    return (
        actor->position[AXIS_Z][row] == level + radius_z &&
        physics_cell_is_solid(
            world,
            (s32)f32_floor(actor->position[AXIS_X][row]),
            (s32)f32_floor(actor->position[AXIS_Y][row]),
            (s32)level - 1)
    );
}

// ----------------------------------------------------------------------------
// Function: physics_get_footprint
// Purpose:  Finds the cells an actor's collider reaches into, by their bounds on each
//           axis. Ladders lie on whole cells, so whether the collider touches one
//           depends on these bounds alone, and can only change when they do.
// Params:   actor  - actor table to read
//           row    - row of the actor
//           bounds - receives the first cell and the cell past the last along X,
//                    then along Y, then along Z
// Returns:  nothing
// Reads:    actor.position, actor.collider_radius
// Writes:   bounds
// ----------------------------------------------------------------------------
static void
physics_get_footprint(const ActorTable *actor,
                      const s32 row,
                      s32 bounds[6])
{
    bounds[0] = (s32)f32_floor(actor->position[AXIS_X][row] - actor->collider_radius[AXIS_X][row]);
    bounds[1] = (s32)f32_ceil(actor->position[AXIS_X][row] + actor->collider_radius[AXIS_X][row]);
    bounds[2] = (s32)f32_floor(actor->position[AXIS_Y][row] - actor->collider_radius[AXIS_Y][row]);
    bounds[3] = (s32)f32_ceil(actor->position[AXIS_Y][row] + actor->collider_radius[AXIS_Y][row]);
    bounds[4] = (s32)f32_floor(actor->position[AXIS_Z][row] - actor->collider_radius[AXIS_Z][row]);
    bounds[5] = (s32)f32_ceil(actor->position[AXIS_Z][row] + actor->collider_radius[AXIS_Z][row]);
}

// ----------------------------------------------------------------------------
// Function: physics_move_on_grid
// Purpose:  Moves an actor over the cells by one simulation step, looking only at the
//           column of cells under its middle and the ladders it touches. The step is
//           cut into sub-steps of at most PHYSICS_GRID_STEP_LENGTH either way, so no
//           cell is passed unlooked at. In each, it goes along the floor and stops
//           short of a column with a block at the height of its body; a ladder it
//           comes to holds it at its height from then on, as climb_direction says;
//           and otherwise it rises or falls, landing on the top of the first block
//           below its feet, which is how it stands, or stopping under one above its
//           head.
// Params:   world - world to move through
//           actor - actor table to update
//           row   - row of the actor
// Returns:  nothing
// Reads:    world.cell.block_type, world.ladder; actor.velocity, actor.position,
//           actor.collider_radius, actor.climb_direction
// Writes:   actor.position, actor.velocity, actor.is_grounded
// ----------------------------------------------------------------------------
static void
physics_move_on_grid(const World *world,
                     ActorTable *actor,
                     const s32 row)
{
    // One standing still on a block is left exactly as a step would leave it.
    if (physics_is_standing(world, actor, row))
    {
        return;
    }

    const f32 radius_z = actor->collider_radius[AXIS_Z][row];
    s32 ladder_row = physics_find_ladder(world, actor, row);
    s32 footprint[6];

    physics_get_footprint(actor, row, footprint);

    actor->is_grounded[row] = 0;
    actor->velocity[AXIS_Z][row] = ladder_row != TABLE_ROW_NONE
        ? physics_get_ladder_velocity(world, actor, row, ladder_row)
        : f32_clamp(
            actor->velocity[AXIS_Z][row] + physics_get_gravity_step(actor->velocity[AXIS_Z][row]),
            -MAX_VELOCITY,
            MAX_VELOCITY);

    const f32 move_x = actor->velocity[AXIS_X][row] * FIXED_FRAME_TIME_32;
    const f32 move_y = actor->velocity[AXIS_Y][row] * FIXED_FRAME_TIME_32;
    const f32 move_z = f32_abs(actor->velocity[AXIS_Z][row]) * FIXED_FRAME_TIME_32;
    const f32 longest = f32_max(f32_square_root(move_x * move_x + move_y * move_y), move_z);
    const s32 step_count = s32_max((s32)f32_ceil(longest / PHYSICS_GRID_STEP_LENGTH), 1);
    const f32 share = FIXED_FRAME_TIME_32 / (f32)step_count;

    for (s32 step = 0; step < step_count; ++step)
    {
        const f32 z = actor->position[AXIS_Z][row];
        const f32 next_x = actor->position[AXIS_X][row] + actor->velocity[AXIS_X][row] * share;
        const f32 next_y = actor->position[AXIS_Y][row] + actor->velocity[AXIS_Y][row] * share;

        if (physics_column_is_blocked(
                world,
                (s32)f32_floor(next_x),
                (s32)f32_floor(next_y),
                z - radius_z,
                z + radius_z))
        {
            actor->velocity[AXIS_X][row] = 0.0f;
            actor->velocity[AXIS_Y][row] = 0.0f;
        }
        else
        {
            actor->position[AXIS_X][row] = next_x;
            actor->position[AXIS_Y][row] = next_y;
        }

        // A ladder it comes to holds it from here on. It can only have come to one
        // when its collider has come into other cells.
        if (ladder_row == TABLE_ROW_NONE)
        {
            s32 moved_footprint[6];

            physics_get_footprint(actor, row, moved_footprint);

            if (memcmp(moved_footprint, footprint, sizeof(footprint)) != 0)
            {
                memcpy(footprint, moved_footprint, sizeof(footprint));

                if ((ladder_row = physics_find_ladder(world, actor, row)) != TABLE_ROW_NONE)
                {
                    actor->velocity[AXIS_Z][row] = physics_get_ladder_velocity(
                        world,
                        actor,
                        row,
                        ladder_row);
                }
            }
        }

        const s32 x = (s32)f32_floor(actor->position[AXIS_X][row]);
        const s32 y = (s32)f32_floor(actor->position[AXIS_Y][row]);
        const f32 feet = z - radius_z;
        const f32 head = z + radius_z;
        const f32 rise = actor->velocity[AXIS_Z][row] * share;
        int is_stopped = false;

        if (rise < 0.0f)
        {
            // The highest block top it passes on the way down holds it.
            for (
                s32 level = (s32)f32_floor(feet);
                (f32)level >= feet + rise && !is_stopped;
                --level)
            {
                if (physics_cell_is_solid(world, x, y, level - 1))
                {
                    actor->position[AXIS_Z][row] = (f32)level + radius_z;
                    actor->velocity[AXIS_Z][row] = 0.0f;
                    actor->is_grounded[row] = 1;
                    is_stopped = true;
                }
            }
        }
        else if (rise > 0.0f)
        {
            for (s32 level = (s32)f32_ceil(head); (f32)level <= head + rise && !is_stopped; ++level)
            {
                if (physics_cell_is_solid(world, x, y, level))
                {
                    actor->position[AXIS_Z][row] = (f32)level - radius_z;
                    actor->velocity[AXIS_Z][row] = 0.0f;
                    is_stopped = true;
                }
            }
        }

        if (!is_stopped)
        {
            actor->position[AXIS_Z][row] += rise;
        }
    }

    // A ladder is as good as a floor: routes walk across it and it is walked off.
    if (ladder_row != TABLE_ROW_NONE)
    {
        actor->is_grounded[row] = 1;
    }
}

// Documented in src/app/physics.h.
void
physics_update_actor(const World *world,
                     ActorTable *actor,
                     const s32 row)
{
    if (actor->collision_enabled[row] && actor->motion[row] == ACTOR_MOTION_GRID)
    {
        physics_move_on_grid(world, actor, row);

        return;
    }

    const s32 ladder_row = physics_find_ladder(world, actor, row);

    actor->is_grounded[row] = 0;
    actor->velocity[AXIS_Z][row] = ladder_row != TABLE_ROW_NONE
        ? physics_get_ladder_velocity(world, actor, row, ladder_row)
        : f32_clamp(
            actor->velocity[AXIS_Z][row] + physics_get_gravity_step(actor->velocity[AXIS_Z][row]),
            -MAX_VELOCITY,
            MAX_VELOCITY);

    if (actor->collision_enabled[row])
    {
        physics_move_capsule(world, actor, row);
    }
    else
    {
        for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
        {
            actor->position[axis][row] =
                actor->position[axis][row] + FIXED_FRAME_TIME_32 * actor->velocity[axis][row];
        }
    }

    // A ladder is as good as a floor: routes walk across it and it is walked off.
    if (ladder_row != TABLE_ROW_NONE)
    {
        actor->is_grounded[row] = 1;
    }
}
