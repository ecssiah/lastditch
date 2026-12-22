#include "app/headless.h"

#include "app/item.h"

#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>

#include "app/action.h"
#include "app/calendar.h"
#include "app/clock.h"
#include "app/population.h"
#include "app/world.h"

typedef struct HeadlessCount
{
    s32 agent_count[NATION_TYPE_COUNT];
    s32 made_count[NATION_TYPE_COUNT];
    s32 joined_count[NATION_TYPE_COUNT];
    s32 child_count[NATION_TYPE_COUNT];
    s32 raider_count;
} HeadlessCount;

void
headless_set_default_options(HeadlessOptions *options)
{
    options->days = HEADLESS_DEFAULT_DAYS;
    options->report_days = HEADLESS_DEFAULT_REPORT_DAYS;
    options->player_nation = NATION_TYPE_NONE;
    options->raiders_are_enabled = true;
}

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
            s32 nation = SDL_strcmp(name, "none") == 0 ? NATION_TYPE_NONE : INDEX_NONE;

            for (s32 i = 0; i < NATION_TYPE_COUNT && nation == INDEX_NONE; ++i)
            {
                nation = SDL_strcmp(name, NATION_TYPE_NAME[i]) == 0 ? i : INDEX_NONE;
            }

            if (nation == INDEX_NONE)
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

static void
headless_count(const Population *population,
               HeadlessCount *count)
{
    SDL_memset(count, 0, sizeof(*count));
    SDL_memcpy(count->made_count, population->nation_made_count, sizeof(count->made_count));
    SDL_memcpy(
        count->joined_count,
        population->nation_joined_count,
        sizeof(count->joined_count));

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        if (agent->condition != AGENT_CONDITION_ALIVE)
        {
            continue;
        }

        if (agent->role == AGENT_ROLE_RAIDER)
        {
            ++count->raider_count;
        }
        else if (
            agent->role == AGENT_ROLE_MEMBER &&
            agent->nation_type < NATION_TYPE_COUNT
        )
        {
            ++count->agent_count[agent->nation_type];
            count->child_count[agent->nation_type] += agent->is_child != 0;
        }
    }
}

static void
headless_tally_step(const Population *population,
                    const s64 since,
                    s32 *newest_id,
                    HeadlessReport *stretch,
                    HeadlessReport *total)
{
    const s32 newest_before = *newest_id;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];
        const int is_agent = (
            agent->role == AGENT_ROLE_MEMBER &&
            agent->nation_type < NATION_TYPE_COUNT
        );

        if (agent->condition == AGENT_CONDITION_DEAD && agent->death_seconds > since)
        {
            if (is_agent)
            {
                ++stretch->nation[agent->nation_type].killed_count;
                ++total->nation[agent->nation_type].killed_count;
            }
            else if (agent->role == AGENT_ROLE_RAIDER)
            {
                ++stretch->raider_killed_count;
                ++total->raider_killed_count;
            }
        }

        if (
            is_agent &&
            family_tree_find(
                &population->family_tree[agent->nation_type],
                agent->id)->mother_id != AGENT_ID_NONE &&
            agent->id > newest_before
        )
        {
            ++stretch->nation[agent->nation_type].born_count;
            ++total->nation[agent->nation_type].born_count;
        }

        *newest_id = s32_max(*newest_id, agent->id);
    }
}

static void
headless_close_stretch(const HeadlessCount *start,
                       const HeadlessCount *end,
                       HeadlessReport *report)
{
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        HeadlessNationTally *tally = &report->nation[nation];

        tally->agent_count = end->agent_count[nation];
        tally->made_count = end->made_count[nation] - start->made_count[nation];
        tally->child_count = end->child_count[nation];
        tally->joined_count = end->joined_count[nation] - start->joined_count[nation];
        tally->old_age_count = (
            start->agent_count[nation] +
            tally->born_count +
            tally->joined_count -
            tally->killed_count -
            end->agent_count[nation]
        );
    }

    report->raider_count = end->raider_count;
}

