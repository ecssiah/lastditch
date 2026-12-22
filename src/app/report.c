#include "app/report.h"

#include <stdarg.h>

#include <SDL3/SDL_stdinc.h>

#include "app/block.h"
#include "app/home.h"
#include "app/family_tree.h"
#include "app/need.h"
#include "app/salvage.h"
#include "app/survival.h"

static const char *const REPORT_ROLE_NAME[AGENT_ROLE_COUNT] =
{
    "none",
    "judge",
    "agent",
    "raider",
    "trader"
};

static void
report_add(Report *report,
           const s32 column,
           const char *format,
           ...)
{
    if (report->line_count[column] >= REPORT_LINE_CAPACITY)
    {
        return;
    }

    va_list arguments;

    va_start(arguments, format);
    SDL_vsnprintf(
        report->line[column][report->line_count[column]],
        REPORT_TEXT_CAPACITY,
        format,
        arguments);
    va_end(arguments);

    ++report->line_count[column];
}

static void
report_add_item(Report *report,
                const char *place,
                const Item *item)
{
    report_add(
        report,
        1,
        "%s: %s x%d, amount %.2f, quality %.2f",
        place,
        item->name,
        (int)item->quantity,
        (double)item->amount,
        (double)item->quality);
}

static void
report_fill_state(Report *report,
                  const Population *population,
                  const Agent *agent)
{
    report_add(
        report,
        0,
        "Id %d, %s, %s, %s %s",
        (int)agent->id,
        REPORT_ROLE_NAME[agent->role],
        agent->nation_type < NATION_TYPE_COUNT ? NATION_TYPE_NAME[agent->nation_type] : "none",
        agent->gender == (u8)GENDER_FEMALE ? "female" : "male",
        agent->is_child ? "child" : "adult");
    report_add(
        report,
        0,
        "Class %s, %s",
        agent->class_type < CLASS_COUNT ? CLASS_NAME[agent->class_type] : "none",
        agent->condition == AGENT_CONDITION_ALIVE ? "alive" : "dead");
    report_add(report, 0, "Activity %s", ACTIVITY_RECORD[agent->activity].name);
    report_add(
        report,
        0,
        "Food %.2f, water %.2f, rest %.2f",
        (double)agent->food,
        (double)agent->water,
        (double)agent->energy);
    report_add(
        report,
        0,
        "Strength %.2f, technical %d, level %d",
        (double)agent->strength,
        (int)agent->technical_ability,
        (int)agent->level);
    report_add(
        report,
        0,
        "Position %.1f %.1f %.1f, yaw %.0f",
        (double)agent->position.x,
        (double)agent->position.y,
        (double)agent->position.z,
        (double)agent->movement_yaw);
    report_add(
        report,
        0,
        "Speed %.2f, %s%s",
        (double)vec3_length(agent->velocity),
        agent->is_grounded ? "grounded" : "airborne",
        agent->stays_put ? ", stays put" : "");
    report_add(
        report,
        0,
        "Path status %d to %d %d, floor %d",
        (int)agent->path.status,
        (int)agent->path.goal_x,
        (int)agent->path.goal_y,
        (int)agent->path.goal_floor);
    report_add(
        report,
        0,
        "Children in care %d",
        (int)need_count_children(population, agent));
    report_add(
        report,
        0,
        "Target %d, fire wait %d, home floor %d, stay %d",
        (int)agent->target_id,
        (int)agent->fire_cooldown,
        (int)agent->home_floor,
        (int)agent->stay_steps);
}

