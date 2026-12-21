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

#include "app/agent.h"
#include "app/nation.h"
#include "core/types.h"

struct World;
struct Population;

// Row type of JUDGE_TEMPERAMENT_TABLE.
typedef struct JudgeTemperamentRecord
{
    // Lowest floor the judge's agents scavenge down to.
    s32 first_floor;
    // FocusType the judge starts with; its nation's split of callings starts as the
    // focus aims for.
    u8 first_focus;
} JudgeTemperamentRecord;

extern const JudgeTemperamentRecord JUDGE_TEMPERAMENT_TABLE[NATION_TYPE_COUNT];

void judge_update(struct World *world,
                  struct Population *population,
                  s32 steps);

#endif
