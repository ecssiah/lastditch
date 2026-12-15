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

struct Population;

// ----------------------------------------------------------------------------
// Function: life_init_age
// Purpose:  Gives an actor born before the game its age at the start: a whole number
//           of years in its type's range and a time within the year, drawn from a
//           stream of its own seeded with LIFE_SEED and its key, so that it shifts no
//           other draw. Agents are in their twenties, judges in their early forties
//           and traders between LIFE_TRADER_AGE_MIN and LIFE_TRADER_AGE_MAX. Raiders,
//           who come and go, are given no age.
// Params:   population - population database
//           row        - row of the actor in the actor table
//           now        - world time, in seconds since the world began
// Returns:  nothing
// Reads:    actor.actor_id, actor.actor_type
// Writes:   actor.birth_seconds, actor.last_birth_seconds
// ----------------------------------------------------------------------------
void life_init_age(struct Population *population,
                   s32 row,
                   s64 now);

// ----------------------------------------------------------------------------
// Function: life_get_age
// Purpose:  Tells an actor's age in whole years.
// Params:   population - population database
//           row        - row of the actor in the actor table
//           now        - world time, in seconds since the world began
// Returns:  Its age, rounded down.
// Reads:    actor.birth_seconds
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 life_get_age(const struct Population *population,
                 s32 row,
                 s64 now);

// ----------------------------------------------------------------------------
// Function: life_make_child
// Purpose:  Makes an actor a child: smaller, its collider shrunk to the child's body
//           with its feet where they were, and wearing nothing.
// Params:   population - population database
//           row        - row of the actor in the actor table
// Returns:  nothing
// Reads:    actor.collider_radius
// Writes:   actor.is_child, actor.collider_radius, actor.position, population.equipment
// ----------------------------------------------------------------------------
void life_make_child(struct Population *population,
                     s32 row);

// ----------------------------------------------------------------------------
// Function: life_update
// Purpose:  Runs the actors' lives over the world time since the last look. Children
//           of LIFE_ADULT_AGE grow up: their collider grows to an agent's, their feet
//           where they were, and they put on the personal shield. Old age may take a
//           tribe's agent of LIFE_OLD_AGE_START or more, its chance in a year rising
//           with the square of its years past it to certainty at LIFE_OLD_AGE_END;
//           it is gone, as one buried. A tribe's woman of LIFE_FERTILE_AGE_MIN to
//           LIFE_MOTHER_AGE_MAX who is well, whose last child was at least
//           LIFE_BIRTH_SPACING_YEARS ago, and who has a man of LIFE_FERTILE_AGE_MIN
//           to LIFE_FATHER_AGE_MAX in her tribe, may have a child by him, as often as
//           her focus's births_per_woman over her fertile years, while there is room
//           for another actor. The player hears of each birth and death in its own
//           tribe. Last, every body that has lain LIFE_BODY_DECAY_SECONDS since its
//           death has decayed, and is gone with what it carried.
// Params:   population - population database
//           now        - world time, in seconds since the world began
//           seconds    - world time since the last look, in seconds
// Returns:  nothing
// Reads:    actor (death_seconds among the rest), population.need,
//           population.nation_focus, FOCUS_TABLE, population.judge_id
// Writes:   actor, population.life_random, population.message, and the rows of each
//           child born and each actor taken or body decayed; see
//           population_spawn_agent and population_remove_actor
// ----------------------------------------------------------------------------
void life_update(struct Population *population,
                 s64 now,
                 s64 seconds);

#endif
