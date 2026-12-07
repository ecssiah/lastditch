// ============================================================================
// File:    src/app/rule.c
// Layer:   app
// Purpose: Implementation of the ruling system declared in app/rule.h.
// ============================================================================

#include "app/rule.h"

#include <assert.h>

#include "app/population.h"
#include "app/scavenge.h"
#include "app/task.h"
#include "app/world.h"

// ----------------------------------------------------------------------------
// Function: rule_plan_gather_home
// Purpose:  What Gather Home asks of an agent with no tasks: put away the block
//           it holds, or else walk to a random walkable cell close to its
//           nation's home and pause there. An agent therefore comes home from
//           anywhere, then wanders around it.
// Params:   world      - the world to choose from
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    actor.held_block, actor.nation_type, NATION_DIRECTION,
//           world.cell.block_type
// Writes:   population.tasks, population.random
// ----------------------------------------------------------------------------
static void
rule_plan_gather_home(World* world, Population* population, const s32 row, const s32 actor_row)
{
    const IVec3 home = nation_get_home(population->actor.nation_type[actor_row]);
    const s32 floor_number = world_get_floor(home.z);
    s32 goal_x = home.x;
    s32 goal_y = home.y;
    s32 attempt;

    if (population->actor.held_block[actor_row] != BLOCK_TYPE_NONE)
    {
        scavenge_append_stash_tasks(population, row, actor_row);
        return;
    }

    for (attempt = 0; attempt < WANDER_GOAL_ATTEMPTS; ++attempt)
    {
        const s32 x = home.x + random_uniform_s32(&population->random, -NATION_WANDER_RADIUS, NATION_WANDER_RADIUS);
        const s32 y = home.y + random_uniform_s32(&population->random, -NATION_WANDER_RADIUS, NATION_WANDER_RADIUS);

        if (world_is_standable(world, x, y, floor_number))
        {
            goal_x = x;
            goal_y = y;
            break;
        }
    }

    task_table_append(&population->tasks, row, TASK_TYPE_WALK, goal_x, goal_y, floor_number, 0);
    task_table_append(
        &population->tasks, row, TASK_TYPE_PAUSE, 0, 0, floor_number,
        random_uniform_s32(&population->random, WANDER_PAUSE_STEPS_MIN, WANDER_PAUSE_STEPS_MAX)
    );
}

const RuleRecord RULE_TABLE[RULE_COUNT] =
{
    // name                 plan
    { "Gather Home",        rule_plan_gather_home },
    { "Scavenge Resources", scavenge_plan }
};

// ----------------------------------------------------------------------------
// Function: rule_get_judge_nation
// Purpose:  Finds the nation a judge rules: its own.
// Params:   population - population database
// Returns:  The nation of the judge.
// Reads:    population.judge_id, actor.nation_type
// Writes:   nothing
// ----------------------------------------------------------------------------
static NationType
rule_get_judge_nation(const Population* population)
{
    const s32 row = actor_table_find_row(&population->actor, population->judge_id);

    assert(row != TABLE_ROW_NONE);

    return population->actor.nation_type[row];
}

// Documented in src/app/rule.h.
void
rule_set_nation_rule(World* world, Population* population, const NationType nation, const RuleType rule)
{
    s32 row;

    if (population->nation_rule[nation] == (u8)rule)
    {
        return;
    }

    population->nation_rule[nation] = (u8)rule;

    for (row = 0; row < population->tasks.row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(&population->actor, population->tasks.actor_id[row]);

        if (population->actor.nation_type[actor_row] == nation)
        {
            task_interrupt(world, population, row);
        }
    }
}

// Documented in src/app/rule.h.
RuleType
rule_get_judge_rule(const Population* population)
{
    return (RuleType)population->nation_rule[rule_get_judge_nation(population)];
}

// Documented in src/app/rule.h.
void
rule_set_judge_rule(World* world, Population* population, const RuleType rule)
{
    rule_set_nation_rule(world, population, rule_get_judge_nation(population), rule);
}
