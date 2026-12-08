// ============================================================================
// File:    src/app/rule.c
// Layer:   app
// Purpose: Implementation of the ruling system declared in app/rule.h.
// ============================================================================

#include "app/rule.h"

#include <assert.h>

#include "app/collect.h"
#include "app/population.h"
#include "app/scavenge.h"
#include "app/task.h"
#include "app/world.h"
#include "core/geometry.h"

// ----------------------------------------------------------------------------
// Function: rule_plan_gather_home
// Purpose:  What Gather Home asks of an agent with no tasks: put away the block it
//           holds, or else get home and wander around there, pausing after each
//           leg. An agent away from home walks straight back. One already close by
//           looks ahead for somewhere to walk, as a search does, staying within
//           NATION_WANDER_RADIUS of home.
// Params:   world      - not used
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    actor.held_block, actor.position, actor.nation_type, NATION_DIRECTION
// Writes:   population.tasks, population.random
// ----------------------------------------------------------------------------
static void
rule_plan_gather_home(World *world,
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

    (void)world;

    if (actor->held_block[actor_row] != BLOCK_TYPE_NONE)
    {
        scavenge_append_stash_tasks(population, row, actor_row);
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
// Function: rule_plan_collect_items
// Purpose:  What Collect Items asks of an agent with no tasks: look for another
//           item, with or without a block in its hands. An agent with no room
//           left does what it would do under Gather Home.
// Params:   world      - the world to choose from
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    actor.position, population.inventory; see rule_plan_gather_home
// Writes:   population.tasks, population.random
// ----------------------------------------------------------------------------
static void
rule_plan_collect_items(World *world,
                        Population *population,
                        const s32 row,
                        const s32 actor_row)
{
    const InventoryTable *inventory = &population->inventory;
    const s32 inventory_row = inventory_table_find_row(inventory, population->tasks.actor_id[row]);

    if (inventory->item_count[inventory_row] >= INVENTORY_CAPACITY)
    {
        rule_plan_gather_home(world, population, row, actor_row);
        return;
    }

    collect_plan(population, row, actor_row);
}

const RuleRecord RULE_TABLE[RULE_COUNT] =
{
    // name                 plan
    { "Gather Home",        rule_plan_gather_home },
    { "Scavenge Resources", scavenge_plan },
    { "Collect Items",      rule_plan_collect_items }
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
