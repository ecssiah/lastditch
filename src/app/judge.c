// ============================================================================
// File:    src/app/judge.c
// Layer:   app
// Purpose: Implementation of the judges declared in app/judge.h.
// ============================================================================

#include "app/judge.h"

#include <string.h>

#include "app/constants.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/survival.h"
#include "app/trade.h"
#include "app/world.h"

const JudgeTemperamentRecord JUDGE_TEMPERAMENT_TABLE[NATION_TYPE_COUNT] =
{
    // first floor, first focus
    // Bear: cautious, stays near the surface and keeps its people settled.
    { 13, FOCUS_STABILITY },
    // Eagle: bold, goes deep and grows.
    { 8, FOCUS_EXPANSION },
    // Lion: devout.
    { 10, FOCUS_DEVOTION },
    // Wolf: steady.
    { 10, FOCUS_STABILITY }
};

// ----------------------------------------------------------------------------
// Function: judge_move_measures
// Purpose:  Moves a nation's devotion and stability over the minutes a look stands
//           for. Devotion grows with the share of its agents at worship and loses a
//           share of itself, so it settles where the two balance. Stability moves a
//           share of the way toward the stability the nation settles at: one half,
//           raised or lowered by its agents' wellbeing, its devotion and its focus.
// Params:   population  - population database
//           nation      - nation to move
//           minutes     - minutes of game time since the last look
//           worshippers - living agents of the nation at worship
//           wellbeing   - average of each living agent's lowest need, 0.0 to 1.0
// Returns:  nothing
// Reads:    population.nation_focus, FOCUS_TABLE, population.nation_agent_count
// Writes:   population.nation_devotion, population.nation_stability
// ----------------------------------------------------------------------------
static void
judge_move_measures(Population *population,
                    const NationType nation,
                    const f32 minutes,
                    const s32 worshippers,
                    const f32 wellbeing)
{
    const FocusRecord *focus = &FOCUS_TABLE[population->nation_focus[nation]];
    const s32 agents = population->nation_agent_count[nation];
    const f32 worship_share = agents > 0 ? (f32)worshippers / (f32)agents : 0.0f;
    const f32 devotion = population->nation_devotion[nation];

    const f32 devotion_change = (
        DEVOTION_PER_WORSHIP * worship_share -
        DEVOTION_DECAY_RATE * devotion +
        focus->devotion_per_minute
    );
    const f32 settled =
        0.5f +
        STABILITY_WELLBEING_WEIGHT * (wellbeing - 0.5f) +
        STABILITY_DEVOTION_WEIGHT * (devotion - 0.5f) +
        focus->stability_shift;
    const f32 stability_change = STABILITY_RATE * (settled - population->nation_stability[nation]);

    population->nation_devotion[nation] = f32_clamp(
        devotion + devotion_change * minutes,
        0.0f,
        1.0f
    );
    population->nation_stability[nation] = f32_clamp(
        population->nation_stability[nation] + stability_change * minutes,
        0.0f,
        1.0f
    );
}

// Documented in src/app/judge.h.
void
judge_update(World *world,
             Population *population,
             const s32 steps)
{
    const ActorTable *actor = &population->actor;
    const NeedTable *need = &population->need;
    s32 worshippers[NATION_TYPE_COUNT] = { 0 };
    f32 wellbeing[NATION_TYPE_COUNT] = { 0.0f };

    memset(population->nation_agent_count, 0, sizeof(population->nation_agent_count));
    memset(population->nation_held_value, 0, sizeof(population->nation_held_value));

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (
            actor->actor_type[row] != ACTOR_TYPE_AGENT ||
            actor->condition[row] != ACTOR_CONDITION_ALIVE
        )
        {
            continue;
        }

        const NationType nation = actor->nation_type[row];
        const s32 need_row = need_table_find_row(need, actor->actor_id[row]);

        ++population->nation_agent_count[nation];
        population->nation_held_value[nation] += block_get_components(actor->held_block[row]);
        worshippers[nation] += actor->activity[row] == (u8)ACTIVITY_WORSHIP;

        if (need_row != TABLE_ROW_NONE)
        {
            wellbeing[nation] += f32_min(
                need->food[need_row],
                f32_min(need->water[need_row], need->energy[need_row])
            );
        }
    }

    // The minutes of game time this look stands for.
    const f32 minutes = (f32)steps / (f32)(60 * SIMULATION_STEPS_PER_SECOND);

    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        const NationType nation = (NationType)row;
        const s32 agents = population->nation_agent_count[nation];

        population->nation_pile_value[nation] = trade_get_pile_value(world, nation);
        population->nation_yard_is_full[nation] = !scavenge_yard_has_room(
            world,
            nation,
            BLOCK_TYPE_NONE
        );
        population->nation_construction_wait[nation] = s32_max(
            0,
            population->nation_construction_wait[nation] - steps
        );

        judge_move_measures(
            population,
            nation,
            minutes,
            worshippers[nation],
            agents > 0 ? wellbeing[nation] / (f32)agents : 0.0f
        );

        // Every tribe's agents spread themselves across the callings as the focus
        // aims for, the player's too: the focus is the only rule the judge sets.
        rule_follow_focus(world, population, nation);
    }
}
