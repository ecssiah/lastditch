// ============================================================================
// File:    src/app/rule.h
// Layer:   app
// Purpose: The ruling system. Every nation is under one rule at a time, which
//          decides what its agents do when they have no route. A judge rules
//          only its own nation.
// ============================================================================

#ifndef APP_RULE_H
#define APP_RULE_H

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
    RULE_GATHER_HOME,               // Drop everything and stay close to home.
    RULE_SCAVENGE,                  // Search the map for resources.
    RULE_COUNT                      // Number of rules.
} RuleType;

// ----------------------------------------------------------------------------
// Type:    RuleBehaviorFunction
// Purpose: What a rule makes one agent do next. Called for an agent with no
//          route.
// ----------------------------------------------------------------------------
typedef void (*RuleBehaviorFunction)(const struct World* world, struct Population* population, s32 actor_id);

// ----------------------------------------------------------------------------
// Record:  RuleRecord
// Purpose: Row type of RULE_TABLE.
// ----------------------------------------------------------------------------
typedef struct RuleRecord
{
    const char* name;               // Name shown to the player.
    RuleBehaviorFunction on_given;  // What each agent does the moment the rule is given.
    RuleBehaviorFunction behavior;  // What an agent with no route does when its decision comes up.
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
// Function: rule_get_judge_rule
// Purpose:  Reads the rule of the judge's nation.
// Params:   population - population database
// Returns:  The rule the judge's nation is under.
// Reads:    population.judge_id, actor.nation_type, population.nation_rule
// Writes:   nothing
// ----------------------------------------------------------------------------
RuleType rule_get_judge_rule(const struct Population* population);

// ----------------------------------------------------------------------------
// Function: rule_set_judge_rule
// Purpose:  Puts the judge's nation under a rule. Other nations are untouched.
//           The rule takes effect on the nation's agents at once; giving the
//           rule the nation is already under does nothing.
// Params:   world      - the world the agents act in
//           population - population database
//           rule       - rule to give
// Returns:  nothing
// Reads:    population.judge_id, actor.nation_type, RULE_TABLE, population.path
// Writes:   population.nation_rule, and whatever the rule's on_given writes
// ----------------------------------------------------------------------------
void rule_set_judge_rule(const struct World* world, struct Population* population, RuleType rule);

// ----------------------------------------------------------------------------
// Function: rule_apply_behavior
// Purpose:  Asks an agent's rule what it should do next.
// Params:   world      - the world the agent acts in
//           population - population database
//           actor_id   - agent with no route
// Returns:  nothing
// Reads:    actor.nation_type, population.nation_rule, RULE_TABLE
// Writes:   whatever the rule's behavior writes
// ----------------------------------------------------------------------------
void rule_apply_behavior(const struct World* world, struct Population* population, s32 actor_id);

#endif
