// ============================================================================
// File:    src/app/headless.c
// Layer:   app
// Purpose: Implementation of the headless run declared in app/headless.h.
// ============================================================================

#include "app/headless.h"

#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>

#include "app/action.h"
#include "app/calendar.h"
#include "app/clock.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/world.h"

// ----------------------------------------------------------------------------
// Record:  HeadlessCount
// Purpose: The living of the tower at one moment: each tribe's agents and
//          children, and the raiders.
// ----------------------------------------------------------------------------
typedef struct HeadlessCount
{
    // Living agents of each tribe, children among them.
    s32 agent_count[NATION_TYPE_COUNT];

    // Living children of each tribe.
    s32 child_count[NATION_TYPE_COUNT];

    // Living raiders.
    s32 raider_count;
} HeadlessCount;

// Documented in src/app/headless.h.
void
headless_set_default_options(HeadlessOptions *options)
{
    options->days = HEADLESS_DEFAULT_DAYS;
    options->report_days = HEADLESS_DEFAULT_REPORT_DAYS;
    options->player_nation = NATION_TYPE_NONE;
    options->raiders_are_enabled = true;
}

// Documented in src/app/headless.h.
int
headless_is_requested(const int argc,
                      char **argv)
{
    for (s32 index = 1; index < argc; ++index)
    {
        if (SDL_strcmp(argv[index], "--headless") == 0)
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: headless_read_count
// Purpose:  Reads the whole number that follows an option.
// Params:   argc   - number of arguments
//           argv   - the arguments
//           index  - position of the option; moved on to its number
//           value  - receives the number
// Returns:  true when a number of 1 or more follows.
// Reads:    argv
// Writes:   index, value
// ----------------------------------------------------------------------------
static int
headless_read_count(const int argc,
                    char **argv,
                    s32 *index,
                    s32 *value)
{
    if (*index + 1 >= argc)
    {
        return false;
    }

    char *end = NULL;
    const long number = SDL_strtol(argv[*index + 1], &end, 10);

    if (end == argv[*index + 1] || *end != '\0' || number < 1 || number > 1000000)
    {
        return false;
    }

    *index += 1;
    *value = (s32)number;

    return true;
}

// Documented in src/app/headless.h.
int
headless_parse_options(HeadlessOptions *options,
                       const int argc,
                       char **argv,
                       char *error,
                       const size_t error_capacity)
{
    s32 days = 0;

    headless_set_default_options(options);
    error[0] = '\0';

    for (s32 index = 1; index < argc; ++index)
    {
        const char *argument = argv[index];
        s32 value = 0;

        if (SDL_strcmp(argument, "--headless") == 0)
        {
            continue;
        }

        if (SDL_strcmp(argument, "--no-raiders") == 0)
        {
            options->raiders_are_enabled = false;
            continue;
        }

        if (SDL_strcmp(argument, "--days") == 0 || SDL_strcmp(argument, "--months") == 0 ||
            SDL_strcmp(argument, "--years") == 0 || SDL_strcmp(argument, "--report-days") == 0)
        {
            if (!headless_read_count(argc, argv, &index, &value))
            {
                SDL_snprintf(
                    error,
                    error_capacity,
                    "%s needs a whole number of 1 or more",
                    argument
                );
                return false;
            }

            if (SDL_strcmp(argument, "--days") == 0)
            {
                days += value;
            }
            else if (SDL_strcmp(argument, "--months") == 0)
            {
                days += value * CALENDAR_DAYS_PER_MONTH;
            }
            else if (SDL_strcmp(argument, "--years") == 0)
            {
                days += value * CALENDAR_DAYS_PER_YEAR;
            }
            else
            {
                options->report_days = value;
            }

            continue;
        }

        if (SDL_strcmp(argument, "--nation") == 0)
        {
            const char *name = index + 1 < argc ? argv[index + 1] : "";
            s32 nation = SDL_strcmp(name, "none") == 0 ? NATION_TYPE_NONE : TABLE_ROW_NONE;

            for (s32 row = 0; row < NATION_TYPE_COUNT && nation == TABLE_ROW_NONE; ++row)
            {
                nation = SDL_strcmp(name, NATION_TYPE_NAME[row]) == 0 ? row : TABLE_ROW_NONE;
            }

            if (nation == TABLE_ROW_NONE)
            {
                SDL_snprintf(
                    error,
                    error_capacity,
                    "--nation takes bear, eagle, lion, wolf or none"
                );
                return false;
            }

            options->player_nation = nation;
            ++index;
            continue;
        }

        SDL_snprintf(error, error_capacity, "unknown option %s", argument);
        return false;
    }

    if (days > 0)
    {
        options->days = days;
    }

    return true;
}

// Documented in src/app/headless.h.
void
headless_write_usage(FILE *stream)
{
    fprintf(stream,
            "usage: lastditch --headless [options]\n"
            "  --days N         run N days of world time (with --months and --years, they add up)\n"
            "  --months N       run N months of %d days\n"
            "  --years N        run N years of %d days\n"
            "  --report-days N  report every N days (default %d)\n"
            "  --nation NAME    the player's tribe: bear, eagle, lion, wolf, or none for every\n"
            "                   judge ruling for itself (default none)\n"
            "  --no-raiders     keep the raiders out of the tower\n"
            "With no length given it runs %d days.\n",
            CALENDAR_DAYS_PER_MONTH,
            CALENDAR_DAYS_PER_YEAR,
            HEADLESS_DEFAULT_REPORT_DAYS,
            HEADLESS_DEFAULT_DAYS
    );
}

// ----------------------------------------------------------------------------
// Function: headless_count
// Purpose:  Counts the living of the tower.
// Params:   population - population database
//           count      - receives the counts
// Returns:  nothing
// Reads:    actor.actor_type, actor.nation_type, actor.condition, actor.is_child
// Writes:   count
// ----------------------------------------------------------------------------
static void
headless_count(const Population *population,
               HeadlessCount *count)
{
    const ActorTable *actor = &population->actor;

    SDL_memset(count, 0, sizeof(*count));

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (actor->condition[row] != ACTOR_CONDITION_ALIVE)
        {
            continue;
        }

        if (actor->actor_type[row] == ACTOR_TYPE_RAIDER)
        {
            ++count->raider_count;
        }
        else if (
            actor->actor_type[row] == ACTOR_TYPE_AGENT &&
            actor->nation_type[row] < NATION_TYPE_COUNT
        )
        {
            ++count->agent_count[actor->nation_type[row]];
            count->child_count[actor->nation_type[row]] += actor->is_child[row] != 0;
        }
    }
}

// ----------------------------------------------------------------------------
// Function: headless_tally_step
// Purpose:  Adds what one step brought to the tallies: the agents and raiders
//           killed in it, by their death_seconds, and the children born in it,
//           the agents with a mother and a key past every key there was before.
//           Keys only ever grow, so a birth is found whenever in the step it came.
// Params:   population  - population database
//           since       - world seconds at the end of the step before
//           newest_id   - the highest actor key before the step; moved on to the
//                         highest after it
//           stretch     - the stretch's tally
//           total       - the whole run's tally
// Returns:  nothing
// Reads:    actor.actor_id, actor.actor_type, actor.nation_type,
//           actor.condition, actor.death_seconds, actor.mother_id
// Writes:   newest_id; stretch and total: born_count, killed_count,
//           raider_killed_count
// ----------------------------------------------------------------------------
static void
headless_tally_step(const Population *population,
                    const s64 since,
                    s32 *newest_id,
                    HeadlessReport *stretch,
                    HeadlessReport *total)
{
    const s32 newest_before = *newest_id;

    const ActorTable *actor = &population->actor;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        const int is_agent = (
            actor->actor_type[row] == ACTOR_TYPE_AGENT &&
            actor->nation_type[row] < NATION_TYPE_COUNT
        );

        // Deaths are stamped by the fighting, which runs after the clock in the step.
        if (actor->condition[row] == ACTOR_CONDITION_DEAD && actor->death_seconds[row] > since)
        {
            if (is_agent)
            {
                ++stretch->nation[actor->nation_type[row]].killed_count;
                ++total->nation[actor->nation_type[row]].killed_count;
            }
            else if (actor->actor_type[row] == ACTOR_TYPE_RAIDER)
            {
                ++stretch->raider_killed_count;
                ++total->raider_killed_count;
            }
        }

        if (
            is_agent &&
            actor->mother_id[row] != TABLE_KEY_NONE &&
            actor->actor_id[row] > newest_before
        )
        {
            ++stretch->nation[actor->nation_type[row]].born_count;
            ++total->nation[actor->nation_type[row]].born_count;
        }

        *newest_id = s32_max(*newest_id, actor->actor_id[row]);
    }
}