static void
report_fill_possessions(Report *report,
                        const Population *population,
                        const Agent *agent)
{
    report_add(
        report,
        1,
        "Money %d, components worth %d",
        (int)agent->currency,
        (int)salvage_get_value(agent));

    char components[REPORT_TEXT_CAPACITY] = "Components 1-8:";

    for (s32 type = 0; type < COMPONENT_TYPE_COUNT; ++type)
    {
        const size_t length = SDL_strlen(components);

        SDL_snprintf(
            components + length,
            sizeof(components) - length,
            " %d",
            (int)agent->component[type]);
    }

    report_add(report, 1, "%s", components);
    report_add(
        report,
        1,
        "Holding %s",
        agent->held_block != BLOCK_TYPE_NONE ? BLOCK_TYPE_NAME[agent->held_block] : "nothing");

    if (agent->nation_type < NATION_TYPE_COUNT)
    {
        s32 loaded[PROVISION_COUNT];

        for (s32 provision = 0; provision < PROVISION_COUNT; ++provision)
        {
            loaded[provision] = production_count_coming(
                population,
                agent,
                (ProvisionType)provision);
        }

        report_add(
            report,
            1,
            "In stations: food %d, water %d",
            (int)loaded[PROVISION_FOOD],
            (int)loaded[PROVISION_WATER]);
    }

    for (s32 slot = 0; slot < EQUIPMENT_SLOT_COUNT; ++slot)
    {
        if (agent->is_worn[slot])
        {
            report_add_item(report, EQUIPMENT_SLOT_NAME[slot], &agent->worn[slot]);
        }
    }

    for (s32 index = 0; index < agent->item_count; ++index)
    {
        report_add_item(report, "Carried", &agent->item[index]);
    }

    for (s32 index = 0; index < agent->task_count; ++index)
    {
        const Task *task = &agent->task[index];

        report_add(
            report,
            1,
            "Task %s: %d %d, floor %d, count %d",
            TASK_RECORD[task->type].name,
            (int)task->x,
            (int)task->y,
            (int)task->floor_number,
            (int)task->counter);
    }
}

static void
report_fill_family(Report *report,
                   const Population *population,
                   const Agent *agent)
{
    if (agent->household_id == INDEX_NONE)
    {
        report_add(report, 0, "No home");
    }
    else if (home_get_structure(population, agent) == NULL)
    {
        report_add(report, 0, "Household %d, not yet building", (int)agent->household_id);
    }
    else
    {
        report_add(
            report,
            0,
            "Household %d, home %d, bed %d",
            (int)agent->household_id,
            (int)home_get_structure(population, agent)->id,
            home_get_bed_slot(population, agent));
    }

    if (agent->nation_type == NATION_TYPE_NONE)
    {
        return;
    }

    const FamilyTree *tree = &population->family_tree[agent->nation_type];

    for (s32 relation = KIN_RELATION_PARTNER; relation < KIN_RELATION_COUNT; ++relation)
    {
        char line[REPORT_TEXT_CAPACITY] = "";
        s32 relative_ids[REPORT_RELATIVE_CAPACITY];
        const s32 relative_count = family_tree_find_relatives(
            tree,
            agent->id,
            (KinRelation)relation,
            relative_ids,
            REPORT_RELATIVE_CAPACITY);

        for (s32 index = 0; index < relative_count; ++index)
        {
            const FamilyMember *other = family_tree_find(tree, relative_ids[index]);

            const char *name = nation_get_personal_name(agent->nation_type, other->name);
            const char *surname = nation_get_surname(agent->nation_type, other->surname);
            char entry[REPORT_TEXT_CAPACITY];

            SDL_snprintf(
                entry,
                sizeof(entry),
                "%s %s %s%s",
                KIN_RELATION_NAME[relation][other->gender],
                name != NULL ? name : "?",
                surname != NULL ? surname : "",
                agent_list_find(&population->agents, other->id) == NULL ? " (gone)" : "");

            if (line[0] != '\0' && SDL_strlen(line) + SDL_strlen(entry) > REPORT_WRAP_LENGTH)
            {
                report_add(report, 0, "%s", line);
                line[0] = '\0';
            }

            if (line[0] != '\0')
            {
                SDL_strlcat(line, ", ", sizeof(line));
            }

            SDL_strlcat(line, entry, sizeof(line));
        }

        if (line[0] != '\0')
        {
            report_add(report, 0, "%s", line);
        }
    }
}

void
report_fill(Report *report,
            const Population *population,
            const Agent *agent)
{
    SDL_memset(report, 0, sizeof(*report));

    report_fill_state(report, population, agent);
    report_fill_family(report, population, agent);
    report_fill_possessions(report, population, agent);
}
