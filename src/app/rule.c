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

// ----------------------------------------------------------------------------
// Function: rule_change_specialization
// Purpose:  Moves one agent of a nation from one specialization to another: the last
//           one by key that has it, so that the first agents keep their callings. One
//           dealing with the trader gives up its place and decides again.
// Params:   world      - the world the agents act in
//           population - population database
//           nation     - nation to rule
//           from       - specialization to take, or SPECIALIZATION_NONE
//           to         - specialization to give, or SPECIALIZATION_NONE
// Returns:  false, changing nothing, when no agent has the one to take.
// Reads:    population.tasks, actor.nation_type, actor.specialization,
//           actor.activity
// Writes:   actor.specialization and the agent's hat (population_set_specialization);
//           see task_interrupt
// ----------------------------------------------------------------------------
static int
rule_change_specialization(World *world,
                           Population *population,
                           const NationType nation,
                           const SpecializationType from,
                           const SpecializationType to)
{
    ActorTable *actor = &population->actor;

    for (s32 row = population->tasks.row_count - 1; row >= 0; --row)
    {
        const s32 actor_row = actor_table_find_row(actor, population->tasks.actor_id[row]);

        // Only the living change their calling.
        if (
            actor->nation_type[actor_row] == nation &&
            actor->specialization[actor_row] == (u8)from &&
            actor->condition[actor_row] == ACTOR_CONDITION_ALIVE &&
            !actor->is_child[actor_row]
        )
        {
            population_set_specialization(population, actor_row, to);

            if (actor->activity[actor_row] == (u8)ACTIVITY_TRADE)
            {
                task_interrupt(world, population, row);
            }

            return true;
        }
    }

    return false;
}

// Documented in src/app/rule.h.
s32
rule_count_specialization(const Population *population,
                          const NationType nation,
                          const SpecializationType specialization)
{
    const ActorTable *actor = &population->actor;
    s32 count = 0;

    for (s32 row = 0; row < population->tasks.row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, population->tasks.actor_id[row]);

        // Children have no calling, and are not counted among the unassigned.
        count += (
            actor->nation_type[actor_row] == nation &&
            actor->specialization[actor_row] == (u8)specialization &&
            !actor->is_child[actor_row]
        );
    }

    return count;
}

// Documented in src/app/rule.h.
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

// Documented in src/app/rule.h.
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

// Documented in src/app/rule.h.
NationType
rule_get_judge_nation(const Population *population)
{
    const s32 row = actor_table_find_row(&population->actor, population->judge_id);

    assert(row != TABLE_ROW_NONE);

    return population->actor.nation_type[row];
}

// Documented in src/app/rule.h.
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

// Documented in src/app/rule.h.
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
