#include "app/admin.h"

#include <stdarg.h>

#include <SDL3/SDL_stdinc.h>

#include "app/constants.h"
#include "app/item.h"
#include "app/life.h"
#include "app/need.h"
#include "app/survival.h"

#define ADMIN_REPEAT_DELAY_SECONDS 0.35
#define ADMIN_REPEAT_INTERVAL_SECONDS 0.05

static const char *const ADMIN_ROLE_NAME[AGENT_ROLE_COUNT] =
{
    "none",
    "judge",
    "agent",
    "raider",
    "trader"
};

static int
admin_is_on_page(const Agent *agent,
                 const s32 page)
{
    if (page == ADMIN_PAGE_RAIDERS)
    {
        return agent->role == AGENT_ROLE_RAIDER;
    }

    return agent->role != AGENT_ROLE_RAIDER && agent->nation_type == (NationType)page;
}

s32
admin_count_page(const Population *population,
                 const s32 page)
{
    s32 count = 0;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        count += admin_is_on_page(&population->agents.agent[index], page);
    }

    return count;
}

const Agent *
admin_find_row(const Population *population,
               const s32 page,
               const s32 row)
{
    s32 count = 0;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        if (admin_is_on_page(agent, page))
        {
            if (count == row)
            {
                return agent;
            }

            ++count;
        }
    }

    return NULL;
}

static void
admin_append(char *text,
             const size_t capacity,
             const char *format,
             ...)
{
    const size_t length = SDL_strlen(text);
    va_list arguments;

    va_start(arguments, format);
    SDL_vsnprintf(text + length, capacity - length, format, arguments);
    va_end(arguments);
}

void
admin_format_row(const Population *population,
                 const Agent *agent,
                 const s64 now,
                 char *text,
                 const size_t capacity)
{
    char name[DIALOG_SPEAKER_CAPACITY];

    population_write_name(population, agent, name, sizeof(name));

    text[0] = '\0';

    admin_append(text, capacity, "%d", (int)agent->id);

    if (name[0] != '\0')
    {
        admin_append(text, capacity, " %s", name);
    }

    if (agent->role == AGENT_ROLE_MEMBER)
    {
        admin_append(
            text,
            capacity,
            ", %d, %s%s",
            (int)life_get_age(population, agent, now),
            agent->is_child ? "child " : "",
            agent->class_type < CLASS_COUNT ? CLASS_NAME[agent->class_type] : "none"
        );
    }
    else
    {
        admin_append(text, capacity, ", %s", ADMIN_ROLE_NAME[agent->role]);
    }

    if (agent->condition != AGENT_CONDITION_ALIVE)
    {
        admin_append(text, capacity, ", dead");

        return;
    }

    if (agent_has_tasks(agent))
    {
        admin_append(text, capacity, ", %s", ACTIVITY_RECORD[agent->activity].name);
    }

    if (agent_has_needs(agent))
    {
        admin_append(
            text,
            capacity,
            ", F%.2f W%.2f R%.2f, $%d",
            (double)agent->food,
            (double)agent->water,
            (double)agent->energy,
            (int)agent->currency
        );
    }
}

void
admin_format_summary(const Population *population,
                     const s32 page,
                     char line[ADMIN_SUMMARY_LINE_COUNT][ADMIN_LINE_CAPACITY])
{
    s32 alive_count = 0;
    s32 dead_count = 0;
    s32 child_count = 0;
    s32 money = 0;
    s32 food = 0;
    s32 water = 0;
    s32 hungry = 0;

    for (s32 index = 0; index < ADMIN_SUMMARY_LINE_COUNT; ++index)
    {
        line[index][0] = '\0';
    }

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        if (!admin_is_on_page(agent, page))
        {
            continue;
        }

        if (agent->condition != AGENT_CONDITION_ALIVE)
        {
            ++dead_count;

            continue;
        }

        ++alive_count;

        if (agent->role == AGENT_ROLE_MEMBER)
        {
            child_count += agent->is_child != 0;
        }

        if (agent_has_needs(agent))
        {
            money += agent->currency;
            food += inventory_count_type(agent, ITEM_TYPE_RATION);
            water += inventory_count_type(agent, ITEM_TYPE_WATER);
            hungry += f32_min(agent->food, agent->water) < NEED_WEAK_BELOW;
        }
    }

    if (page == ADMIN_PAGE_RAIDERS)
    {
        SDL_snprintf(
            line[0],
            ADMIN_LINE_CAPACITY,
            "Raiders: %d alive, %d dead",
            (int)alive_count,
            (int)dead_count
        );

        return;
    }

    const NationType nation = (NationType)page;
    s32 project_count = 0;

    for (s32 index = 0; index < population->structures.count; ++index)
    {
        project_count += population->structures.structure[index].nation_type == nation;
    }

    char nation_name[ADMIN_LINE_CAPACITY];
    s32 household_count = 0;

    SDL_strlcpy(nation_name, NATION_TYPE_NAME[nation], sizeof(nation_name));
    nation_name[0] = (char)SDL_toupper((unsigned char)nation_name[0]);

    for (s32 index = 0; index < population->household_count; ++index)
    {
        household_count += population->household[index].nation_type == (u8)nation;
    }

    SDL_snprintf(
        line[0],
        ADMIN_LINE_CAPACITY,
        "%s: %d alive, %d children, %d dead; warriors %d, prophets %d, craftsmen %d",
        nation_name,
        (int)alive_count,
        (int)child_count,
        (int)dead_count,
        (int)population_count_class(population, nation, CLASS_WARRIOR),
        (int)population_count_class(population, nation, CLASS_PROPHET),
        (int)population_count_class(population, nation, CLASS_CRAFTSMAN)
    );
    SDL_snprintf(
        line[1],
        ADMIN_LINE_CAPACITY,
        "Stability %.2f, devotion %.2f, money %d, rations %d, water %d, hungry %d",
        (double)population->nation_stability[nation],
        (double)population->nation_devotion[nation],
        (int)money,
        (int)food,
        (int)water,
        (int)hungry
    );
    SDL_snprintf(
        line[2],
        ADMIN_LINE_CAPACITY,
        "Stacks %d, projects %d, households %d, immigrants joined %d",
        (int)population->nation_pile_value[nation],
        (int)project_count,
        (int)household_count,
        (int)population->nation_joined_count[nation]
    );
}

