// ============================================================================
// File:    src/app/task.c
// Layer:   app
// Purpose: Implementation of the task system declared in app/task.h, and of the
//          simple tasks that belong to no particular behavior.
// ============================================================================

#include "app/task.h"

#include <assert.h>
#include <string.h>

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

// ----------------------------------------------------------------------------
// Function: task_table_write
// Purpose:  Writes one task into a slot of an agent's list.
// Params:   table        - table to edit
//           offset       - position of the slot in the task columns
//           type         - type of the task
//           x            - column of the task along X
//           y            - column of the task along Y
//           floor_number - floor of the task
//           counter      - starting value of the task's counter
// Returns:  nothing
// Reads:    arguments only
// Writes:   the task columns at offset
// ----------------------------------------------------------------------------
static void
task_table_write(TaskTable *table,
                 const s32 offset,
                 const TaskType type,
                 const s32 x,
                 const s32 y,
                 const s32 floor_number,
                 const s32 counter)
{
    table->type[offset] = (u8)type;
    table->phase[offset] = 0;
    table->x[offset] = x;
    table->y[offset] = y;
    table->floor_number[offset] = floor_number;
    table->counter[offset] = counter;
}

// ----------------------------------------------------------------------------
// Function: task_table_copy
// Purpose:  Copies one task from one slot to another.
// Params:   table - table to edit
//           to    - position of the slot to write
//           from  - position of the slot to read
// Returns:  nothing
// Reads:    the task columns at from
// Writes:   the task columns at to
// ----------------------------------------------------------------------------
static void
task_table_copy(TaskTable *table,
                const s32 to,
                const s32 from)
{
    table->type[to] = table->type[from];
    table->phase[to] = table->phase[from];
    table->x[to] = table->x[from];
    table->y[to] = table->y[from];
    table->floor_number[to] = table->floor_number[from];
    table->counter[to] = table->counter[from];
}

// Documented in src/app/task.h.
void
task_table_delete_row(TaskTable *table,
                      const s32 row)
{
    assert(row >= 0 && row < table->row_count);
    column_close_row(table->actor_id, sizeof(s32), table->row_count, row);
    column_close_row(table->task_count, sizeof(s32), table->row_count, row);
    column_close_row(table->type, sizeof(u8) * TASK_CAPACITY, table->row_count, row);
    column_close_row(table->phase, sizeof(u8) * TASK_CAPACITY, table->row_count, row);
    column_close_row(table->x, sizeof(s32) * TASK_CAPACITY, table->row_count, row);
    column_close_row(table->y, sizeof(s32) * TASK_CAPACITY, table->row_count, row);
    column_close_row(table->floor_number, sizeof(s32) * TASK_CAPACITY, table->row_count, row);
    column_close_row(table->counter, sizeof(s32) * TASK_CAPACITY, table->row_count, row);

    table->row_count -= 1;
}

// Documented in src/app/task.h.
void
task_table_init(TaskTable *table,
                MemoryArena *arena,
                const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->actor_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->task_count = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->type = (u8 *)column_reserve(arena, sizeof(u8) * TASK_CAPACITY, capacity);
    table->phase = (u8 *)column_reserve(arena, sizeof(u8) * TASK_CAPACITY, capacity);
    table->x = (s32 *)column_reserve(arena, sizeof(s32) * TASK_CAPACITY, capacity);
    table->y = (s32 *)column_reserve(arena, sizeof(s32) * TASK_CAPACITY, capacity);
    table->floor_number = (s32 *)column_reserve(arena, sizeof(s32) * TASK_CAPACITY, capacity);
    table->counter = (s32 *)column_reserve(arena, sizeof(s32) * TASK_CAPACITY, capacity);

    table->row_capacity = capacity;
}

// Documented in src/app/task.h.
s32
task_table_insert(TaskTable *table,
                  const s32 actor_id)
{
    const s32 row = table->row_count;

    assert(row == 0 || table->actor_id[row - 1] < actor_id);

    table_require_room("task", row + 1, table->row_capacity);

    table->actor_id[row] = actor_id;
    table->task_count[row] = 0;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/task.h.
s32
task_table_find_row(const TaskTable *table,
                    const s32 actor_id)
{
    return key_column_find_row(table->actor_id, table->row_count, actor_id);
}

// Documented in src/app/task.h.
void
task_table_append(TaskTable *table,
                  const s32 row,
                  const TaskType type,
                  const s32 x,
                  const s32 y,
                  const s32 floor_number,
                  const s32 counter)
{
    assert(table->task_count[row] < TASK_CAPACITY);

    task_table_write(
        table,
        row * TASK_CAPACITY + table->task_count[row],
        type,
        x,
        y,
        floor_number,
        counter);

    ++table->task_count[row];
}

// Documented in src/app/task.h.
void
task_table_push_front(TaskTable *table,
                      const s32 row,
                      const TaskType type,
                      const s32 x,
                      const s32 y,
                      const s32 floor_number,
                      const s32 counter)
{
    const s32 base = row * TASK_CAPACITY;

    assert(table->task_count[row] < TASK_CAPACITY);

    for (s32 index = table->task_count[row]; index > 0; --index)
    {
        task_table_copy(table, base + index, base + index - 1);
    }

    task_table_write(table, base, type, x, y, floor_number, counter);

    ++table->task_count[row];
}

// Documented in src/app/task.h.
void
task_table_pop_front(TaskTable *table,
                     const s32 row)
{
    const s32 base = row * TASK_CAPACITY;

    assert(table->task_count[row] > 0);

    for (s32 index = 1; index < table->task_count[row]; ++index)
    {
        task_table_copy(table, base + index - 1, base + index);
    }

    --table->task_count[row];
}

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

        navigation_request(
            population,
            actor_id,
            tasks->x[offset],
            tasks->y[offset],
            tasks->floor_number[offset]);

        return TASK_STATUS_RUNNING;
    }

    s32 path_row = path_table_find_row(&population->path, actor_id);

    if (population->path.status[path_row] == PATH_STATUS_IDLE)
    {
        return TASK_STATUS_DONE;
    }

    return population->path.status[path_row] == PATH_STATUS_UNREACHABLE
        ? TASK_STATUS_FAILED
        : TASK_STATUS_RUNNING;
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
//           search does, and walks there. An agent with no route looks at once; one
//           still on a route looks again for somewhere to go instead only on its
//           decision steps, as population_is_deciding says.
// Params:   world      - the world to look through
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE on arrival, FAILED when there is no way there, else RUNNING. The
//           task may be replaced by standing idle; see scavenge_search_move.
// Reads:    the agent's current task, population.path.status, world.clock.step;
//           see scavenge_search_move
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
        // Whether somewhere better has come into view is a decision, made on the
        // agent's own decision steps.
        if (!population_is_deciding(world->clock.step, actor_id))
        {
            return TASK_STATUS_RUNNING;
        }

        // The agent cannot turn around while a route is still steering it.
        if (scavenge_wander(
                world,
                population,
                actor_id,
                actor_row,
                tasks->floor_number[offset],
                tasks->x[offset],
                tasks->y[offset],
                tasks->counter[offset]))
        {
            tasks->phase[offset] = SEARCH_PHASE_WALKING;
        }

        return TASK_STATUS_RUNNING;
    }

    if (scavenge_search_move(
            world,
            population,
            row,
            actor_row,
            tasks->x[offset],
            tasks->y[offset],
            tasks->counter[offset]))
    {
        tasks->phase[offset] = SEARCH_PHASE_WALKING;
    }

    return TASK_STATUS_RUNNING;
}

