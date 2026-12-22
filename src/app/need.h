#ifndef APP_NEED_H
#define APP_NEED_H

#include "app/task.h"

#include "core/types.h"

f32 need_get_strength(f32 food,
                      f32 water,
                      f32 energy);

struct Agent;
struct World;
struct Population;

void need_update(struct Population *population);

int need_append_consume_tasks(const struct World *world,
                              struct Population *population,
                              struct Agent *agent);

TaskStatus need_update_consume(struct World *world,
                               struct Population *population,
                               struct Agent *agent);

#endif
