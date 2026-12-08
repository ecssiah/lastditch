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
    RULE_GATHER_HOME,               // Stay close to home.
    RULE_SCAVENGE,                  // Search the map for resources and bring them home.
    // For testing: search the roof for items until the inventory is full.
    RULE_COLLECT_ITEMS,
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
