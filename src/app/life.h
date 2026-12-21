// ============================================================================
// File:    src/app/life.h
// Layer:   app
// Purpose: The lives of the actors, in calendar years: their ages, the children the
//          tribes' women and men have, children growing up, and old age. Every
//          actor has a birth time; its age is the years since, by the world's clock.
//          A well woman of a tribe, of an age to, with a man of an age to in her
//          tribe, may have a child: how often, on average over her fertile years, is
//          her judge's focus's births_per_woman, so that Stability replaces the
//          tribe, Devotion slowly grows it and Expansion grows it past what it can
//          keep. A child is born at its tribe's home, small, wearing nothing, and
//          only rests until it grows up at LIFE_ADULT_AGE. Old age takes the tribes'
//          agents from LIFE_OLD_AGE_START on. Judges and traders age but are not yet
//          taken, and raiders have no age and no children. The body of anyone killed
//          lies where it fell for LIFE_BODY_DECAY_SECONDS, three months, and is then
//          gone, with whatever was left on it.
// ============================================================================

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
