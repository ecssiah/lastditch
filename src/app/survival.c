#include "app/survival.h"

#include "app/construction.h"
#include "app/need.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/task.h"
#include "app/trade.h"
#include "app/world.h"

const ActivityRecord ACTIVITY_RECORD[ACTIVITY_COUNT] =
{
    { "Rest",       +1.0f / (f32)NEED_REST_ENERGY_STEPS },
    { "Scavenge",   -1.0f / (f32)NEED_SCAVENGE_ENERGY_STEPS },
    { "Trade",      -1.0f / (f32)NEED_TRADE_ENERGY_STEPS },
    { "Build",      -1.0f / (f32)NEED_BUILD_ENERGY_STEPS },
    { "Worship",    +0.0f }
};

static s32
survival_get_wealth(const Population *population,
                    const NationType nation)
{
    return (
        population->nation_components[nation] +
        population->nation_pile_value[nation] +
        population->nation_held_value[nation]
    );
}

static int
survival_wants_trade(const Population *population,
                     const NationType nation)
{
    const Ship *ship = &population->ship[nation];

    const s32 stock_wanted =
        FOCUS_RECORD[population->nation_focus[nation]].stock_per_agent *
        population->nation_agent_count[nation];

    const int store_is_short =
        population->nation_rations[nation] < stock_wanted ||
        population->nation_water[nation] < stock_wanted;

    if (!store_is_short || ship->steps_left <= 0)
    {
        return false;
    }

    const int ship_has_stock = ship->phase == SHIP_PHASE_AWAY ||
        ship->ration_stock > 0 || ship->water_stock > 0;

    return ship_has_stock &&
        survival_get_wealth(population, nation) >= TRADE_PRICE_WATER &&
        trade_steps_until_open(population, nation) <= SURVIVAL_TRADE_LEAD_STEPS;
}

static int
survival_wants_scavenge(const Population *population,
                        const NationType nation)
{
    const s32 reserve = (
        FOCUS_RECORD[population->nation_focus[nation]].reserve_per_agent *
        population->nation_agent_count[nation]
    );

    return (
        survival_get_wealth(population, nation) < reserve &&
        !population->nation_yard_is_full[nation]
    );
}

ActivityType
survival_choose_activity(const Population *population,
                         const Agent *agent)
{
    const NationType nation = agent->nation_type;

    if (!agent_has_needs(agent) || nation >= NATION_TYPE_COUNT)
    {
        return ACTIVITY_REST;
    }

    const FocusRecord *focus = &FOCUS_RECORD[population->nation_focus[nation]];
    const int in_unrest = population->nation_stability[nation] < STABILITY_UNREST;
    const f32 energy = agent->energy;
    const int is_resting = agent->activity == (u8)ACTIVITY_REST;

    if (agent->is_child)
    {
        return ACTIVITY_REST;
    }

    const f32 rest_until = in_unrest ? 1.0f : focus->rest_until;

    if (energy < focus->rest_below || (is_resting && energy < rest_until))
    {
        return ACTIVITY_REST;
    }

    const int wants_food =
        agent->food < NEED_CONSUME_BELOW && population->nation_rations[nation] > 0;

    const int wants_water =
        agent->water < NEED_CONSUME_BELOW && population->nation_water[nation] > 0;

    if (wants_food || wants_water)
    {
        return ACTIVITY_REST;
    }

    if (agent->specialization == (u8)SPECIALIZATION_ECONOMIC &&
        survival_wants_trade(population, nation))
    {
        return ACTIVITY_TRADE;
    }

    if (survival_wants_scavenge(population, nation))
    {
        return ACTIVITY_SCAVENGE;
    }

    const int wants_worship = population->nation_devotion[nation] < focus->devotion_aim;

    if (wants_worship && agent->specialization == (u8)SPECIALIZATION_RELIGIOUS)
    {
        return ACTIVITY_WORSHIP;
    }

    if (!in_unrest && construction_nation_has_work(population, nation))
    {
        return ACTIVITY_BUILD;
    }

    if (wants_worship && focus->everyone_worships)
    {
        return ACTIVITY_WORSHIP;
    }

    return ACTIVITY_REST;
}

