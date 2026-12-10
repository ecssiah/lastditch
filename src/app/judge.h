// ============================================================================
// File:    src/app/judge.h
// Layer:   app
// Purpose: The minds of the judges the player does not embody. Each looks at what
//          a judge can see of its nation and gives the same rules, through the same
//          calls, as the player does from the menu. Temperament is what sets them
//          apart.
// ============================================================================

#ifndef APP_JUDGE_H
#define APP_JUDGE_H

#include "app/data/actor.h"
#include "app/data/actor_reference.h"
#include "app/rule.h"
#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Record:  JudgeTemperamentRecord
// Purpose: Row type of JUDGE_TEMPERAMENT_TABLE.
// ----------------------------------------------------------------------------
typedef struct JudgeTemperamentRecord
{
    // Average rest below which the judge calls its agents home.
    f32 rest_below;
    // Average rest the judge waits for before sending them out again.
    f32 rest_until;
    // Average food or water below which the judge calls them home to eat.
    f32 hunger_below;
    // Rations and of water per agent the judge wants in store.
    s32 stock_per_agent;
    // Floor the judge first scavenges down to.
    s32 first_floor;
    // Deepest floor the judge will ever send its agents to.
    s32 deepest_floor;
    // Components per agent a scavenging shift must bring in; a poorer one sends the
    // next shift a floor deeper.
    s32 shift_yield;
    // Fewest simulation steps a rule stands before the judge changes its mind.
    s32 rule_steps_min;
    // Share of the game the judge gives to building while its stores are short, from
    // 0.0 to 1.0.
    f32 develop_share;
    // Agents the judge makes each specialization, out of INITIAL_POPULATION_SIZE.
    s32 specialization_count[SPECIALIZATION_COUNT];
} JudgeTemperamentRecord;

// ----------------------------------------------------------------------------
// Reference: JUDGE_TEMPERAMENT_TABLE
// Purpose:   How each nation's judge rules when the player does not embody it.
// Key:       NationTypeId
// Order:     rows in NationTypeId order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const JudgeTemperamentRecord JUDGE_TEMPERAMENT_TABLE[NATION_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Record:  JudgeNationView
// Purpose: What a judge sees of its nation when it decides.
// ----------------------------------------------------------------------------
typedef struct JudgeNationView
{
    // Number of agents in the nation.
    s32 agent_count;
    // Average of the agents' food, from 0.0 to 1.0.
    f32 food;
    // Average of the agents' water, from 0.0 to 1.0.
    f32 water;
    // Average of the agents' rest, from 0.0 to 1.0.
    f32 energy;
} JudgeNationView;

// ----------------------------------------------------------------------------
// Function: judge_view_nation
// Purpose:  Averages the needs of a nation's agents.
// Params:   population - population database
//           nation     - nation to look at
// Returns:  The view; every need reads 1.0 for a nation with no agents.
// Reads:    population.need, actor.nation_type
// Writes:   nothing
// ----------------------------------------------------------------------------
JudgeNationView judge_view_nation(const struct Population *population,
                                  NationType nation);

// ----------------------------------------------------------------------------
// Function: judge_choose_rule
// Purpose:  Decides what a judge wants its nation to do now: Rest when agents are
//           worn out, Trade when the ship is near, the store is short and there is
//           something to pay with, Rest while they can eat or are not yet rested,
//           and otherwise Develop or Scavenge. A judge whose yard has no room left
//           does not send its agents to scavenge: it builds, or with nothing to
//           build lets them rest.
// Params:   population - population database
//           nation     - nation to decide for
//           view       - what the judge sees of it
// Returns:  The rule the judge wants.
// Reads:    JUDGE_TEMPERAMENT_TABLE, population.nation_rule, the nation's store,
//           piles, yard and ship
// Writes:   nothing
// ----------------------------------------------------------------------------
RuleType judge_choose_rule(const struct Population *population,
                           NationType nation,
                           const JudgeNationView *view);

// ----------------------------------------------------------------------------
// Function: judge_update
// Purpose:  Every judge's turn to think: refreshes what every nation's piles are
//           worth, then has each judge the player does not embody decide. A rule
//           that has not stood long enough is left alone. A scavenging shift that
//           ended poorly moves the next one a floor deeper, within the judge's
//           temperament.
// Params:   world      - the world the agents act in
//           population - population database
//           steps      - simulation steps since the last call
// Returns:  nothing
// Reads:    population.nation_judge_is_ai, JUDGE_TEMPERAMENT_TABLE
// Writes:   population.nation_pile_value, population.judge_rule_steps,
//           population.judge_shift_wealth; see rule_set_nation_rule and
//           rule_set_nation_scavenge_floor
// ----------------------------------------------------------------------------
void judge_update(struct World *world,
                  struct Population *population,
                  s32 steps);

#endif