static int
admin_is_stepping(Admin *admin,
                  const Platform *platform,
                  const ButtonType button)
{
    if (platform_button_is_pressed(platform, button))
    {
        admin->hold_seconds = ADMIN_REPEAT_DELAY_SECONDS;

        return true;
    }

    if (platform_button_is_down(platform, button))
    {
        admin->hold_seconds -= platform->frame_time;

        if (admin->hold_seconds <= 0.0)
        {
            admin->hold_seconds += ADMIN_REPEAT_INTERVAL_SECONDS;

            return true;
        }
    }

    return false;
}

void
admin_update(Admin *admin,
             const Platform *platform,
             const Population *population,
             const int is_allowed)
{
    static const ButtonType PAGE_BUTTON[ADMIN_PAGE_COUNT] =
    {
        BUTTON_TYPE_1, BUTTON_TYPE_2, BUTTON_TYPE_3, BUTTON_TYPE_4, BUTTON_TYPE_5
    };

    if (!is_allowed)
    {
        admin->is_open = false;
        admin->is_detail = false;

        return;
    }

    if (platform_button_is_pressed(platform, BUTTON_TYPE_I))
    {
        admin->is_open = !admin->is_open;
        admin->is_detail = false;

        return;
    }

    if (!admin->is_open)
    {
        return;
    }

    if (platform_button_is_pressed(platform, BUTTON_TYPE_ESCAPE))
    {
        if (admin->is_detail)
        {
            admin->is_detail = false;
        }
        else
        {
            admin->is_open = false;
        }

        return;
    }

    for (s32 page = 0; page < ADMIN_PAGE_COUNT; ++page)
    {
        if (platform_button_is_pressed(platform, PAGE_BUTTON[page]))
        {
            admin->page = page;
            admin->row = 0;
            admin->top = 0;
        }
    }

    s32 row = admin->row;

    if (admin_is_stepping(admin, platform, BUTTON_TYPE_UP))
    {
        --row;
    }

    if (admin_is_stepping(admin, platform, BUTTON_TYPE_DOWN))
    {
        ++row;
    }

    if (platform_button_is_pressed(platform, BUTTON_TYPE_PAGE_UP))
    {
        row -= ADMIN_VISIBLE_ROWS;
    }

    if (platform_button_is_pressed(platform, BUTTON_TYPE_PAGE_DOWN))
    {
        row += ADMIN_VISIBLE_ROWS;
    }

    row -= (s32)platform->wheel_delta;

    const s32 count = admin_count_page(population, admin->page);

    row = count > 0 ? (row < 0 ? 0 : (row >= count ? count - 1 : row)) : 0;

    if (platform_button_is_pressed(platform, BUTTON_TYPE_RETURN) && count > 0)
    {
        admin->is_detail = !admin->is_detail;
    }

    admin->row = row;

    if (row < admin->top)
    {
        admin->top = row;
    }

    if (row >= admin->top + ADMIN_VISIBLE_ROWS)
    {
        admin->top = row - ADMIN_VISIBLE_ROWS + 1;
    }

    if (admin->top < 0)
    {
        admin->top = 0;
    }
}
