// ============================================================================
// File:    src/app/headless.h
// Layer:   app
// Purpose: The headless run: the simulation run on its own, with no window,
//          renderer or assets, as fast as the machine allows, reporting on the
//          tribes as it goes. `lastditch --headless` runs it in place of the game.
//          It is how the game is balanced, and it will be where a player's ruling
//          schematic is played out before the game itself starts.
// ============================================================================

#ifndef APP_HEADLESS_H
#define APP_HEADLESS_H

#include <stdio.h>

#include "app/constants.h"
#include "app/nation.h"

#include "core/types.h"

struct World;
struct Population;
struct Action;

// What a headless run does when its options do not say.
// Days of world time a run lasts: six months.
#define HEADLESS_DEFAULT_DAYS (6 * CALENDAR_DAYS_PER_MONTH)
// Days of world time between two reports: a week.
#define HEADLESS_DEFAULT_REPORT_DAYS CALENDAR_DAYS_PER_WEEK

// How a headless run is set up: how long it runs, how often it reports, and the world it starts
// from.
typedef struct HeadlessOptions
{
    // Days of world time the run lasts.
    s32 days;

    // Days of world time between two reports.
    s32 report_days;

    // NationType of the player's tribe, whose judge then follows the player, or
    // NATION_TYPE_NONE for every judge ruling for itself, as before a tribe is
    // chosen.
    s32 player_nation;

    // Non-zero to let the raiders into the tower.
    s32 raiders_are_enabled;
} HeadlessOptions;

// What one tribe came to, or went through, over a stretch of a run.
typedef struct HeadlessNationTally
{
    // Living agents of the tribe at the end, children among them.
    s32 agent_count;

    // Living children of the tribe at the end.
    s32 child_count;

    // Children born to the tribe.
    s32 born_count;

    // Agents of the tribe killed.
    s32 killed_count;

    // Agents of the tribe taken by old age.
    s32 old_age_count;
} HeadlessNationTally;

// What a headless run came to: each tribe's tally over the whole run, the raiders, and how long it
// took.
typedef struct HeadlessReport
{
    // Tally of each tribe.
    HeadlessNationTally nation[NATION_TYPE_COUNT];

    // Living raiders in the tower at the end.
    s32 raider_count;

    // Raiders killed.
    s32 raider_killed_count;

    // Simulation steps run.
    u64 step_count;

    // Real seconds the run took.
    f64 real_seconds;
} HeadlessReport;

void headless_set_default_options(HeadlessOptions *options);

int headless_is_requested(int argc,
                          char **argv);

int headless_parse_options(HeadlessOptions *options,
                           int argc,
                           char **argv,
                           char *error,
                           size_t error_capacity);

void headless_write_usage(FILE *stream);

void headless_run(const HeadlessOptions *options,
                  struct World *world,
                  struct Population *population,
                  struct Action *action,
                  FILE *stream,
                  HeadlessReport *report);

#endif
