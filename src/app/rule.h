// ============================================================================
// File:    src/app/rule.h
// Layer:   app
// Purpose: The ruling system. Every nation is under one rule at a time. A rule
//          plans the tasks an agent takes up whenever it has none; giving a new
//          rule interrupts the tasks agents have. A judge rules only its own
//          nation.
// ============================================================================

#ifndef APP_RULE_H
#define APP_RULE_H

#include "app/data/actor.h"
#include "app/data/actor_reference.h"

#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Enum:    RuleType
// Purpose: Key of RULE_TABLE and domain of Population.nation_rule. Zero, the
//          first rule, is the rule of a nation nobody has ruled yet.
// ----------------------------------------------------------------------------
typedef enum RuleType
{
    // Wander the temple, recover and consume rations from the storage block.
    RULE_REST,
    // Search the tower down to the nation's lowest floor and bring server blocks home.
    RULE_SCAVENGE,
    // Economic agents carry server blocks to the trader and bring back food and water.
    // The others rest.
    RULE_TRADE,
    // Raise a plating station, recover plating from server blocks and put up buildings
    // near the temple. With nothing left to build, agents rest.
    RULE_DEVELOP,
    RULE_COUNT                      // Number of rules.
} RuleType;

// ----------------------------------------------------------------------------
// Type:    RulePlanFunction
// Purpose: Gives an agent with no tasks the next ones its rule asks of it.
// ----------------------------------------------------------------------------
typedef void (*RulePlanFunction)(struct World *world,
                                 struct Population *population,
                                 s32 row,
                                 s32 actor_row);

// ----------------------------------------------------------------------------
// Record:  RuleRecord
// Purpose: Row type of RULE_TABLE.
// ----------------------------------------------------------------------------
typedef struct RuleRecord
{
    const char *name;               // Name shown to the player.
    RulePlanFunction plan;          // The tasks an agent with none takes up under the rule.
    // Change in an agent's rest per simulation step under the rule.
    f32 energy_per_step;
} RuleRecord;

// ----------------------------------------------------------------------------
// Reference: RULE_TABLE
// Purpose:   What each rule means. Adding a rule is adding a row.
// Key:       RuleType
// Order:     rows in RuleType order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const RuleRecord RULE_TABLE[RULE_COUNT];

// ----------------------------------------------------------------------------
// Function: rule_set_nation_rule
// Purpose:  Puts a nation under a rule and interrupts the tasks of its agents.
//           Giving the rule the nation is already under does nothing.
// Params:   world      - the world the agents act in
//           population - population database
//           nation     - nation to rule
//           rule       - rule to give
// Returns:  nothing
// Reads:    population.tasks, actor.nation_type
// Writes:   population.nation_rule; see task_interrupt
// ----------------------------------------------------------------------------
void rule_set_nation_rule(struct World *world,
                          struct Population *population,
                          NationType nation,
                          RuleType rule);

// ----------------------------------------------------------------------------
// Function: rule_set_nation_scavenge_floor
// Purpose:  Sets the parameter of the Scavenge rule: the lowest floor a nation's
//           agents go to. Agents on their way to or working below a raised limit
//           are interrupted; those on their way home with a block carry on.
// Params:   world        - the world the agents act in
//           population   - population database
//           nation       - nation to rule
//           floor_number - the floor, held between 0 and the floor below the roof
// Returns:  nothing
// Reads:    population.tasks, actor.position, actor.nation_type
// Writes:   population.nation_scavenge_floor; see task_interrupt
// ----------------------------------------------------------------------------
void rule_set_nation_scavenge_floor(struct World *world,
                                    struct Population *population,
                                    NationType nation,
                                    s32 floor_number);

// ----------------------------------------------------------------------------
// Function: rule_count_specialization
// Purpose:  Counts a nation's agents with a specialization.
// Params:   population     - population database
//           nation         - nation to count
//           specialization - specialization to count, or SPECIALIZATION_NONE
// Returns:  The number of agents.
// Reads:    population.tasks, actor.nation_type, actor.specialization
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 rule_count_specialization(const struct Population *population,
                              NationType nation,
                              SpecializationType specialization);

// ----------------------------------------------------------------------------
// Function: rule_add_specialization
// Purpose:  Gives one of a nation's unassigned agents a specialization. An agent
//           changing calling under the Trade rule takes up its new part at once, and
//           one leaving the trader's line gives up its place.
// Params:   world          - the world the agents act in
//           population     - population database
//           nation         - nation to rule
//           specialization - specialization to give
// Returns:  false, changing nothing, when no agent is unassigned.
// Reads:    population.tasks, actor.nation_type, actor.specialization
// Writes:   actor.specialization and the agent's hat; see task_interrupt
// ----------------------------------------------------------------------------
int rule_add_specialization(struct World *world,
                            struct Population *population,
                            NationType nation,
                            SpecializationType specialization);

// ----------------------------------------------------------------------------
// Function: rule_remove_specialization
// Purpose:  Takes a specialization from one of a nation's agents, leaving it
//           unassigned, with the same effect on an agent under Trade as above.
// Params:   world          - the world the agents act in
//           population     - population database
//           nation         - nation to rule
//           specialization - specialization to take
// Returns:  false, changing nothing, when no agent has it.
// Reads:    population.tasks, actor.nation_type, actor.specialization
// Writes:   actor.specialization and the agent's hat; see task_interrupt
// ----------------------------------------------------------------------------
int rule_remove_specialization(struct World *world,
                               struct Population *population,
                               NationType nation,
                               SpecializationType specialization);

// ----------------------------------------------------------------------------
// Function: rule_get_judge_nation
// Purpose:  Finds the nation the player's judge rules: its own.
// Params:   population - population database
// Returns:  The nation of the judge.
// Reads:    population.judge_id, actor.nation_type
// Writes:   nothing
// ----------------------------------------------------------------------------
NationType rule_get_judge_nation(const struct Population *population);

// ----------------------------------------------------------------------------
// Function: rule_get_judge_rule
// Purpose:  Reads the rule of the judge's nation.
// Params:   population - population database
// Returns:  The rule the judge's nation is under.
// Reads:    population.judge_id, actor.nation_type, population.nation_rule
// Writes:   nothing
// ----------------------------------------------------------------------------
RuleType rule_get_judge_rule(const struct Population *population);

// ----------------------------------------------------------------------------
// Function: rule_set_judge_rule
// Purpose:  Puts the judge's nation under a rule. Other nations are untouched.
// Params:   world      - the world the agents act in
//           population - population database
//           rule       - rule to give
// Returns:  nothing
// Reads:    population.judge_id, actor.nation_type
// Writes:   see rule_set_nation_rule
// ----------------------------------------------------------------------------
void rule_set_judge_rule(struct World *world,
                         struct Population *population,
                         RuleType rule);

#endif
