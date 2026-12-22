#ifndef APP_JUDGE_H
#define APP_JUDGE_H

#include "app/agent.h"
#include "app/nation.h"
#include "core/types.h"

struct World;
struct Population;

typedef struct JudgeTemperamentRecord
{
    s32 first_floor;
    u8 first_focus;
} JudgeTemperamentRecord;

extern const JudgeTemperamentRecord JUDGE_TEMPERAMENT_RECORD[NATION_TYPE_COUNT];

void judge_update(struct World *world,
                  struct Population *population,
                  s32 steps);

#endif
