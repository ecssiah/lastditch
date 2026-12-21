// ============================================================================
// File:    src/core/random.h
// Layer:   core
// Purpose: Deterministic pseudo-random numbers. The generator is the 32-bit
//          Mersenne Twister (MT19937). The distributions are implemented
//          here, with fixed and fully specified algorithms, instead of being
//          taken from a library: every seeded sequence is therefore
//          identical on all platforms and compilers, and matches the
//          sequences the application has always drawn from its seeds (the
//          tests hold recorded values).
// ============================================================================

#ifndef CORE_RANDOM_H
#define CORE_RANDOM_H

#include "core/types.h"

// Size of the generator state, fixed by the MT19937 algorithm.
// Number of 32-bit words of generator state.
#define RANDOM_STATE_COUNT 624

// One independent random number stream. Each subsystem that needs randomness owns its own stream,
// seeded from its own constant, so that drawing numbers in one subsystem never shifts the sequence
// seen by another.
typedef struct Random
{
    // MT19937 state words.
    u32 state_array[RANDOM_STATE_COUNT];
    // Next state word to output; RANDOM_STATE_COUNT forces a refill.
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
