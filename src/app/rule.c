#include "app/rule.h"

#include <assert.h>

#include "app/population.h"
#include "app/task.h"
#include "app/world.h"

#include "core/geometry.h"

const FocusRecord FOCUS_RECORD[FOCUS_COUNT] =
{
    {
        "Expansion", 0.20f, 0.60f, 1, 24, 8, 0.00f, false, -0.20f, -0.005f, 4.0f, { 3, 1, 4 }
    },
    {
        "Devotion", 0.30f, 0.80f, 2, 12, 2, 1.00f, true, -0.10f, 0.000f, 2.8f, { 1, 4, 3 }
    },
    {
        "Stability", 0.35f, 0.90f, 3, 16, 2, 0.50f, false, 0.25f, 0.000f, 2.1f, { 2, 2, 4 }
    }
};

static int
rule_change_specialization(World *world,
                           Population *population,
                           const NationType nation,
                           const SpecializationType from,
                           const SpecializationType to)
{
    for (s32 index = population->agents.count - 1; index >= 0; --index)
    {
        Agent *agent = &population->agents.agent[index];

        if (
            agent_has_tasks(agent) &&
            agent->nation_type == nation &&
            agent->specialization == (u8)from &&
            agent->condition == AGENT_CONDITION_ALIVE &&
            !agent->is_child
        )
        {
            population_set_specialization(population, agent, to);

            if (agent->activity == (u8)ACTIVITY_TRADE)
            {
                task_interrupt(world, population, agent);
            }

            return true;
        }
    }

    return false;
}

s32
rule_count_specialization(const Population *population,
                          const NationType nation,
                          const SpecializationType specialization)
{
    s32 count = 0;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        count += (
            agent_has_tasks(agent) &&
            agent->nation_type == nation &&
            agent->specialization == (u8)specialization &&
            !agent->is_child
        );
    }

    return count;
}

int
rule_add_specialization(World *world,
                        Population *population,
                        const NationType nation,
                        const SpecializationType specialization)
{
    return rule_change_specialization(
        world,
        population,
        nation,
        SPECIALIZATION_NONE,
        specialization
    );
}

int
rule_remove_specialization(World *world,
                           Population *population,
                           const NationType nation,
                           const SpecializationType specialization)
{
    return rule_change_specialization(
        world,
        population,
        nation,
        specialization,
        SPECIALIZATION_NONE
    );
}

NationType
rule_get_judge_nation(const Population *population)
{
    const Agent *judge = agent_list_find(&population->agents, population->judge_id);

    assert(judge != NULL);

    return judge->nation_type;
}

void
rule_set_focus(Population *population,
               const NationType nation,
               const FocusType focus)
{
    if (population->nation_focus[nation] == (u8)focus)
    {
        return;
    }

    population->nation_focus[nation] = (u8)focus;
    population->nation_structure_limit[nation] = FOCUS_RECORD[focus].structure_limit;
    population->nation_stability[nation] = f32_max(
        0.0f,
        population->nation_stability[nation] - FOCUS_CHANGE_SHOCK
    );
}

void
rule_follow_focus(World *world,
                  Population *population,
                  const NationType nation)
{
    const FocusRecord *focus = &FOCUS_RECORD[population->nation_focus[nation]];
    s32 count[SPECIALIZATION_COUNT];
    s32 short_kind = SPECIALIZATION_COUNT;
    s32 surplus_kind = SPECIALIZATION_COUNT;

    for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
    {
        count[kind] = rule_count_specialization(population, nation, (SpecializationType)kind);

        if (short_kind == SPECIALIZATION_COUNT && count[kind] < focus->specialization_count[kind])
        {
            short_kind = kind;
        }

        if (surplus_kind == SPECIALIZATION_COUNT && count[kind] > focus->specialization_count[kind])
        {
            surplus_kind = kind;
        }
    }

    if (
        short_kind < SPECIALIZATION_COUNT &&
        rule_add_specialization(world, population, nation, (SpecializationType)short_kind)
    )
    {
        return;
    }

    if (surplus_kind < SPECIALIZATION_COUNT && short_kind < SPECIALIZATION_COUNT)
    {
        rule_remove_specialization(world, population, nation, (SpecializationType)surplus_kind);
    }
}
