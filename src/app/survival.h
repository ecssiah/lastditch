#ifndef APP_SURVIVAL_H
#define APP_SURVIVAL_H

#include "app/agent.h"
#include "core/types.h"

struct Agent;
struct World;
struct Population;

typedef struct ActivityRecord
{
    const char *name;
    f32 energy_per_step;
} ActivityRecord;

extern const ActivityRecord ACTIVITY_RECORD[ACTIVITY_COUNT];

ActivityType survival_choose_activity(const struct Population *population,
                                      const struct Agent *agent);

void survival_plan(struct World *world,
                   struct Population *population,
                   struct Agent *agent);

#endif
