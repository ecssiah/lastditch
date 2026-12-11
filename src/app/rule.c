// ============================================================================
// File:    src/app/rule.c
// Layer:   app
// Purpose: Implementation of the ruling system declared in app/rule.h.
// ============================================================================

#include "app/rule.h"

#include <assert.h>

#include "app/construction.h"
#include "app/need.h"
#include "app/population.h"
#include "app/scavenge.h"
#include "app/task.h"
#include "app/trade.h"
#include "app/world.h"
#include "core/geometry.h"

// ----------------------------------------------------------------------------
// Function: rule_plan_rest
// Purpose:  What Rest asks of an agent with no tasks: put away the block it holds,
//           if there is room for it at home, and the provisions it carries, or else consume what it wants from the
//           storage block, or else get home and wander around there, pausing after
//           each leg. An agent away from home walks straight back. One already close
//           by looks ahead for somewhere to walk, as a search does, staying within
//           NATION_WANDER_RADIUS of home.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    actor.held_block, actor.position, actor.nation_type, NATION_DIRECTION,
//           population.inventory, population.need, the nation's store
// Writes:   population.tasks, population.random
// ----------------------------------------------------------------------------
static void
rule_plan_rest(World *world,
               Population *population,
               const s32 row,
               const s32 actor_row)
{
    const ActorTable *actor = &population->actor;
    const IVec3 home = nation_get_home(actor->nation_type[actor_row]);
    const s32 floor_number = world_get_floor(home.z);
    const s32 x = (s32)f32_floor(actor->position[AXIS_X][actor_row]);
    const s32 y = (s32)f32_floor(actor->position[AXIS_Y][actor_row]);
    const s32 actor_floor = world_get_floor((s32)f32_floor(actor->position[AXIS_Z][actor_row]));

    // Plating left over from building goes back to the nation's.
    construction_return_load(population, row, actor_row);

    // A block with no room for it at home stays in hand while the agent rests and
    // eats.
    if (actor->held_block[actor_row] != BLOCK_TYPE_NONE && scavenge_append_stash_tasks(world, population, row, actor_row))
    {
        return;
    }

    if (trade_agent_carries_provisions(population, actor->actor_id[actor_row]))
    {
        trade_append_store_tasks(world, population, row, actor_row);
        return;
    }

    if (need_append_consume_tasks(world, population, row, actor_row))
    {
        return;
    }

    if (actor_floor == floor_number &&
        x >= home.x - NATION_WANDER_RADIUS && x <= home.x + NATION_WANDER_RADIUS &&
        y >= home.y - NATION_WANDER_RADIUS && y <= home.y + NATION_WANDER_RADIUS)
    {
        task_table_append(&population->tasks, row, TASK_TYPE_WANDER, home.x, home.y, floor_number, NATION_WANDER_RADIUS);
    }
    else
    {
        task_table_append(&population->tasks, row, TASK_TYPE_WALK, home.x, home.y, floor_number, 0);
    }

    task_table_append(
        &population->tasks, row, TASK_TYPE_PAUSE, 0, 0, floor_number,
        random_uniform_s32(&population->random, WANDER_PAUSE_STEPS_MIN, WANDER_PAUSE_STEPS_MAX)
    );
}

// ----------------------------------------------------------------------------
// Function: rule_plan_trade
// Purpose:  What Trade asks of an agent with no tasks: an economic agent goes about
//           trading, and any other rests.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    actor.specialization; see trade_plan and rule_plan_rest
// Writes:   see trade_plan and rule_plan_rest
// ----------------------------------------------------------------------------
static void
rule_plan_trade(World *world,
                Population *population,
                const s32 row,
                const s32 actor_row)
{
    if (population->actor.specialization[actor_row] == SPECIALIZATION_ECONOMIC)
    {
        trade_plan(world, population, row, actor_row);
    }
    else
    {
        rule_plan_rest(world, population, row, actor_row);
    }
}

// ----------------------------------------------------------------------------
// Function: rule_plan_develop
// Purpose:  What Develop asks of an agent with no tasks: take the next step in putting
//           up the nation's buildings, or rest if none is left to put up.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    see construction_plan and rule_plan_rest
// Writes:   see construction_plan and rule_plan_rest
// ----------------------------------------------------------------------------
static void
rule_plan_develop(World *world,
                  Population *population,
                  const s32 row,
                  const s32 actor_row)
{
    if (!construction_plan(world, population, row, actor_row))
    {
        rule_plan_rest(world, population, row, actor_row);
    }
}

const RuleRecord RULE_TABLE[RULE_COUNT] =
{
    // name         plan               rest per step
    { "Rest",       rule_plan_rest,    1.0f / (f32)NEED_REST_ENERGY_STEPS },
    { "Scavenge",   scavenge_plan,     -1.0f / (f32)NEED_SCAVENGE_ENERGY_STEPS },
    { "Trade",      rule_plan_trade,   -1.0f / (f32)NEED_TRADE_ENERGY_STEPS },
    { "Develop",    rule_plan_develop, -1.0f / (f32)NEED_DEVELOP_ENERGY_STEPS }
};

