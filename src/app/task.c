#include "app/task.h"

#include <assert.h>
#include <string.h>

#include "app/agent.h"
#include "app/combat.h"
#include "app/construction.h"
#include "app/navigation.h"
#include "app/need.h"
#include "app/population.h"
#include "app/raider.h"
#include "app/scavenge.h"
#include "app/survival.h"
#include "app/trade.h"
#include "app/world.h"

void
task_append(Agent *agent,
            const TaskType type,
            const s32 x,
            const s32 y,
            const s32 floor_number,
            const s32 counter)
{
    assert(agent->task_count < TASK_CAPACITY);

    Task *task = &agent->task[agent->task_count];

    task->type = (u8)type;
    task->phase = 0;
    task->x = x;
    task->y = y;
    task->floor_number = floor_number;
    task->counter = counter;

    ++agent->task_count;
}

void
task_push_front(Agent *agent,
                const TaskType type,
                const s32 x,
                const s32 y,
                const s32 floor_number,
                const s32 counter)
{
    assert(agent->task_count < TASK_CAPACITY);

    for (s32 index = agent->task_count; index > 0; --index)
    {
        agent->task[index] = agent->task[index - 1];
    }

    Task *task = &agent->task[0];

    task->type = (u8)type;
    task->phase = 0;
    task->x = x;
    task->y = y;
    task->floor_number = floor_number;
    task->counter = counter;

    ++agent->task_count;
}

void
task_pop_front(Agent *agent)
{
    assert(agent->task_count > 0);

    for (s32 index = 1; index < agent->task_count; ++index)
    {
        agent->task[index - 1] = agent->task[index];
    }

    --agent->task_count;
}

static TaskStatus
task_update_walk(World *world,
                 Population *population,
                 Agent *agent)
{
    Task *task = &agent->task[0];

    (void)world;

    if (task->phase == 0)
    {
        task->phase = 1;

        navigation_request(population, agent, task->x, task->y, task->floor_number);

        return TASK_STATUS_RUNNING;
    }

    if (agent->path.status == PATH_STATUS_IDLE)
    {
        return TASK_STATUS_DONE;
    }

    return agent->path.status == PATH_STATUS_UNREACHABLE
        ? TASK_STATUS_FAILED
        : TASK_STATUS_RUNNING;
}

static TaskStatus
task_update_pause(World *world,
                  Population *population,
                  Agent *agent)
{
    (void)world;
    (void)population;

    return --agent->task[0].counter <= 0 ? TASK_STATUS_DONE : TASK_STATUS_RUNNING;
}

static TaskStatus
task_update_wander(World *world,
                   Population *population,
                   Agent *agent)
{
    Task *task = &agent->task[0];
    const u8 status = agent->path.status;

    if (task->phase == SEARCH_PHASE_WALKING)
    {
        if (status == PATH_STATUS_IDLE)
        {
            return TASK_STATUS_DONE;
        }

        return status == PATH_STATUS_UNREACHABLE ? TASK_STATUS_FAILED : TASK_STATUS_RUNNING;
    }

    if (status != PATH_STATUS_IDLE && status != PATH_STATUS_UNREACHABLE)
    {
        if (!population_is_deciding(world->clock.step, agent->id))
        {
            return TASK_STATUS_RUNNING;
        }

        if (scavenge_wander(
                world,
                population,
                agent,
                task->floor_number,
                task->x,
                task->y,
                task->counter))
        {
            task->phase = SEARCH_PHASE_WALKING;
        }

        return TASK_STATUS_RUNNING;
    }

    if (scavenge_search_move(world, population, agent, task->x, task->y, task->counter))
    {
        task->phase = SEARCH_PHASE_WALKING;
    }

    return TASK_STATUS_RUNNING;
}

static TaskStatus
task_update_idle(World *world,
                 Population *population,
                 Agent *agent)
{
    s32 *counter = &agent->task[0].counter;

    (void)world;
    (void)population;

    if (*counter == 0)
    {
        return TASK_STATUS_RUNNING;
    }

    return --*counter > 0 ? TASK_STATUS_RUNNING : TASK_STATUS_DONE;
}

const TaskRecord TASK_RECORD[TASK_TYPE_COUNT] =
{
    { "Walk",             task_update_walk,       false },
    { "Pause",            task_update_pause,      false },
    { "Search resource",  scavenge_update_search, false },
    { "Gather block",     scavenge_update_gather, false },
    { "Stash block",      scavenge_update_stash,  true },
    { "Wander",           task_update_wander,     false },
    { "Idle",             task_update_idle,       false },
    { "Consume",          need_update_consume,    false },
    { "Take block",       trade_update_take_block, false },
    { "Offer",            trade_update_offer,     false },
    { "Store provisions", trade_update_store,     true },
    { "Raise station",    construction_update_raise, false },
    { "Recover plating",  construction_update_recover, false },
    { "Form slice",       construction_update_form, false },
    { "Build slice",      construction_update_build, true },
    { "Engage",           combat_update_engage,   false },
    { "Loot",             combat_update_loot,     false },
    { "Flee",             combat_update_flee,     true },
    { "Depart",           raider_update_depart, false }
};

#define TASK_ROUNDS_PER_STEP 4

static void
task_step_agent(World *world,
                Population *population,
                Agent *agent)
{
    if (agent->condition != AGENT_CONDITION_ALIVE)
    {
        return;
    }

    for (s32 round = 0; round < TASK_ROUNDS_PER_STEP; ++round)
    {
        if (agent->task_count == 0)
        {
            if (agent->role == AGENT_ROLE_RAIDER)
            {
                raider_plan(world, population, agent);
            }
            else if (agent->stays_put)
            {
                task_append(
                    agent,
                    TASK_TYPE_IDLE,
                    0,
                    0,
                    world_get_floor((s32)f32_floor(agent->position.z)),
                    0);
            }
            else if (!combat_append_loot_tasks(world, population, agent))
            {
                survival_plan(world, population, agent);
            }

            if (agent->task_count == 0)
            {
                return;
            }
        }

        const TaskStatus status = TASK_RECORD[agent->task[0].type].update(
            world,
            population,
            agent);

        if (status == TASK_STATUS_DONE)
        {
            task_pop_front(agent);
            continue;
        }

        if (status == TASK_STATUS_FAILED)
        {
            construction_return_load(population, agent);

            agent->task_count = 0;

            if (agent->path.status == PATH_STATUS_UNREACHABLE)
            {
                task_append(agent, TASK_TYPE_PAUSE, 0, 0, 0, NAVIGATION_FAILED_PAUSE_STEPS);
            }
        }

        return;
    }
}

void
task_update(World *world,
            Population *population)
{
    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];

        if (agent_has_tasks(agent))
        {
            task_step_agent(world, population, agent);
        }
    }
}

void
task_interrupt(World *world,
               Population *population,
               Agent *agent)
{
    s32 keep_count = 0;

    for (s32 index = 0; index < agent->task_count; ++index)
    {
        if (TASK_RECORD[agent->task[index].type].finishes_when_interrupted)
        {
            keep_count = index + 1;
        }
    }

    agent->task_count = keep_count;

    if (keep_count == 0)
    {
        task_step_agent(world, population, agent);
    }
}
