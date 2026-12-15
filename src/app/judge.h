// ============================================================================
// File:    src/app/judge.h
// Layer:   app
// Purpose: The judges, and the minds of those the player does not embody. Each
//          starts its nation off by its temperament, with a focus of its own, and
//          looks over it as time passes: it keeps its nation's figures current and
//          moves its stability and devotion with how its people live. One ruling for
//          itself also brings its split of callings round to what its focus aims
//          for, through the same calls as the player makes from the menu.
// ============================================================================

#ifndef APP_JUDGE_H
#define APP_JUDGE_H

#include "app/actor.h"
#include "app/nation.h"
#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Record:  JudgeTemperamentRecord
// Purpose: Row type of JUDGE_TEMPERAMENT_TABLE.
// ----------------------------------------------------------------------------
typedef struct JudgeTemperamentRecord
{
    // Lowest floor the judge's agents scavenge down to.
    s32 first_floor;
    // FocusType the judge starts with; its nation's split of callings starts as the
    // focus aims for.
    u8 first_focus;
} JudgeTemperamentRecord;

// ----------------------------------------------------------------------------
// Reference: JUDGE_TEMPERAMENT_TABLE
// Purpose:   How each nation's judge starts its nation off when the player does
//            not embody it.
// Key:       NationTypeId
// Order:     rows in NationTypeId order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const JudgeTemperamentRecord JUDGE_TEMPERAMENT_TABLE[NATION_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Function: judge_update
// Purpose:  Every judge's turn to look over its nation: refreshes what each
//           nation's piles and the blocks its agents hold are worth, whether its yard
//           has room, how many of its agents live and worship, and how long it waits
//           before it looks for somewhere new to build; agents decide what to do from
//           these (app/survival.h). Then it moves each nation's devotion with the share
//           of its agents at worship, a slow decay and its focus, and its stability with
//           its agents' wellbeing, its devotion and its focus. A judge ruling by itself
//           then takes a step toward the split of callings its focus aims for.
// Params:   world      - the world the agents act in
//           population - population database
//           steps      - simulation steps since the last call
// Returns:  nothing
// Reads:    world, actor.actor_type, actor.nation_type, actor.condition,
//           actor.held_block, actor.activity, population.need,
//           population.nation_focus, FOCUS_TABLE, population.nation_judge_is_ai
// Writes:   population.nation_pile_value, population.nation_held_value,
//           population.nation_yard_is_full, population.nation_agent_count,
//           population.nation_construction_wait, population.nation_stability,
//           population.nation_devotion; see rule_follow_focus
// ----------------------------------------------------------------------------
void judge_update(struct World *world,
                  struct Population *population,
                  s32 steps);

#endif