// ----------------------------------------------------------------------------
// Function: task_update_idle
// Purpose:  Stands still. A task with a counter ends when it runs out; one started
//           at zero, for a unit put down to hold its ground, lasts until it is
//           interrupted.
// Params:   world      - not used
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - not used
// Returns:  DONE once the counter runs out, else RUNNING.
// Reads:    the task's counter
// Writes:   the task's counter
// ----------------------------------------------------------------------------
static TaskStatus
task_update_idle(World *world,
                 Population *population,
                 const s32 row,
                 const s32 actor_row)
{
    s32 *counter = &population->tasks.counter[row * TASK_CAPACITY];

    (void)world;
    (void)actor_row;

    if (*counter == 0)
    {
        return TASK_STATUS_RUNNING;
    }

    return --*counter > 0 ? TASK_STATUS_RUNNING : TASK_STATUS_DONE;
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
// Constants: task rounds
// Purpose:   How far an agent may get through its list in one step.
// ----------------------------------------------------------------------------
// Most tasks an agent works on in one simulation step: one that finishes hands on to
// the next at once, so that no step is lost between tasks, up to this many.
#define TASK_ROUNDS_PER_STEP 4

// ----------------------------------------------------------------------------
// Function: task_step_agent
// Purpose:  One simulation step of one agent: with no tasks, a raider makes its
//           own plan, one that stays put stands idle, and anyone else loots a body
//           in view or decides for itself (survival_plan); then it works on the
//           current one. A task that
//           finishes hands on to the next in the same step, planning again if the
//           list is empty, up to TASK_ROUNDS_PER_STEP tasks, so that an agent loses
//           no time between tasks however long a step is. The dead do nothing.
// Params:   world      - the world to act in
//           population - population database
//           row        - row of the agent in the task table
// Returns:  nothing
// Reads:    population.tasks, actor.actor_type, actor.stays_put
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

    for (s32 round = 0; round < TASK_ROUNDS_PER_STEP; ++round)
    {
        if (tasks->task_count[row] == 0)
        {
            // A raider makes its own plans. Anyone else first sees to a body in view
            // that has something for it, then decides for itself what to do.
            if (population->actor.actor_type[actor_row] == ACTOR_TYPE_RAIDER)
            {
                raider_plan(world, population, row, actor_row);
            }
            else if (population->actor.stays_put[actor_row])
            {
                // One put down to hold its ground stands there.
                task_table_append(
                    tasks,
                    row,
                    TASK_TYPE_IDLE,
                    0,
                    0,
                    world_get_floor((s32)f32_floor(population->actor.position[AXIS_Z][actor_row])),
                    0);
            }
            else if (!combat_append_loot_tasks(world, population, row, actor_row))
            {
                survival_plan(world, population, row, actor_row);
            }

            if (tasks->task_count[row] == 0)
            {
                return;
            }
        }

        const TaskStatus status = TASK_TABLE[tasks->type[row * TASK_CAPACITY]].update(
            world,
            population,
            row,
            actor_row);

        if (status == TASK_STATUS_DONE)
        {
            task_table_pop_front(tasks, row);
            continue;
        }

        if (status == TASK_STATUS_FAILED)
        {
            construction_return_load(population, row, actor_row);

            tasks->task_count[row] = 0;

            // An agent that cannot get where it was going stands a while before it
            // decides again, rather than asking for the same failing route every step.
            const s32 path_row = path_table_find_row(&population->path, tasks->actor_id[row]);

            if (population->path.status[path_row] == PATH_STATUS_UNREACHABLE)
            {
                task_table_append(
                    tasks,
                    row,
                    TASK_TYPE_PAUSE,
                    0,
                    0,
                    0,
                    NAVIGATION_FAILED_PAUSE_STEPS);
            }
        }

        return;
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
