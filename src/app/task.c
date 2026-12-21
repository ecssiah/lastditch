// ============================================================================
// File:    src/app/task.c
// Layer:   app
// Purpose: Implementation of the task system declared in app/task.h, and of the
//          simple tasks that belong to no particular behavior.
// ============================================================================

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

// Adds a task to the end of an agent's list.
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

// Puts a task in front of an agent's list: it becomes the current task, and the one that was
// current resumes when it is done.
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

// Removes an agent's current task; the next one becomes current.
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

// Walks an agent to the task's cell: requests the route when the task starts, then waits for it to
// finish. Returns DONE on arrival, FAILED when there is no way there, else RUNNING.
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

// Counts down the steps of a pause. Returns DONE when the pause is over, else RUNNING.
static TaskStatus
task_update_pause(World *world,
                  Population *population,
                  Agent *agent)
{
    (void)world;
    (void)population;

    return --agent->task[0].counter <= 0 ? TASK_STATUS_DONE : TASK_STATUS_RUNNING;
}

// One leg of wandering around the task's cell, staying within the task's counter of it along each
// axis: looks ahead for somewhere to walk, as a search does, and walks there. An agent with no
// route looks at once; one still on a route looks again for somewhere to go instead only on its
// decision steps, as population_is_deciding says. Returns DONE on arrival, FAILED when there is no
// way there, else RUNNING. The task may be replaced by standing idle; see scavenge_search_move.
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
        // Whether somewhere better has come into view is a decision, made on the
        // agent's own decision steps.
        if (!population_is_deciding(world->clock.step, agent->id))
        {
            return TASK_STATUS_RUNNING;
        }

        // The agent cannot turn around while a route is still steering it.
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

// Stands still. A task with a counter ends when it runs out; one started at zero, for a unit put
// down to hold its ground, lasts until it is interrupted. Returns DONE once the counter runs out,
// else RUNNING.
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

// What each kind of task does, and what happens to it when the agent is interrupted. Adding a kind
// of task is adding a row.
const TaskRecord TASK_TABLE[TASK_TYPE_COUNT] =
{
    // name               update                  finishes when interrupted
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

// How far an agent may get through its list in one step.
// Most tasks an agent works on in one simulation step: one that finishes hands on to
// the next at once, so that no step is lost between tasks, up to this many.
#define TASK_ROUNDS_PER_STEP 4

// One simulation step of one agent: with no tasks, a raider makes its own plan, one that stays put
// stands idle, and anyone else loots a body in view or decides for itself (survival_plan); then it
// works on the current one. A task that finishes hands on to the next in the same step, planning
// again if the list is empty, up to TASK_ROUNDS_PER_STEP tasks, so that an agent loses no time
// between tasks however long a step is. The dead do nothing.
static void
task_step_agent(World *world,
                Population *population,
                Agent *agent)
{
    // The dead do nothing more.
    if (agent->condition != AGENT_CONDITION_ALIVE)
    {
        return;
    }

    for (s32 round = 0; round < TASK_ROUNDS_PER_STEP; ++round)
    {
        if (agent->task_count == 0)
        {
            // A raider makes its own plans. Anyone else first sees to a body in view
            // that has something for it, then decides for itself what to do.
            if (agent->role == AGENT_ROLE_RAIDER)
            {
                raider_plan(world, population, agent);
            }
            else if (agent->stays_put)
            {
                // One put down to hold its ground stands there.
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

        const TaskStatus status = TASK_TABLE[agent->task[0].type].update(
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

            // An agent that cannot get where it was going stands a while before it
            // decides again, rather than asking for the same failing route every step.
            if (agent->path.status == PATH_STATUS_UNREACHABLE)
            {
                task_append(agent, TASK_TYPE_PAUSE, 0, 0, 0, NAVIGATION_FAILED_PAUSE_STEPS);
            }
        }

        return;
    }
}

// Advances every agent by one simulation step: has it decide on more tasks if it has none, then
// works on the current one.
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

// Interrupts an agent, as when its calling changes. If any task on its list finishes when
// interrupted, that task and those before it stay and the rest are dropped; otherwise the whole
// list is dropped. An agent left with nothing decides again at once.
void
task_interrupt(World *world,
               Population *population,
               Agent *agent)
{
    s32 keep_count = 0;

    for (s32 index = 0; index < agent->task_count; ++index)
    {
        if (TASK_TABLE[agent->task[index].type].finishes_when_interrupted)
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
