#ifndef CORE_RANDOM_H
#define CORE_RANDOM_H

#include "core/types.h"

#define RANDOM_STATE_COUNT 624

typedef struct Random
{
    u32 state_array[RANDOM_STATE_COUNT];
    s32 state_index;
} Random;

void random_seed(Random *random,
                 u32 seed);

u32 random_next_u32(Random *random);

s32 random_uniform_s32(Random *random,
                       s32 min,
                       s32 max);

f32 random_uniform_f32(Random *random,
                       f32 min,
                       f32 max);

#endif
