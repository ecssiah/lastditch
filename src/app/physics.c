// ============================================================================
// File:    src/app/physics.c
// Layer:   app
// Purpose: Implementation of actor physics declared in app/physics.h.
// ============================================================================

#include "app/physics.h"

#include <string.h>

#include "app/constants.h"
#include "core/geometry.h"

// Computes the box an actor's collider occupies, clipped to the extent of the world.
static void
physics_get_collider_bounds(const Agent *agent,
                            f32 *bounds_min,
                            f32 *bounds_max)
{
    const f32 world_size = (f32)WORLD_SIZE_IN_CELLS;

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        const f32 lower = vec3_get(agent->position, axis) - vec3_get(agent->collider_radius, axis);
        const f32 upper = vec3_get(agent->position, axis) + vec3_get(agent->collider_radius, axis);

        bounds_min[axis] = lower > 0.0f ? lower : 0.0f;
        bounds_max[axis] = upper < world_size ? upper : world_size;
    }
}

// Finds the range of cells that a world-space box touches.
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

// Finds the ladder an actor's collider touches and returns it, or NULL. The dead
// hold on to nothing: one killed on a ladder falls down it, and a body falling past one is not
// caught.
static const Ladder *
physics_find_ladder(const World *world,
                    const Agent *agent)
{
    if (agent->condition != AGENT_CONDITION_ALIVE)
    {
        return NULL;
    }

    return ladder_list_find_touching(
        &world->ladder,
        agent->position.x - agent->collider_radius.x,
        agent->position.x + agent->collider_radius.x,
        agent->position.y - agent->collider_radius.y,
        agent->position.y + agent->collider_radius.y,
        agent->position.z - agent->collider_radius.z,
        agent->position.z + agent->collider_radius.z
    );
}

// Finds the vertical velocity of an actor on a ladder. Climbing up stops with its feet level with
// the floor at the top, from where it can walk off, since the ladder reaches WALK_CLEARANCE_Z cells
// above that.
static f32
physics_get_ladder_velocity(const Agent *agent,
                            const Ladder *ladder)
{
    const f32 velocity = agent->climb_direction * LADDER_CLIMB_SPEED;
    const f32 feet = agent->position.z - agent->collider_radius.z;
    const f32 room = (f32)(ladder->z_max - WALK_CLEARANCE_Z) - feet;

    if (velocity <= 0.0f)
    {
        return velocity;
    }

    return f32_min(velocity, f32_max(room, 0.0f) / FIXED_FRAME_TIME_32);
}

// Finds how far an actor's capsule collider reaches into a block, and the way out. The capsule is
// the points within collider_radius[AXIS_X] of an upright segment, ending that radius short of the
// top and bottom of the collider's box.
static int
physics_get_capsule_contact(const Agent *agent,
                            const s32 cell[AXIS_COUNT],
                            Vec3 *normal,
                            f32 *depth)
{
    const f32 radius = agent->collider_radius.x;
    const f32 x = agent->position.x;
    const f32 y = agent->position.y;
    const f32 reach = agent->collider_radius.z - radius;
    const f32 low = agent->position.z - reach;
    const f32 high = agent->position.z + reach;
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

// Pushes an actor's capsule collider out of the blocks it reaches into, the deepest first, up to
// CAPSULE_PUSH_COUNT of them. Each push takes away the share of the actor's velocity that heads
// into the block, leaving what runs along its surface, and a push mostly upward lands it on the
// ground.
static void
physics_push_capsule(const World *world,
                     Agent *agent)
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

        physics_get_collider_bounds(agent, bounds_min, bounds_max);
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

                    if (physics_get_capsule_contact(agent, cell, &normal, &depth) &&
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
            agent->velocity.x,
            agent->velocity.y,
            agent->velocity.z);
        const f32 into = vec3_dot(velocity, deepest_normal);

        agent->position.x += deepest_normal.x * deepest;
        agent->position.y += deepest_normal.y * deepest;
        agent->position.z += deepest_normal.z * deepest;

        if (into < 0.0f)
        {
            agent->velocity.x -= into * deepest_normal.x;
            agent->velocity.y -= into * deepest_normal.y;
            agent->velocity.z -= into * deepest_normal.z;
        }

        if (deepest_normal.z >= CAPSULE_GROUND_NORMAL_Z)
        {
            agent->is_grounded = 1;
        }
    }
}

