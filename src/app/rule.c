// ============================================================================
// File:    src/app/rule.c
// Layer:   app
// Purpose: Implementation of the ruling system declared in app/rule.h.
// ============================================================================

#include "app/rule.h"

#include <assert.h>

#include "app/navigation.h"
#include "app/population.h"
#include "app/scavenge.h"
#include "app/world.h"

// ----------------------------------------------------------------------------
// Function: rule_behave_gather_home
// Purpose:  Gather Home: sends an agent to a random walkable cell close to its
//           nation's home, or to the home cell itself if none is found. The
//           agent therefore comes home from anywhere, then wanders around it.
// Params:   world      - the world to choose from
//           population - population database
//           actor_id   - agent to route; must have a row in the path table
// Returns:  nothing
// Reads:    actor.nation_type, NATION_DIRECTION, world.cell.block_type
// Writes:   population.random, population.path
// ----------------------------------------------------------------------------
static void
rule_behave_gather_home(const World* world, Population* population, const s32 actor_id)
{
    const s32 actor_row = actor_table_find_row(&population->actor, actor_id);
    const IVec3 home = nation_get_home(population->actor.nation_type[actor_row]);
    const s32 floor_number = world_get_floor(home.z);
    s32 attempt;

    for (attempt = 0; attempt < WANDER_GOAL_ATTEMPTS; ++attempt)
    {
        const s32 x = home.x + random_uniform_s32(&population->random, -NATION_WANDER_RADIUS, NATION_WANDER_RADIUS);
        const s32 y = home.y + random_uniform_s32(&population->random, -NATION_WANDER_RADIUS, NATION_WANDER_RADIUS);

        if (world_is_standable(world, x, y, floor_number))
        {
            navigation_request(population, actor_id, x, y, floor_number);
            return;
        }
    }

    navigation_request(population, actor_id, home.x, home.y, floor_number);
}

// ----------------------------------------------------------------------------
// Function: rule_behave_scavenge
// Purpose:  Scavenge Resources leaves nothing for a decision to do: the
//           scavenge system drives an agent's whole trip on every step.
// Params:   world      - not used
//           population - not used
//           actor_id   - not used
// Returns:  nothing
// Reads:    nothing
// Writes:   nothing
// ----------------------------------------------------------------------------
static void
rule_behave_scavenge(const World* world, Population* population, const s32 actor_id)
{
    (void)world;
    (void)population;
    (void)actor_id;
}

const RuleRecord RULE_TABLE[RULE_COUNT] =
{
    // name                 given                    decision
    { "Gather Home",        rule_behave_gather_home, rule_behave_gather_home },
    { "Scavenge Resources", scavenge_begin,          rule_behave_scavenge }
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
RuleType
rule_get_judge_rule(const Population* population)
{
    return (RuleType)population->nation_rule[rule_get_judge_nation(population)];
}

// Documented in src/app/rule.h.
void
rule_set_judge_rule(const World* world, Population* population, const RuleType rule)
{
    const NationType nation = rule_get_judge_nation(population);
    const PathTable* path = &population->path;
    s32 row;

    if (population->nation_rule[nation] == (u8)rule)
    {
        return;
    }

    population->nation_rule[nation] = (u8)rule;

    for (row = 0; row < path->row_count; ++row)
    {
        const s32 actor_id = path->actor_id[row];
        const s32 actor_row = actor_table_find_row(&population->actor, actor_id);

        if (population->actor.nation_type[actor_row] == nation)
        {
            RULE_TABLE[rule].on_given(world, population, actor_id);
        }
    }
}

// Documented in src/app/rule.h.
void
rule_apply_behavior(const World* world, Population* population, const s32 actor_id)
{
    const s32 actor_row = actor_table_find_row(&population->actor, actor_id);
    const RuleType rule = (RuleType)population->nation_rule[population->actor.nation_type[actor_row]];

    RULE_TABLE[rule].behavior(world, population, actor_id);
}
