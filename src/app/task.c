// ============================================================================
// File:    src/app/task.c
// Layer:   app
// Purpose: Implementation of the task system declared in app/task.h, and of the
//          simple tasks that belong to no particular behavior.
// ============================================================================

#include "app/task.h"

#include "app/combat.h"
#include "app/construction.h"
#include "app/navigation.h"
#include "app/need.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/raider.h"
#include "app/trade.h"
#include "app/world.h"

// ----------------------------------------------------------------------------
// Function: task_update_walk
// Purpose:  Walks an agent to the task's cell: requests the route when the task
//           starts, then waits for it to finish.
// Params:   world      - not used
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - not used
// Returns:  DONE on arrival, FAILED when there is no way there, else RUNNING.
// Reads:    the agent's current task, population.path.status
// Writes:   the task's phase, population.path
// ----------------------------------------------------------------------------
static TaskStatus
task_update_walk(World *world,
                 Population *population,
                 const s32 row,
                 const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    const s32 offset = row * TASK_CAPACITY;
    const s32 actor_id = tasks->actor_id[row];

    (void)world;
    (void)actor_row;

    if (tasks->phase[offset] == 0)
    {
        tasks->phase[offset] = 1;

        navigation_request(population, actor_id, tasks->x[offset], tasks->y[offset], tasks->floor_number[offset]);

        return TASK_STATUS_RUNNING;
    }

    s32 path_row = path_table_find_row(&population->path, actor_id);

    if (population->path.status[path_row] == PATH_STATUS_IDLE)
    {
        return TASK_STATUS_DONE;
    }

    return population->path.status[path_row] == PATH_STATUS_UNREACHABLE ? TASK_STATUS_FAILED : TASK_STATUS_RUNNING;
}

// ----------------------------------------------------------------------------
// Function: task_update_pause
// Purpose:  Counts down the steps of a pause.
// Params:   world      - not used
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - not used
// Returns:  DONE when the pause is over, else RUNNING.
// Reads:    the agent's current task
// Writes:   the task's counter
// ----------------------------------------------------------------------------
static TaskStatus
task_update_pause(World *world,
                  Population *population,
                  const s32 row,
                  const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    const s32 offset = row * TASK_CAPACITY;

    (void)world;
    (void)actor_row;

    return --tasks->counter[offset] <= 0 ? TASK_STATUS_DONE : TASK_STATUS_RUNNING;
}

// ----------------------------------------------------------------------------
// Function: task_update_wander
// Purpose:  One leg of wandering around the task's cell, staying within the task's
//           counter of it along each axis: looks ahead for somewhere to walk, as a
//           search does, and walks there. A route the agent was already on is
//           replaced as soon as there is somewhere to go instead.
// Params:   world      - the world to look through
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE on arrival, FAILED when there is no way there, else RUNNING. The
//           task may be replaced by standing idle; see scavenge_search_move.
// Reads:    the agent's current task, population.path.status; see
//           scavenge_search_move
// Writes:   the task's phase; see scavenge_search_move
// ----------------------------------------------------------------------------
static TaskStatus
task_update_wander(World *world,
                   Population *population,
                   const s32 row,
                   const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    const s32 offset = row * TASK_CAPACITY;
    const s32 actor_id = tasks->actor_id[row];
    const u8 status = population->path.status[path_table_find_row(&population->path, actor_id)];

    if (tasks->phase[offset] == SEARCH_PHASE_WALKING)
    {
        if (status == PATH_STATUS_IDLE)
        {
            return TASK_STATUS_DONE;
        }

        return status == PATH_STATUS_UNREACHABLE ? TASK_STATUS_FAILED : TASK_STATUS_RUNNING;
    }

    if (status != PATH_STATUS_IDLE && status != PATH_STATUS_UNREACHABLE)
    {
        // The agent cannot turn around while a route is still steering it.
        if (scavenge_wander(world, population, actor_id, actor_row, tasks->floor_number[offset], tasks->x[offset], tasks->y[offset], tasks->counter[offset]))
        {
            tasks->phase[offset] = SEARCH_PHASE_WALKING;
        }

        return TASK_STATUS_RUNNING;
    }

    if (scavenge_search_move(world, population, row, actor_row, tasks->x[offset], tasks->y[offset], tasks->counter[offset]))
    {
        tasks->phase[offset] = SEARCH_PHASE_WALKING;
    }

    return TASK_STATUS_RUNNING;
}

