#include "app/held_block.h"

#include "app/world.h"

int
held_block_pick_up(World *world,
                   Agent *agent,
                   const s32 x,
                   const s32 y,
                   const s32 z)
{
    if (agent->held_block != BLOCK_TYPE_NONE || !world_is_solid(world, x, y, z))
    {
        return false;
    }

    BlockType block_type = world_get_block_type(world, x, y, z);

    world_edit_block(world, x, y, z, BLOCK_TYPE_NONE);

    agent->held_block = block_type;

    return true;
}

int
held_block_place(World *world,
                 AgentList *agents,
                 const ActorGridIndex *grid,
                 Agent *agent,
                 const s32 x,
                 const s32 y,
                 const s32 z)
{
    if (agent->held_block == BLOCK_TYPE_NONE ||
        !world_cell_coordinate_is_valid(x, y, z) ||
        world_is_solid(world, x, y, z) ||
        held_block_cell_is_occupied(agents, grid, x, y, z))
    {
        return false;
    }

    world_edit_block(world, x, y, z, agent->held_block);

    agent->held_block = BLOCK_TYPE_NONE;

    return true;
}

int
held_block_cell_is_occupied(AgentList *agents,
                            const ActorGridIndex *grid,
                            const s32 x,
                            const s32 y,
                            const s32 z)
{
    Agent *found[AGENT_CAPACITY];
    s32 count = 0;

    const s32 floor_min = s32_max(0, (z - HELD_BLOCK_REACH_Z) / FLOOR_SIZE_Z);
    const s32 floor_max = s32_min(FLOOR_COUNT - 1, (z + HELD_BLOCK_REACH_Z) / FLOOR_SIZE_Z);

    for (s32 floor_number = floor_min; floor_number <= floor_max; ++floor_number)
    {
        count += actor_grid_find(
            grid,
            agents,
            floor_number,
            (f32)(x - 1),
            (f32)(y - 1),
            (f32)(x + 2),
            (f32)(y + 2),
            found + count,
            AGENT_CAPACITY - count
        );
    }

    for (s32 index = grid->agent_count; index < agents->count; ++index)
    {
        memory_require_room("occupied cell search", count + 1, AGENT_CAPACITY);

        found[count++] = &agents->agent[index];
    }

    for (s32 index = 0; index < count; ++index)
    {
        const Agent *agent = found[index];

        if (agent->condition == AGENT_CONDITION_ALIVE &&
            agent->position.x + agent->collider_radius.x > (f32)x &&
            agent->position.x - agent->collider_radius.x < (f32)(x + 1) &&
            agent->position.y + agent->collider_radius.y > (f32)y &&
            agent->position.y - agent->collider_radius.y < (f32)(y + 1) &&
            agent->position.z + agent->collider_radius.z > (f32)z &&
            agent->position.z - agent->collider_radius.z < (f32)(z + 1))
        {
            return true;
        }
    }

    return false;
}

Vec3
held_block_get_center(const Agent *agent)
{
    const Vec2 forward = direction_from_angle(agent->movement_yaw);
    const f32 distance = agent->collider_radius.x + CELL_SIZE / 2.0f + HELD_BLOCK_GAP;

    return vec3_make(
        agent->position.x + forward.x * distance,
        agent->position.y + forward.y * distance,
        agent->position.z + HELD_BLOCK_HEIGHT
    );
}