// ----------------------------------------------------------------------------
// Function: headless_close_stretch
// Purpose:  Finishes a stretch's tally from the living at its start and end: the
//           agents at the end, and those old age took, which are the ones neither
//           killed nor still living.
// Params:   start  - the living at the start of the stretch
//           end    - the living at its end
//           report - the stretch's tally
// Returns:  nothing
// Reads:    start, end, report: born_count, killed_count
// Writes:   report: agent_count, child_count, old_age_count, raider_count
// ----------------------------------------------------------------------------
static void
headless_close_stretch(const HeadlessCount *start,
                       const HeadlessCount *end,
                       HeadlessReport *report)
{
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        HeadlessNationTally *tally = &report->nation[nation];

        tally->agent_count = end->agent_count[nation];
        tally->child_count = end->child_count[nation];
        tally->old_age_count = (
            start->agent_count[nation] +
            tally->born_count -
            tally->killed_count -
            end->agent_count[nation]
        );
    }

    report->raider_count = end->raider_count;
}

// ----------------------------------------------------------------------------
// Function: headless_write_report
// Purpose:  Writes one report: a heading with the date and the day of the run,
//           then a line for each tribe and one for the raiders.
// Params:   stream     - where to write it
//           heading    - what the report covers
//           world      - world database
//           population - population database
//           report     - the tally to write
//           day        - days of the run so far
//           day_count  - days the run lasts
// Returns:  nothing
// Reads:    world.clock, population: nation_focus, nation_stability,
//           nation_devotion, nation_components, structure; FOCUS_TABLE,
//           NATION_TYPE_NAME
// Writes:   stream
// ----------------------------------------------------------------------------
static void
headless_write_report(FILE *stream,
                      const char *heading,
                      const World *world,
                      const Population *population,
                      const HeadlessReport *report,
                      const s32 day,
                      const s32 day_count)
{
    char date[CALENDAR_TEXT_CAPACITY];
    s32 projects[NATION_TYPE_COUNT] = { 0 };

    for (s32 row = 0; row < population->structure.row_count; ++row)
    {
        if (population->structure.nation_type[row] < NATION_TYPE_COUNT)
        {
            ++projects[population->structure.nation_type[row]];
        }
    }

    calendar_format_day(clock_get_date(&world->clock), date, sizeof(date));

    fprintf(stream, "\n%s: %s (day %d of %d)\n", heading, date, (int)day, (int)day_count);
    fprintf(
        stream,
        "  %-6s %-10s %6s %8s %5s %6s %7s %9s %8s %7s %8s\n",
        "Tribe",
        "Focus",
        "Agents",
        "Children",
        "Born",
        "Killed",
        "Old age",
        "Stability",
        "Devotion",
        "Credit",
        "Projects"
    );

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const HeadlessNationTally *tally = &report->nation[nation];

        fprintf(
            stream,
            "  %-6s %-10s %6d %8d %5d %6d %7d %9.2f %8.2f %7d %8d\n",
            NATION_TYPE_NAME[nation],
            FOCUS_TABLE[population->nation_focus[nation]].name,
            (int)tally->agent_count,
            (int)tally->child_count,
            (int)tally->born_count,
            (int)tally->killed_count,
            (int)tally->old_age_count,
            (double)population->nation_stability[nation],
            (double)population->nation_devotion[nation],
            (int)population->nation_components[nation],
            (int)projects[nation]
        );
    }

    fprintf(
        stream,
        "  Raiders: %d in the tower, %d killed\n",
        (int)report->raider_count,
        (int)report->raider_killed_count
    );
    fflush(stream);
}

