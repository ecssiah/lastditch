#ifndef APP_JUDGE_H
#define APP_JUDGE_H

#include "app/agent.h"
#include "app/nation.h"
#include "core/types.h"

struct World;
struct Population;

extern const s32 JUDGE_FIRST_SCAVENGE_FLOOR[NATION_TYPE_COUNT];

NationType judge_get_nation(const struct Population *population);

void judge_update(struct World *world,
                  struct Population *population,
                  s32 steps);

#endif