// ----------------------------------------------------------------------------
// Function: rule_change_specialization
// Purpose:  Moves one agent of a nation from one specialization to another: the last
//           one by key that has it, so that the first agents keep their callings. Under
//           Trade it takes up its new part at once.
// Params:   world      - the world the agents act in
//           population - population database
//           nation     - nation to rule
//           from       - specialization to take, or SPECIALIZATION_NONE
//           to         - specialization to give, or SPECIALIZATION_NONE
// Returns:  false, changing nothing, when no agent has the one to take.
// Reads:    population.tasks, actor.nation_type, actor.specialization
// Writes:   actor.specialization and the agent's hat (population_set_specialization);
//           see task_interrupt
// ----------------------------------------------------------------------------
static int
rule_change_specialization(World *world,
                           Population *population,
                           const NationType nation,
                           const SpecializationType from,
                           const SpecializationType to)
{
    ActorTable *actor = &population->actor;

    for (s32 row = population->tasks.row_count - 1; row >= 0; --row)
    {
        const s32 actor_row = actor_table_find_row(actor, population->tasks.actor_id[row]);

        // Only the living change their calling.
        if (actor->nation_type[actor_row] == nation && actor->specialization[actor_row] == (u8)from &&
            actor->condition[actor_row] == ACTOR_CONDITION_ALIVE)
        {
            population_set_specialization(population, actor_row, to);

            if (population->nation_rule[nation] == RULE_TRADE)
            {
                task_interrupt(world, population, row);
            }

            return true;
        }
    }

    return false;
}

// Documented in src/app/rule.h.
s32
rule_count_specialization(const Population *population,
                          const NationType nation,
                          const SpecializationType specialization)
{
    const ActorTable *actor = &population->actor;
    s32 count = 0;

    for (s32 row = 0; row < population->tasks.row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, population->tasks.actor_id[row]);

        count += actor->nation_type[actor_row] == nation && actor->specialization[actor_row] == (u8)specialization;
    }

    return count;
}

// Documented in src/app/rule.h.
int
rule_add_specialization(World *world,
                        Population *population,
                        const NationType nation,
                        const SpecializationType specialization)
{
    return rule_change_specialization(world, population, nation, SPECIALIZATION_NONE, specialization);
}

// Documented in src/app/rule.h.
int
rule_remove_specialization(World *world,
                           Population *population,
                           const NationType nation,
                           const SpecializationType specialization)
{
    return rule_change_specialization(world, population, nation, specialization, SPECIALIZATION_NONE);
}

// Documented in src/app/rule.h.
NationType
rule_get_judge_nation(const Population *population)
{
    const s32 row = actor_table_find_row(&population->actor, population->judge_id);

    assert(row != TABLE_ROW_NONE);

    return population->actor.nation_type[row];
}

// Documented in src/app/rule.h.
void
rule_set_nation_rule(World *world,
                     Population *population,
                     const NationType nation,
                     const RuleType rule)
{
    if (population->nation_rule[nation] == (u8)rule)
    {
        return;
    }

    population->nation_rule[nation] = (u8)rule;

    for (s32 row = 0; row < population->tasks.row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(&population->actor, population->tasks.actor_id[row]);

        if (population->actor.nation_type[actor_row] == nation)
        {
            task_interrupt(world, population, row);
        }
    }
}

// Documented in src/app/rule.h.
void
rule_set_nation_scavenge_floor(World *world,
                               Population *population,
                               const NationType nation,
                               const s32 floor_number)
{
    TaskTable *tasks = &population->tasks;
    const ActorTable *actor = &population->actor;
    const s32 lowest = s32_max(0, s32_min(floor_number, ROOF_FLOOR_NUMBER - 1));

    population->nation_scavenge_floor[nation] = lowest;

    for (s32 row = 0; row < tasks->row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, tasks->actor_id[row]);
        const s32 actor_floor = world_get_floor((s32)f32_floor(actor->position[AXIS_Z][actor_row]));

        if (actor->nation_type[actor_row] != nation || tasks->task_count[row] == 0)
        {
            continue;
        }

        if ((population->nation_rule[nation] == RULE_SCAVENGE || population->nation_rule[nation] == RULE_DEVELOP) && (actor_floor < lowest || tasks->floor_number[row * TASK_CAPACITY] < lowest))
        {
            task_interrupt(world, population, row);
        }
    }
}

// Documented in src/app/rule.h.
RuleType
rule_get_judge_rule(const Population *population)
{
    return (RuleType)population->nation_rule[rule_get_judge_nation(population)];
}

// Documented in src/app/rule.h.
void
rule_set_judge_rule(World *world,
                    Population *population,
                    const RuleType rule)
{
    rule_set_nation_rule(world, population, rule_get_judge_nation(population), rule);
}