// Moves an actor with a capsule collider by one simulation step, in sub-steps of no more than
// CAPSULE_STEP_LENGTH, pushing it out of the blocks it meets after each.
static void
physics_move_capsule(const World *world,
                     Agent *agent)
{
    f32 max_move = 0.0f;

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        max_move = f32_max(
            max_move,
            f32_abs(FIXED_FRAME_TIME_32 * vec3_get(agent->velocity, axis)));
    }

    const s32 step_count = s32_max((s32)f32_ceil(max_move / CAPSULE_STEP_LENGTH), 1);
    const f32 step_delta_time = FIXED_FRAME_TIME_32 / (f32)step_count;

    for (s32 step_index = 0; step_index < step_count; ++step_index)
    {
        for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
        {
            vec3_set(
                &agent->position,
                axis,
                vec3_get(agent->position, axis) +
                    step_delta_time * vec3_get(agent->velocity, axis));
        }

        physics_push_capsule(world, agent);
    }
}

// How an actor moving over the cells is moved.
// Longest move across the floor in one sub-step, in cells: short enough that no
// column of cells is passed over unlooked at.
#define PHYSICS_GRID_STEP_LENGTH 0.5f

// Tests whether a block stands in a column of cells at the height of an actor's body, from its feet
// to its head.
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

// Tests whether a cell holds a block.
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

// Gives the change in an actor's vertical velocity from gravity in one simulation step: stronger
// falling than rising.
static f32
physics_get_gravity_step(const f32 velocity_z)
{
    return velocity_z <= 0.0f
        ? FIXED_FRAME_TIME_32 * FALLING_GRAVITY_MODIFIER * GRAVITY
        : FIXED_FRAME_TIME_32 * RISING_GRAVITY_MODIFIER * GRAVITY;
}

// Tests whether a step over the cells would leave an actor exactly as it is: it stands still, not
// climbing, with its feet exactly on the top of the block under its middle. Gravity would only land
// it where it stands, and a ladder it touched would hold it there just the same.
static int
physics_is_standing(const World *world,
                    const Agent *agent)
{
    if (!agent->is_grounded ||
        agent->climb_direction != 0.0f ||
        agent->velocity.x != 0.0f ||
        agent->velocity.y != 0.0f ||
        agent->velocity.z != 0.0f)
    {
        return false;
    }

    const f32 radius_z = agent->collider_radius.z;
    const f32 level = f32_floor(agent->position.z - radius_z);

    return (
        agent->position.z == level + radius_z &&
        physics_cell_is_solid(
            world,
            (s32)f32_floor(agent->position.x),
            (s32)f32_floor(agent->position.y),
            (s32)level - 1)
    );
}

// Finds the cells an actor's collider reaches into, by their bounds on each axis. Ladders lie on
// whole cells, so whether the collider touches one depends on these bounds alone, and can only
// change when they do.
static void
physics_get_footprint(const Agent *agent,
                      s32 bounds[6])
{
    bounds[0] = (s32)f32_floor(agent->position.x - agent->collider_radius.x);
    bounds[1] = (s32)f32_ceil(agent->position.x + agent->collider_radius.x);
    bounds[2] = (s32)f32_floor(agent->position.y - agent->collider_radius.y);
    bounds[3] = (s32)f32_ceil(agent->position.y + agent->collider_radius.y);
    bounds[4] = (s32)f32_floor(agent->position.z - agent->collider_radius.z);
    bounds[5] = (s32)f32_ceil(agent->position.z + agent->collider_radius.z);
}