// Documented in src/app/headless.h.
void
headless_run(const HeadlessOptions *options,
             World *world,
             Population *population,
             Action *action,
             FILE *stream,
             HeadlessReport *report)
{
    const u64 started = SDL_GetPerformanceCounter();
    const u64 step_count = (u64)options->days * (u64)DAY_STEPS;
    const u64 report_steps = (u64)options->report_days * (u64)DAY_STEPS;
    HeadlessReport total;
    HeadlessReport stretch;
    HeadlessCount run_start;
    HeadlessCount stretch_start;
    HeadlessCount now;
    s32 newest_id = 0;

    world_init(world);
    population_init(population);

    if (options->player_nation != NATION_TYPE_NONE)
    {
        population_choose_nation(population, (NationType)options->player_nation);
    }

    population->raiders_are_enabled = options->raiders_are_enabled != 0;
    action_init(action);

    SDL_memset(&total, 0, sizeof(total));
    SDL_memset(&stretch, 0, sizeof(stretch));
    headless_count(population, &run_start);
    stretch_start = run_start;

    for (s32 row = 0; row < population->actor.row_count; ++row)
    {
        newest_id = s32_max(newest_id, population->actor.actor_id[row]);
    }

    if (stream != NULL)
    {
        fprintf(
            stream,
            "Headless run: %d days, the player's tribe %s, raiders %s\n",
            (int)options->days,
            options->player_nation == NATION_TYPE_NONE
            ? "none"
            : NATION_TYPE_NAME[options->player_nation],
            options->raiders_are_enabled ? "in" : "kept out"
        );
    }

    for (u64 step = 1; step <= step_count; ++step)
    {
        const s64 since = (s64)clock_get_world_seconds(&world->clock);

        action_update(action, world, population);

        headless_tally_step(population, since, &newest_id, &stretch, &total);

        if (step % report_steps == 0 && step < step_count)
        {
            headless_count(population, &now);
            headless_close_stretch(&stretch_start, &now, &stretch);

            if (stream != NULL)
            {
                headless_write_report(
                    stream,
                    "Report",
                    world,
                    population,
                    &stretch,
                    (s32)(step / DAY_STEPS),
                    options->days
                );
            }

            SDL_memset(&stretch, 0, sizeof(stretch));
            stretch_start = now;
        }
    }

    headless_count(population, &now);
    headless_close_stretch(&run_start, &now, &total);
    total.step_count = step_count;
    total.real_seconds = (
        (f64)(SDL_GetPerformanceCounter() - started) / (f64)SDL_GetPerformanceFrequency()
    );

    if (stream != NULL)
    {
        headless_write_report(
            stream,
            "Whole run",
            world,
            population,
            &total,
            options->days,
            options->days
        );
        fprintf(
            stream,
            "  Ran %llu steps in %.1f real seconds, %.0fx real time\n",
            (unsigned long long)total.step_count,
            total.real_seconds,
            total.real_seconds > 0.0
            ? (f64)step_count / (f64)SIMULATION_STEPS_PER_SECOND / total.real_seconds
            : 0.0
        );
        fflush(stream);
    }

    if (report != NULL)
    {
        *report = total;
    }
}
