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

int need_wants_to_consume(const struct Agent *agent);

int need_append_consume_tasks(struct Agent *agent);

s32 need_count_children(const struct Population *population,
                        const struct Agent *parent);

const struct Agent *need_find_hungry_child(const struct Population *population,
                                           const struct Agent *parent);

void need_plan_feed(struct Population *population,
                    struct Agent *agent);

TaskStatus need_update_feed(struct World *world,
                            struct Population *population,
                            struct Agent *agent);

TaskStatus need_update_consume(struct World *world,
                               struct Population *population,
                               struct Agent *agent);

#endif
