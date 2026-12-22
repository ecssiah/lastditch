#include "app/judge.h"

#include <assert.h>
#include <string.h>

#include "app/constants.h"
#include "app/population.h"
#include "app/scavenge.h"
#include "app/survival.h"
#include "app/trade.h"
#include "app/world.h"

const s32 JUDGE_FIRST_SCAVENGE_FLOOR[NATION_TYPE_COUNT] = { 13, 8, 10, 10 };

NationType
judge_get_nation(const Population *population)
{
    const Agent *judge = agent_list_find(&population->agents, population->judge_id);

    assert(judge != NULL);

    return judge->nation_type;
}

static void
judge_move_measures(Population *population,
                    const NationType nation,
                    const f32 minutes,
                    const s32 grown,
                    const s32 worshippers,
                    const f32 wellbeing)
{
    const f32 worship_share = grown > 0 ? (f32)worshippers / (f32)grown : 0.0f;
    const f32 devotion = population->nation_devotion[nation];

    const f32 devotion_change = (
        DEVOTION_PER_WORSHIP * worship_share -
        DEVOTION_DECAY_RATE * devotion
    );
    const f32 settled =
        0.5f +
        STABILITY_WELLBEING_WEIGHT * (wellbeing - 0.5f) +
        STABILITY_DEVOTION_WEIGHT * (devotion - 0.5f);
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

void
judge_update(World *world,
             Population *population,
             const s32 steps)
{
    s32 grown[NATION_TYPE_COUNT] = { 0 };
    s32 worshippers[NATION_TYPE_COUNT] = { 0 };
    s32 needy[NATION_TYPE_COUNT] = { 0 };
    f32 wellbeing[NATION_TYPE_COUNT] = { 0.0f };

    memset(population->nation_agent_count, 0, sizeof(population->nation_agent_count));
    memset(population->nation_held_value, 0, sizeof(population->nation_held_value));

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        if (
            agent->role != AGENT_ROLE_MEMBER ||
            agent->condition != AGENT_CONDITION_ALIVE
        )
        {
            continue;
        }

        const NationType nation = agent->nation_type;

        ++population->nation_agent_count[nation];
        grown[nation] += !agent->is_child;
        population->nation_held_value[nation] += block_get_value(agent->held_block);
        worshippers[nation] += agent->activity == (u8)ACTIVITY_WORSHIP;

        if (agent_has_needs(agent))
        {
            ++needy[nation];
            wellbeing[nation] += f32_min(agent->food, f32_min(agent->water, agent->energy));
        }
    }

    const f32 minutes = (f32)steps / (f32)(60 * SIMULATION_STEPS_PER_SECOND);

    for (s32 index = 0; index < NATION_TYPE_COUNT; ++index)
    {
        const NationType nation = (NationType)index;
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
            grown[nation],
            worshippers[nation],
            needy[nation] > 0 ? wellbeing[nation] / (f32)needy[nation] : 0.0f
        );
    }
}