// Moves an actor over the cells by one simulation step, looking only at the column of cells under
// its middle and the ladders it touches. The step is cut into sub-steps of at most
// PHYSICS_GRID_STEP_LENGTH, so no cell is passed unlooked at. In each, the actor goes along the
// floor and stops short of a column with a block at the height of its body. A ladder it comes to
// holds it at its height from then on, as climb_direction says; otherwise it rises or falls,
// landing on the top of the first block below its feet or stopping under one above its head.
static void
physics_move_on_grid(const World *world,
                     Agent *agent)
{
    // One standing still on a block is left exactly as a step would leave it.
    if (physics_is_standing(world, agent))
    {
        return;
    }

    const f32 radius_z = agent->collider_radius.z;
    const Ladder *ladder = physics_find_ladder(world, agent);
    s32 footprint[6];

    physics_get_footprint(agent, footprint);

    agent->is_grounded = 0;
    agent->velocity.z = ladder != NULL
        ? physics_get_ladder_velocity(agent, ladder)
        : f32_clamp(
            agent->velocity.z + physics_get_gravity_step(agent->velocity.z),
            -MAX_VELOCITY,
            MAX_VELOCITY);

    const f32 move_x = agent->velocity.x * FIXED_FRAME_TIME_32;
    const f32 move_y = agent->velocity.y * FIXED_FRAME_TIME_32;
    const f32 move_z = f32_abs(agent->velocity.z) * FIXED_FRAME_TIME_32;
    const f32 longest = f32_max(f32_square_root(move_x * move_x + move_y * move_y), move_z);
    const s32 step_count = s32_max((s32)f32_ceil(longest / PHYSICS_GRID_STEP_LENGTH), 1);
    const f32 share = FIXED_FRAME_TIME_32 / (f32)step_count;

    for (s32 step = 0; step < step_count; ++step)
    {
        const f32 z = agent->position.z;
        const f32 next_x = agent->position.x + agent->velocity.x * share;
        const f32 next_y = agent->position.y + agent->velocity.y * share;

        if (physics_column_is_blocked(
                world,
                (s32)f32_floor(next_x),
                (s32)f32_floor(next_y),
                z - radius_z,
                z + radius_z))
        {
            agent->velocity.x = 0.0f;
            agent->velocity.y = 0.0f;
        }
        else
        {
            agent->position.x = next_x;
            agent->position.y = next_y;
        }

        // A ladder it comes to holds it from here on. It can only have come to one
        // when its collider has come into other cells.
        if (ladder == NULL)
        {
            s32 moved_footprint[6];

            physics_get_footprint(agent, moved_footprint);

            if (memcmp(moved_footprint, footprint, sizeof(footprint)) != 0)
            {
                memcpy(footprint, moved_footprint, sizeof(footprint));

                if ((ladder = physics_find_ladder(world, agent)) != NULL)
                {
                    agent->velocity.z = physics_get_ladder_velocity(agent, ladder);
                }
            }
        }

        const s32 x = (s32)f32_floor(agent->position.x);
        const s32 y = (s32)f32_floor(agent->position.y);
        const f32 feet = z - radius_z;
        const f32 head = z + radius_z;
        const f32 rise = agent->velocity.z * share;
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
                    agent->position.z = (f32)level + radius_z;
                    agent->velocity.z = 0.0f;
                    agent->is_grounded = 1;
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
                    agent->position.z = (f32)level - radius_z;
                    agent->velocity.z = 0.0f;
                    is_stopped = true;
                }
            }
        }

        if (!is_stopped)
        {
            agent->position.z += rise;
        }
    }

    // A ladder is as good as a floor: routes walk across it and it is walked off.
    if (ladder != NULL)
    {
        agent->is_grounded = 1;
    }
}

// Advances one actor by one simulation step: applies gravity to its vertical velocity, then moves
// it by its motion. An actor of AGENT_MOTION_GRID, every unit the simulation steers, moves over the
// cells, and one standing still on a block is not stepped at all. The actor the player drives,
// AGENT_MOTION_PHYSICS, moves as a capsule with continuous collision, pushed back out of the blocks
// it meets so that it slides around an edge it catches on. An actor touching a ladder has no
// gravity: it stays at its height, counts as grounded, and moves vertically only as its
// climb_direction says.
void
physics_update_actor(const World *world,
                     Agent *agent)
{
    if (agent->collision_enabled && agent->motion == AGENT_MOTION_GRID)
    {
        physics_move_on_grid(world, agent);

        return;
    }

    const Ladder *ladder = physics_find_ladder(world, agent);

    agent->is_grounded = 0;
    agent->velocity.z = ladder != NULL
        ? physics_get_ladder_velocity(agent, ladder)
        : f32_clamp(
            agent->velocity.z + physics_get_gravity_step(agent->velocity.z),
            -MAX_VELOCITY,
            MAX_VELOCITY);

    if (agent->collision_enabled)
    {
        physics_move_capsule(world, agent);
    }
    else
    {
        for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
        {
            vec3_set(
                &agent->position,
                axis,
                vec3_get(agent->position, axis) +
                    FIXED_FRAME_TIME_32 * vec3_get(agent->velocity, axis));
        }
    }

    // A ladder is as good as a floor: routes walk across it and it is walked off.
    if (ladder != NULL)
    {
        agent->is_grounded = 1;
    }
}
