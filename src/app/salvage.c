#include "app/salvage.h"

#include "app/agent.h"
#include "app/block.h"
#include "app/constants.h"
#include "app/population.h"
#include "app/scavenge.h"
#include "app/trade.h"
#include "app/world.h"

s32
salvage_get_value(const Agent *agent)
{
    s32 value = 0;

    for (s32 type = 0; type < COMPONENT_TYPE_COUNT; ++type)
    {
        value += agent->component[type] * COMPONENT_RECORD[type].value;
    }

    return value;
}

void
salvage_pay(Agent *agent,
            const s32 cost)
{
    s32 paid = 0;

    for (s32 type = 0; type < COMPONENT_TYPE_COUNT; ++type)
    {
        while (agent->component[type] > 0 && paid < cost)
        {
            --agent->component[type];
            paid += COMPONENT_RECORD[type].value;
        }
    }
}

static int
salvage_find_pile(const World *world,
                  const NationType nation,
                  s32 *found_x,
                  s32 *found_y)
{
    s32 best = 0;

    for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
    {
        s32 x;
        s32 y;

        if (!scavenge_get_stash_spot(nation, spot, &x, &y))
        {
            continue;
        }

        const s32 z = scavenge_find_top_resource(world, x, y, ROOF_FLOOR_NUMBER);

        if (z >= 0 && block_get_value(world_get_block_type(world, x, y, z)) > best)
        {
            best = block_get_value(world_get_block_type(world, x, y, z));
            *found_x = x;
            *found_y = y;
        }
    }

    return best > 0;
}

int
salvage_station_is_taken(const Population *population,
                         const Agent *agent)
{
    if (task_is_queued_by_other(population, agent, TASK_TYPE_SALVAGE, INDEX_NONE))
    {
        return true;
    }

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *other = &population->agents.agent[index];

        if (
            other != agent &&
            other->nation_type == agent->nation_type &&
            other->condition == AGENT_CONDITION_ALIVE &&
            other->activity == (u8)ACTIVITY_SALVAGE &&
            (other->task_count > 0 || block_get_value(other->held_block) > 0)
        )
        {
            return true;
        }
    }

    return false;
}

int
salvage_append_tasks(const World *world,
                     Agent *agent)
{
    const IVec3 station = nation_get_salvage_cell(agent->nation_type);
    s32 beside_x;
    s32 beside_y;

    if (
        !scavenge_find_beside(
            world,
            agent,
            station.x,
            station.y,
            ROOF_FLOOR_NUMBER,
            &beside_x,
            &beside_y
        )
    )
    {
        return false;
    }

    task_append(agent, TASK_TYPE_WALK, beside_x, beside_y, ROOF_FLOOR_NUMBER, 0);
    task_append(agent, TASK_TYPE_SALVAGE, station.x, station.y, ROOF_FLOOR_NUMBER, 0);

    return true;
}

void
salvage_plan(World *world,
             Population *population,
             Agent *agent)
{
    const NationType nation = agent->nation_type;
    s32 x;
    s32 y;
    s32 beside_x;
    s32 beside_y;

    if (agent->held_block != BLOCK_TYPE_NONE)
    {
        if (
            block_get_value(agent->held_block) > 0 &&
            !task_is_queued_by_other(population, agent, TASK_TYPE_SALVAGE, INDEX_NONE) &&
            salvage_append_tasks(world, agent)
        )
        {
            return;
        }

        if (!scavenge_append_stash_tasks(world, population, agent))
        {
            task_append(agent, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, STASH_WAIT_STEPS);
        }

        return;
    }

    if (
        (
            trade_find_platform_stock(world, nation, &x, &y) ||
            salvage_find_pile(world, nation, &x, &y)
        ) &&
        scavenge_find_beside(world, agent, x, y, ROOF_FLOOR_NUMBER, &beside_x, &beside_y)
    )
    {
        task_append(agent, TASK_TYPE_WALK, beside_x, beside_y, ROOF_FLOOR_NUMBER, 0);
        task_append(agent, TASK_TYPE_TAKE_BLOCK, x, y, ROOF_FLOOR_NUMBER, 0);
        return;
    }

    task_append(agent, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, STASH_WAIT_STEPS);
}

TaskStatus
salvage_update(World *world,
               Population *population,
               Agent *agent)
{
    (void)world;
    (void)population;

    if (block_get_value(agent->held_block) == 0)
    {
        return TASK_STATUS_DONE;
    }

    if (++agent->task[0].counter < SALVAGE_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    for (s32 type = 0; type < COMPONENT_TYPE_COUNT; ++type)
    {
        agent->component[type] += SALVAGE_YIELD * block_get_component_count(
            agent->held_block,
            (ComponentType)type);
    }

    agent->held_block = (BlockType)BLOCK_TYPE_NONE;

    return TASK_STATUS_DONE;
}