static void
survival_plan_worship(World *world,
                      Population *population,
                      Agent *agent)
{
    const NationType nation = agent->nation_type;

    if (agent->held_block != BLOCK_TYPE_NONE &&
        scavenge_append_stash_tasks(world, population, agent))
    {
        return;
    }

    if (trade_agent_carries_provisions(population, agent))
    {
        trade_append_store_tasks(world, population, agent);
        return;
    }

    const IBounds2 temple = nation_get_temple_bounds(nation);
    s32 x = (temple.min.x + temple.max.x) / 2;
    s32 y = (temple.min.y + temple.max.y) / 2;

    for (s32 attempt = 0; attempt < WORSHIP_SPOT_TRIES; ++attempt)
    {
        const s32 try_x =
            random_uniform_s32(&population->random,
                               temple.min.x + WORSHIP_INSET,
                               temple.max.x - 1 - WORSHIP_INSET);
        const s32 try_y =
            random_uniform_s32(&population->random,
                               temple.min.y + WORSHIP_INSET,
                               temple.max.y - 1 - WORSHIP_INSET);

        if (world_is_standable(world, try_x, try_y, ROOF_FLOOR_NUMBER))
        {
            x = try_x;
            y = try_y;
            break;
        }
    }

    task_append(agent, TASK_TYPE_WALK, x, y, ROOF_FLOOR_NUMBER, 0);
    task_append(agent, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, WORSHIP_STEPS);
}

static void
survival_plan_rest(World *world,
                   Population *population,
                   Agent *agent)
{
    const IVec3 home = nation_get_home(agent->nation_type);
    const s32 floor_number = world_get_floor(home.z);
    const s32 x = (s32)f32_floor(agent->position.x);
    const s32 y = (s32)f32_floor(agent->position.y);
    const s32 actor_floor = world_get_floor((s32)f32_floor(agent->position.z));

    if (
        agent->held_block != BLOCK_TYPE_NONE &&
        scavenge_append_stash_tasks(world, population, agent)
    )
    {
        return;
    }

    if (trade_agent_carries_provisions(population, agent))
    {
        trade_append_store_tasks(world, population, agent);
        return;
    }

    if (need_append_consume_tasks(world, population, agent))
    {
        return;
    }

    if (actor_floor == floor_number &&
        x >= home.x - NATION_WANDER_RADIUS && x <= home.x + NATION_WANDER_RADIUS &&
        y >= home.y - NATION_WANDER_RADIUS && y <= home.y + NATION_WANDER_RADIUS)
    {
        task_append(
            agent,
            TASK_TYPE_WANDER,
            home.x,
            home.y,
            floor_number,
            NATION_WANDER_RADIUS
        );
    }
    else
    {
        task_append(agent, TASK_TYPE_WALK, home.x, home.y, floor_number, 0);
    }

    task_append(
        agent, TASK_TYPE_PAUSE, 0, 0, floor_number,
        random_uniform_s32(&population->random, WANDER_PAUSE_STEPS_MIN, WANDER_PAUSE_STEPS_MAX)
    );
}

void
survival_plan(World *world,
              Population *population,
              Agent *agent)
{
    const ActivityType activity = survival_choose_activity(population, agent);

    agent->activity = (u8)activity;

    if (activity != ACTIVITY_BUILD)
    {
        construction_return_load(population, agent);
    }

    switch (activity)
    {
        case ACTIVITY_TRADE:
            trade_plan(world, population, agent);
            break;

        case ACTIVITY_SCAVENGE:
            scavenge_plan(world, population, agent);
            break;

        case ACTIVITY_BUILD:
            if (!construction_plan(world, population, agent))
            {
                agent->activity = (u8)ACTIVITY_REST;
                survival_plan_rest(world, population, agent);
            }
            break;

        case ACTIVITY_WORSHIP:
            survival_plan_worship(world, population, agent);
            break;

        case ACTIVITY_REST:
        case ACTIVITY_COUNT:
        default:
            survival_plan_rest(world, population, agent);
            break;
    }
}
