#ifndef APP_HEADLESS_H
#define APP_HEADLESS_H

#include <stdio.h>

#include "app/constants.h"
#include "app/nation.h"

#include "core/types.h"

struct World;
struct Population;
struct Action;

#define HEADLESS_DEFAULT_DAYS (6 * CALENDAR_DAYS_PER_MONTH)
#define HEADLESS_DEFAULT_REPORT_DAYS CALENDAR_DAYS_PER_WEEK

typedef struct HeadlessOptions
{
    s32 days;
    s32 report_days;
    s32 player_nation;
    s32 raiders_are_enabled;
} HeadlessOptions;

typedef struct HeadlessNationTally
{
    s32 agent_count;
    s32 child_count;
    s32 born_count;
    s32 killed_count;
    s32 old_age_count;
    s32 made_count;
    s32 joined_count;
} HeadlessNationTally;

typedef struct HeadlessReport
{
    HeadlessNationTally nation[NATION_TYPE_COUNT];
    s32 raider_count;
    s32 raider_killed_count;
    u64 step_count;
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