static int
headless_is_coupled_woman(const Population *population,
                          const Agent *agent)
{
    if (agent->role != AGENT_ROLE_MEMBER || agent->gender != (u8)GENDER_FEMALE)
    {
        return false;
    }

    const FamilyMember *member = family_tree_find(
        &population->family_tree[agent->nation_type],
        agent->id);
    const Agent *partner = member == NULL
        ? NULL
        : agent_list_find(&population->agents, member->partner_id);

    return partner != NULL && partner->condition == AGENT_CONDITION_ALIVE;
}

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

    for (s32 i = 0; i < population->structures.count; ++i)
    {
        const Structure *structure = &population->structures.structure[i];

        if (structure->nation_type < NATION_TYPE_COUNT)
        {
            ++projects[structure->nation_type];
        }
    }

    calendar_format_day(clock_get_date(&world->clock), date, sizeof(date));

    fprintf(stream, "\n%s: %s (day %d of %d)\n", heading, date, (int)day, (int)day_count);
    fprintf(
        stream,
        "  %-6s %9s %6s %8s %5s %6s %6s %7s %7s %9s %8s %6s %5s %6s %5s %7s %7s %8s %5s %5s %4s\n",
        "Tribe",
        "War/Pro/Cra",
        "Agents",
        "Children",
        "Born",
        "Joined",
        "Killed",
        "Old age",
        "Couples",
        "Stability",
        "Devotion",
        "Money",
        "Food",
        "Water",
        "Made",
        "Hungry",
        "Stacks",
        "Projects",
        "Homes",
        "Upper",
        "Beds"
    );

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const HeadlessNationTally *tally = &report->nation[nation];
        char classes[16];
        s32 homes = 0;
        s32 upper = 0;
        s32 beds = 0;
        s32 couples = 0;
        s32 money = 0;
        s32 food = 0;
        s32 water = 0;
        s32 hungry = 0;

        for (s32 index = 0; index < population->agents.count; ++index)
        {
            const Agent *agent = &population->agents.agent[index];

            if (
                agent_has_needs(agent) &&
                agent->nation_type == nation &&
                agent->condition == AGENT_CONDITION_ALIVE
            )
            {
                money += agent->currency;
                food += inventory_count_type(agent, ITEM_TYPE_RATION);
                water += inventory_count_type(agent, ITEM_TYPE_WATER);
                hungry += f32_min(agent->food, agent->water) < NEED_WEAK_BELOW;
                couples += headless_is_coupled_woman(population, agent);
            }
        }

        for (s32 index = 0; index < population->household_count; ++index)
        {
            const Household *household = &population->household[index];
            const Structure *home = structure_list_find(
                &population->structures,
                household->structure_id
            );

            if (household->nation_type != (u8)nation || home == NULL || !home->is_complete)
            {
                continue;
            }

            ++homes;
            upper += home->floor_number > ROOF_FLOOR_NUMBER;

            for (s32 slot = HOME_SLOT_STORAGE + 1; slot <= HOUSEHOLD_SIZE_MAX; ++slot)
            {
                IVec3 cell;

                beds += (
                    home_get_cell(home, slot, &cell) &&
                    world_get_block_type(world, cell.x, cell.y, cell.z) == BLOCK_TYPE_BED
                );
            }
        }

        SDL_snprintf(
            classes,
            sizeof(classes),
            "%d/%d/%d",
            (int)population_count_class(population, (NationType)nation, CLASS_WARRIOR),
            (int)population_count_class(population, (NationType)nation, CLASS_PROPHET),
            (int)population_count_class(population, (NationType)nation, CLASS_CRAFTSMAN)
        );

        fprintf(
            stream,
            "  %-6s %9s %6d %8d %5d %6d %6d %7d %7d %9.2f %8.2f %6d %5d %6d %5d %7d %7d %8d %5d %5d %4d\n",
            NATION_TYPE_NAME[nation],
            classes,
            (int)tally->agent_count,
            (int)tally->child_count,
            (int)tally->born_count,
            (int)tally->joined_count,
            (int)tally->killed_count,
            (int)tally->old_age_count,
            (int)couples,
            (double)population->nation_stability[nation],
            (double)population->nation_devotion[nation],
            (int)money,
            (int)food,
            (int)water,
            (int)tally->made_count,
            (int)hungry,
            (int)population->nation_pile_value[nation],
            (int)projects[nation],
            (int)homes,
            (int)upper,
            (int)beds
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

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        newest_id = s32_max(newest_id, population->agents.agent[index].id);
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
