#include "app/production.h"

#include "app/agent.h"
#include "app/constants.h"
#include "app/item.h"
#include "app/need.h"
#include "app/population.h"
#include "app/salvage.h"
#include "app/scavenge.h"
#include "app/world.h"

const ProvisionRecord PROVISION_RECORD[PROVISION_COUNT] =
{
    { ITEM_TYPE_RATION, BLOCK_TYPE_FOOD_STATION },
    { ITEM_TYPE_WATER,  BLOCK_TYPE_WATER_STATION }
};

static int
production_station_stands(const World *world,
                          const NationType nation,
                          const ProvisionType provision)
{
    const IVec3 cell = nation_get_provision_cell(nation, provision);

    return (
        world_get_block_type(world, cell.x, cell.y, cell.z) ==
        PROVISION_RECORD[provision].block_type
    );
}

s32
production_count_coming(const Population *population,
                        const Agent *agent,
                        const ProvisionType provision)
{
    const Batch *batch = &population->station_batch[agent->nation_type][provision];

    return batch->owner_id == agent->id ? batch->amount : 0;
}

static int
production_station_is_taken(const Population *population,
                            const Agent *agent,
                            const ProvisionType provision)
{
    return (
        task_is_queued_by_other(population, agent, TASK_TYPE_LOAD_STATION, provision) ||
        task_is_queued_by_other(population, agent, TASK_TYPE_COLLECT_BATCH, provision)
    );
}

static int
production_batch_is_ready(const World *world,
                          Population *population,
                          const Agent *agent,
                          const ProvisionType provision)
{
    const Batch *batch = &population->station_batch[agent->nation_type][provision];

    if (
        !production_station_stands(world, agent->nation_type, provision) ||
        batch->amount == 0 ||
        world->clock.step < batch->ready_step
    )
    {
        return false;
    }

    const Agent *owner = agent_list_find(&population->agents, batch->owner_id);

    return (
        batch->owner_id == agent->id ||
        owner == NULL ||
        owner->condition != AGENT_CONDITION_ALIVE
    );
}

static int
production_wants_load(const World *world,
                      const Population *population,
                      const Agent *agent,
                      const ProvisionType provision)
{
    const s32 held = (
        inventory_count_type(agent, PROVISION_RECORD[provision].item_type) +
        production_count_coming(population, agent, provision)
    );

    return (
        held < AGENT_PROVISIONS_WANTED + need_count_children(population, agent) &&
        salvage_get_value(agent) >= STATION_BATCH_COST &&
        production_station_stands(world, agent->nation_type, provision) &&
        population->station_batch[agent->nation_type][provision].amount == 0
    );
}

static int
production_wants_collect(const World *world,
                         Population *population,
                         const Agent *agent,
                         const ProvisionType provision)
{
    return (
        production_batch_is_ready(world, population, agent, provision) &&
        !production_station_is_taken(population, agent, provision)
    );
}

int
production_has_work(const World *world,
                    Population *population,
                    const Agent *agent)
{
    for (s32 i = 0; i < PROVISION_COUNT; ++i)
    {
        const ProvisionType provision = (ProvisionType)i;

        if (
            production_wants_collect(world, population, agent, provision) ||
            (
                production_wants_load(world, population, agent, provision) &&
                !production_station_is_taken(population, agent, provision)
            )
        )
        {
            return true;
        }
    }

    return false;
}

static void
production_append_station_tasks(const World *world,
                                Agent *agent,
                                const ProvisionType provision,
                                const TaskType type)
{
    const IVec3 cell = nation_get_provision_cell(agent->nation_type, provision);
    s32 beside_x;
    s32 beside_y;

    if (
        !scavenge_find_beside(
            world,
            agent,
            cell.x,
            cell.y,
            ROOF_FLOOR_NUMBER,
            &beside_x,
            &beside_y
        )
    )
    {
        task_append(agent, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, STASH_WAIT_STEPS);
        return;
    }

    task_append(agent, TASK_TYPE_WALK, beside_x, beside_y, ROOF_FLOOR_NUMBER, 0);
    task_append(agent, type, provision, 0, ROOF_FLOOR_NUMBER, 0);
}

void
production_plan(const World *world,
                Population *population,
                Agent *agent)
{
    for (s32 provision = 0; provision < PROVISION_COUNT; ++provision)
    {
        if (production_wants_collect(world, population, agent, (ProvisionType)provision))
        {
            production_append_station_tasks(
                world,
                agent,
                (ProvisionType)provision,
                TASK_TYPE_COLLECT_BATCH);
            return;
        }
    }

    for (s32 provision = 0; provision < PROVISION_COUNT; ++provision)
    {
        if (
            production_wants_load(world, population, agent, (ProvisionType)provision) &&
            !production_station_is_taken(population, agent, (ProvisionType)provision)
        )
        {
            production_append_station_tasks(
                world,
                agent,
                (ProvisionType)provision,
                TASK_TYPE_LOAD_STATION);
            return;
        }
    }
}

TaskStatus
production_update_load(World *world,
                       Population *population,
                       Agent *agent)
{
    const ProvisionType provision = (ProvisionType)agent->task[0].x;

    if (!production_wants_load(world, population, agent, provision))
    {
        return TASK_STATUS_DONE;
    }

    if (++agent->task[0].counter < STATION_LOAD_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    salvage_pay(agent, STATION_BATCH_COST);

    Batch *batch = &population->station_batch[agent->nation_type][provision];

    batch->owner_id = agent->id;
    batch->amount = STATION_BATCH_YIELD;
    batch->ready_step = world->clock.step + STATION_BATCH_STEPS;
    population->nation_made_count[agent->nation_type] += STATION_BATCH_YIELD;

    return TASK_STATUS_DONE;
}

TaskStatus
production_update_collect(World *world,
                          Population *population,
                          Agent *agent)
{
    const ProvisionType provision = (ProvisionType)agent->task[0].x;
    if (!production_batch_is_ready(world, population, agent, provision))
    {
        return TASK_STATUS_DONE;
    }

    if (++agent->task[0].counter < STATION_LOAD_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    Batch *batch = &population->station_batch[agent->nation_type][provision];
    Item item = item_make(
        PROVISION_RECORD[provision].item_type,
        ITEM_AMOUNT_START,
        ITEM_QUALITY_START);

    item.quantity = batch->amount;

    if (inventory_add(agent, item))
    {
        batch->amount = 0;
    }

    return TASK_STATUS_DONE;
}
