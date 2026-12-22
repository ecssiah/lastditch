#include "app/physics.h"

#include <string.h>

#include "app/constants.h"
#include "core/geometry.h"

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

#define PHYSICS_GRID_STEP_LENGTH 0.5f

#define PHYSICS_LEVEL_TOLERANCE 0.001f

static int
physics_column_is_blocked(const World *world,
                          const s32 x,
                          const s32 y,
                          const f32 bottom,
                          const f32 top)
{
    const s32 low = (s32)f32_floor(bottom + PHYSICS_LEVEL_TOLERANCE);
    const s32 high = (s32)f32_ceil(top - PHYSICS_LEVEL_TOLERANCE) - 1;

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

static f32
physics_get_gravity_step(const f32 velocity_z)
{
    return velocity_z <= 0.0f
        ? FIXED_FRAME_TIME_32 * FALLING_GRAVITY_MODIFIER * GRAVITY
        : FIXED_FRAME_TIME_32 * RISING_GRAVITY_MODIFIER * GRAVITY;
}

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
    const f32 level = f32_floor(agent->position.z - radius_z + PHYSICS_LEVEL_TOLERANCE);

    return (
        agent->position.z == level + radius_z &&
        physics_cell_is_solid(
            world,
            (s32)f32_floor(agent->position.x),
            (s32)f32_floor(agent->position.y),
            (s32)level - 1)
    );
}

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

static void
physics_move_on_grid(const World *world,
                     Agent *agent)
{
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
            for (
                s32 level = (s32)f32_floor(feet + PHYSICS_LEVEL_TOLERANCE);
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

    if (ladder != NULL)
    {
        agent->is_grounded = 1;
    }
}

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

    if (ladder != NULL)
    {
        agent->is_grounded = 1;
    }
}
