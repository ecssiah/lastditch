#ifndef APP_LIFE_H
#define APP_LIFE_H

#include "core/types.h"

struct Agent;
struct Population;

void life_init_age(struct Population *population,
                   struct Agent *agent,
                   s64 now);

s32 life_get_age(const struct Population *population,
                 const struct Agent *agent,
                 s64 now);

void life_make_child(struct Population *population,
                     struct Agent *agent);

void life_update(struct Population *population,
                 s64 now,
                 s64 seconds);

#endif
