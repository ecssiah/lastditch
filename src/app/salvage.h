#ifndef APP_SALVAGE_H
#define APP_SALVAGE_H

#include "app/task.h"

#include "core/types.h"

struct Agent;
struct World;
struct Population;

s32 salvage_get_value(const struct Agent *agent);

void salvage_pay(struct Agent *agent,
                 s32 cost);

int salvage_station_is_taken(const struct Population *population,
                             const struct Agent *agent);

int salvage_append_tasks(const struct World *world,
                         struct Agent *agent);

void salvage_plan(struct World *world,
                  struct Population *population,
                  struct Agent *agent);

TaskStatus salvage_update(struct World *world,
                          struct Population *population,
                          struct Agent *agent);

#endif
