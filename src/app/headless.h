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

// ----------------------------------------------------------------------------
// Constants: headless defaults
// Purpose:   What a headless run does when its options do not say.
// ----------------------------------------------------------------------------
// Days of world time a run lasts: six months.
#define HEADLESS_DEFAULT_DAYS (6 * CALENDAR_DAYS_PER_MONTH)
// Days of world time between two reports: a week.
#define HEADLESS_DEFAULT_REPORT_DAYS CALENDAR_DAYS_PER_WEEK

// ----------------------------------------------------------------------------
// Record:  HeadlessOptions
// Purpose: How a headless run is set up: how long it runs, how often it reports,
//          and the world it starts from.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Record:  HeadlessNationTally
// Purpose: What one tribe came to, or went through, over a stretch of a run.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Record:  HeadlessReport
// Purpose: What a headless run came to: each tribe's tally over the whole run,
//          the raiders, and how long it took.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: headless_set_default_options
// Purpose:  Fills options with the defaults: HEADLESS_DEFAULT_DAYS, reports every
//           HEADLESS_DEFAULT_REPORT_DAYS, every judge ruling for itself, raiders in
//           the tower.
// Params:   options - options to fill
// Returns:  nothing
// Reads:    nothing
// Writes:   options
// ----------------------------------------------------------------------------
void headless_set_default_options(HeadlessOptions *options);

// ----------------------------------------------------------------------------
// Function: headless_is_requested
// Purpose:  Tests whether the command line asks for a headless run.
// Params:   argc - number of arguments, the program's name among them
//           argv - the arguments
// Returns:  true when one of them is --headless.
// Reads:    argv
// Writes:   nothing
// ----------------------------------------------------------------------------
int headless_is_requested(int argc,
                          char **argv);

// ----------------------------------------------------------------------------
// Function: headless_parse_options
// Purpose:  Reads the options of a headless run from the command line, over the
//           defaults: --days N, --months N and --years N add to the length (the
//           default is used only if none is given); --report-days N; --nation
//           bear|eagle|lion|wolf|none; --no-raiders. --headless itself is passed
//           over.
// Params:   options - options to fill
//           argc    - number of arguments, the program's name among them
//           argv    - the arguments
//           error   - receives what was wrong, if anything
//           error_capacity - size of error in bytes
// Returns:  true when every argument was understood and the options make sense.
// Reads:    argv, NATION_TYPE_NAME
// Writes:   options, error
// ----------------------------------------------------------------------------
int headless_parse_options(HeadlessOptions *options,
                           int argc,
                           char **argv,
                           char *error,
                           size_t error_capacity);

// ----------------------------------------------------------------------------
// Function: headless_write_usage
// Purpose:  Writes how to run headless and the options it takes.
// Params:   stream - where to write it
// Returns:  nothing
// Reads:    nothing
// Writes:   stream
// ----------------------------------------------------------------------------
void headless_write_usage(FILE *stream);

// ----------------------------------------------------------------------------
// Function: headless_run
// Purpose:  Sets up a new world and population as a new game does, with the
//           options' player's tribe, and runs the simulation for the options' days,
//           leaving both as they stand at the end, for the caller to look at, play
//           on from or take down with population_quit and world_quit. Every
//           report_days, and at the end, it writes a
//           report to the stream: the date, and for each tribe its focus, living
//           agents and children, births, deaths by fighting and by old age over
//           the stretch, stability, devotion, credit and projects; and the raiders
//           in the tower and killed. The last report covers the whole run, and
//           gives the speed it ran at.
// Params:   options    - how to run
//           world      - storage for the world; must be zero-initialised
//           population - storage for the population; must be zero-initialised
//           action     - storage for the schedule
//           stream     - where to write the reports, or NULL for none
//           report     - receives what the run came to, or NULL
// Returns:  nothing
// Reads:    options, WORK_TABLE, FOCUS_TABLE, NATION_TYPE_NAME
// Writes:   world, population, action, stream, report; see action_update
// ----------------------------------------------------------------------------
void headless_run(const HeadlessOptions *options,
                  struct World *world,
                  struct Population *population,
                  struct Action *action,
                  FILE *stream,
                  HeadlessReport *report);

#endif