// ----------------------------------------------------------------------------
// Function: task_update_idle
// Purpose:  Stands still. Only a new rule ends this task.
// Params:   world      - not used
//           population - not used
//           row        - not used
//           actor_row  - not used
// Returns:  TASK_STATUS_RUNNING.
// Reads:    nothing
// Writes:   nothing
// ----------------------------------------------------------------------------
static TaskStatus
task_update_idle(World *world,
                 Population *population,
                 const s32 row,
                 const s32 actor_row)
{
    (void)world;
    (void)population;
    (void)row;
    (void)actor_row;

    return TASK_STATUS_RUNNING;
}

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

// ----------------------------------------------------------------------------
// Function: task_step_agent
// Purpose:  One simulation step of one agent: with no tasks, a raider makes its
//           own plan, one that stays put stands idle, and anyone else loots a body
//           in view or asks its rule; then it works on the current one. The dead do
//           nothing.
// Params:   world      - the world to act in
//           population - population database
//           row        - row of the agent in the task table
// Returns:  nothing
// Reads:    population.tasks, actor.nation_type, population.nation_rule
// Writes:   population.tasks, and whatever the plan and the task write
// ----------------------------------------------------------------------------
static void
task_step_agent(World *world,
                Population *population,
                const s32 row)
{
    TaskTable *tasks = &population->tasks;
    const s32 actor_row = actor_table_find_row(&population->actor, tasks->actor_id[row]);

    // The dead do nothing more.
    if (population->actor.condition[actor_row] != ACTOR_CONDITION_ALIVE)
    {
        return;
    }

    if (tasks->task_count[row] == 0)
    {
        // A raider answers to no rule. Anyone else first sees to a body in view that
        // has something for it, then does what its nation's rule asks.
        if (population->actor.actor_type[actor_row] == ACTOR_TYPE_RAIDER)
        {
            raider_plan(world, population, row, actor_row);
        }
        else if (population->actor.stays_put[actor_row])
        {
            // One put down to hold its ground answers to no rule and stands there.
            task_table_append(tasks, row, TASK_TYPE_IDLE, 0, 0, world_get_floor((s32)f32_floor(population->actor.position[AXIS_Z][actor_row])), 0);
        }
        else if (!combat_append_loot_tasks(world, population, row, actor_row))
        {
            const RuleType rule = (RuleType)population->nation_rule[population->actor.nation_type[actor_row]];

            RULE_TABLE[rule].plan(world, population, row, actor_row);
        }

        if (tasks->task_count[row] == 0)
        {
            return;
        }
    }

    TaskStatus status = TASK_TABLE[tasks->type[row * TASK_CAPACITY]].update(world, population, row, actor_row);

    if (status == TASK_STATUS_DONE)
    {
        task_table_pop_front(tasks, row);
    }
    else if (status == TASK_STATUS_FAILED)
    {
        construction_return_load(population, row, actor_row);

        tasks->task_count[row] = 0;

        // An agent that cannot get where it was going stands a while before it
        // decides again, rather than asking for the same failing route every step.
        if (population->path.status[path_table_find_row(&population->path, tasks->actor_id[row])] == PATH_STATUS_UNREACHABLE)
        {
            task_table_append(tasks, row, TASK_TYPE_PAUSE, 0, 0, 0, NAVIGATION_FAILED_PAUSE_STEPS);
        }
    }
}

// Documented in src/app/task.h.
void
task_update(World *world,
            Population *population)
{
    for (s32 row = 0; row < population->tasks.row_count; ++row)
    {
        task_step_agent(world, population, row);
    }
}

// Documented in src/app/task.h.
void
task_interrupt(World *world,
               Population *population,
               const s32 row)
{
    TaskTable *tasks = &population->tasks;
    s32 keep_count = 0;

    for (s32 index = 0; index < tasks->task_count[row]; ++index)
    {
        if (TASK_TABLE[tasks->type[row * TASK_CAPACITY + index]].finishes_when_interrupted)
        {
            keep_count = index + 1;
        }
    }

    tasks->task_count[row] = keep_count;

    if (keep_count == 0)
    {
        task_step_agent(world, population, row);
    }
}
