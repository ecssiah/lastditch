// ============================================================================
// File:    src/app/rule.c
// Layer:   app
// Purpose: Implementation of the ruling system declared in app/rule.h.
// ============================================================================

#include "app/rule.h"

#include <assert.h>

#include "app/population.h"
#include "app/task.h"
#include "app/world.h"

#include "core/geometry.h"

// What each focus means. Adding a focus is adding a row. Rows are in FocusType order.
const FocusRecord FOCUS_TABLE[FOCUS_COUNT] =
{
    // Expansion: hard work on a lean store, a big reserve and building beyond a shelter,
    // and more children than the tribe can keep; devotion and stability wear down.
    {
        "Expansion", 0.20f, 0.60f, 1, 24, 8, 0.00f, false, -0.20f, -0.005f, 4.0f, { 3, 1, 4 }
    },
    // Devotion: worship before anything but survival, and a tribe that slowly grows;
    // reform costs a little stability.
    {
        "Devotion", 0.30f, 0.80f, 2, 12, 2, 1.00f, true, -0.10f, 0.000f, 2.8f, { 1, 4, 3 }
    },
    // Stability: rest well, keep a full store, build only a shelter, keep faith steady,
    // and only as many children as replace the tribe.
    {
        "Stability", 0.35f, 0.90f, 3, 16, 2, 0.50f, false, 0.25f, 0.000f, 2.1f, { 2, 2, 4 }
    }
};

// Moves one agent of a nation from one specialization to another: the last one in the list that
// has it, so that the first agents keep their callings. Either may be SPECIALIZATION_NONE. One
// dealing with the trader gives up its place and decides again. Returns false, changing nothing,
// when no agent has the one to take.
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

        // Only the living change their calling.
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

// Counts a nation's grown agents with a specialization, or with SPECIALIZATION_NONE for those
// without one. Children are counted as none.
s32
rule_count_specialization(const Population *population,
                          const NationType nation,
                          const SpecializationType specialization)
{
    s32 count = 0;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        // Children have no calling, and are not counted among the unassigned.
        count += (
            agent_has_tasks(agent) &&
            agent->nation_type == nation &&
            agent->specialization == (u8)specialization &&
            !agent->is_child
        );
    }

    return count;
}

// Gives one of a nation's unassigned grown agents a specialization, and its hat; a child is never
// given one. An agent dealing with the trader that changes its calling gives up its place in line
// and decides again what to do. Returns false, changing nothing, when no agent is unassigned.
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

// Takes a specialization from one of a nation's agents, leaving it unassigned, with the same effect
// on an agent dealing with the trader as in rule_add_specialization. Returns false, changing
// nothing, when no agent has it.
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

// Finds the nation the player's judge rules, which is its own.
NationType
rule_get_judge_nation(const Population *population)
{
    const Agent *judge = agent_list_find(&population->agents, population->judge_id);

    assert(judge != NULL);

    return judge->nation_type;
}

// Gives a nation a focus and sets the levers that follow from it. A change of focus is a shock: the
// nation loses FOCUS_CHANGE_SHOCK of its stability. Giving the focus the nation already has does
// nothing.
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
    population->nation_structure_limit[nation] = FOCUS_TABLE[focus].structure_limit;
    population->nation_stability[nation] = f32_max(
        0.0f,
        population->nation_stability[nation] - FOCUS_CHANGE_SHOCK
    );
}

// Moves a nation's split of callings one agent toward the split its focus aims for, as its agents
// spread themselves across the callings: one agent of a calling it has too many of becomes
// unassigned, or an unassigned one takes a calling it has too few of.
void
rule_follow_focus(World *world,
                  Population *population,
                  const NationType nation)
{
    const FocusRecord *focus = &FOCUS_TABLE[population->nation_focus[nation]];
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

    // An unassigned agent takes up a calling the focus wants more of; failing that, one
    // of a calling it wants fewer of gives it up, to take up another next time.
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
