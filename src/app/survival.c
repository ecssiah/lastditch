#include "app/survival.h"

#include "app/construction.h"
#include "app/item.h"
#include "app/need.h"
#include "app/population.h"
#include "app/home.h"
#include "app/production.h"
#include "app/salvage.h"
#include "app/scavenge.h"
#include "app/task.h"
#include "app/trade.h"
#include "app/world.h"

static s32
survival_get_stacked_value(const Population *population,
                           const NationType nation)
{
    return population->nation_pile_value[nation] + population->nation_held_value[nation];
}

static int
survival_wants_trade(const Population *population,
                     const Agent *agent)
{
    const NationType nation = agent->nation_type;
    const Ship *ship = &population->ship[nation];

    if (ship->steps_left <= 0 ||
        trade_steps_until_open(population, nation) > SURVIVAL_TRADE_LEAD_STEPS)
    {
        return false;
    }

    const s32 component_value = salvage_get_value(agent);

    if (component_value >= AGENT_COMPONENT_SURPLUS)
    {
        return true;
    }

    const s32 wanted = AGENT_PROVISIONS_WANTED + need_count_children(population, agent);
    const s32 funds = agent->currency + component_value;
    const int is_restocking = ship->phase == SHIP_PHASE_AWAY;
    const int short_of_rations =
        inventory_count_type(agent, ITEM_TYPE_RATION) +
        production_count_coming(population, agent, PROVISION_FOOD) < wanted &&
        (is_restocking || ship->ration_stock > 0) &&
        funds >= TRADE_PRICE_RATION;
    const int short_of_water =
        inventory_count_type(agent, ITEM_TYPE_WATER) +
        production_count_coming(population, agent, PROVISION_WATER) < wanted &&
        (is_restocking || ship->water_stock > 0) &&
        funds >= TRADE_PRICE_WATER;

    return short_of_rations || short_of_water;
}

static int
survival_wants_salvage(const Population *population,
                       const Agent *agent)
{
    const int has_blocks = (
        block_get_value(agent->held_block) > 0 ||
        population->nation_pile_value[agent->nation_type] > 0
    );

    return (
        salvage_get_value(agent) < AGENT_COMPONENT_WANTED &&
        has_blocks &&
        !salvage_station_is_taken(population, agent)
    );
}

static int
survival_wants_scavenge(const Population *population,
                        const NationType nation)
{
    const s32 reserve = SURVIVAL_RESERVE_PER_AGENT * population->nation_agent_count[nation];

    return (
        survival_get_stacked_value(population, nation) < reserve &&
        !population->nation_yard_is_full[nation]
    );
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

    if (need_append_consume_tasks(agent))
    {
        return;
    }

    if (home_append_sleep(world, population, agent))
    {
        return;
    }

    if (
        agent->is_child &&
        (agent->food < NEED_CONSUME_BELOW || agent->water < NEED_CONSUME_BELOW)
    )
    {
        task_append(agent, TASK_TYPE_PAUSE, 0, 0, actor_floor, NEED_CONSUME_STEPS);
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

static int
survival_is_rest_wanted(const World *world,
                        Population *population,
                        const Agent *agent)
{
    (void)world;

    const NationType nation = agent->nation_type;
    const int in_unrest = population->nation_stability[nation] < STABILITY_UNREST;
    const int is_resting = agent->activity == (u8)ACTIVITY_REST;
    const f32 rest_until = in_unrest ? 1.0f : NEED_REST_UNTIL;

    return (
        agent->energy < NEED_REST_BELOW ||
        (is_resting && agent->energy < rest_until) ||
        agent->is_child ||
        need_wants_to_consume(agent)
    );
}

static int
survival_is_care_wanted(const World *world,
                        Population *population,
                        const Agent *agent)
{
    (void)world;

    return need_find_hungry_child(population, agent) != NULL;
}

static int
survival_is_home_wanted(const World *world,
                        Population *population,
                        const Agent *agent)
{
    return home_has_work(world, population, agent);
}

static int
survival_is_produce_wanted(const World *world,
                           Population *population,
                           const Agent *agent)
{
    return production_has_work(world, population, agent);
}

static int
survival_is_trade_wanted(const World *world,
                         Population *population,
                         const Agent *agent)
{
    (void)world;

    return survival_wants_trade(population, agent);
}

static int
survival_is_salvage_wanted(const World *world,
                           Population *population,
                           const Agent *agent)
{
    (void)world;

    return survival_wants_salvage(population, agent);
}

static int
survival_is_scavenge_wanted(const World *world,
                            Population *population,
                            const Agent *agent)
{
    (void)world;

    return survival_wants_scavenge(population, agent->nation_type);
}

static int
survival_is_worship_wanted(const World *world,
                           Population *population,
                           const Agent *agent)
{
    (void)world;

    return (
        agent->class_type == (u8)CLASS_RELIGIOUS &&
        population->nation_devotion[agent->nation_type] < SURVIVAL_DEVOTION_AIM
    );
}

static int
survival_is_build_wanted(const World *world,
                         Population *population,
                         const Agent *agent)
{
    (void)world;

    return (
        population->nation_stability[agent->nation_type] >= STABILITY_UNREST &&
        construction_has_work(population, agent)
    );
}

static void
survival_plan_care(World *world,
                   Population *population,
                   Agent *agent)
{
    (void)world;

    need_plan_feed(population, agent);
}

static void
survival_plan_build(World *world,
                    Population *population,
                    Agent *agent)
{
    if (!construction_plan(world, population, agent))
    {
        agent->activity = (u8)ACTIVITY_REST;
        survival_plan_rest(world, population, agent);
    }
}

static void
survival_plan_produce(World *world,
                      Population *population,
                      Agent *agent)
{
    production_plan(world, population, agent);
}

static void
survival_plan_home(World *world,
                   Population *population,
                   Agent *agent)
{
    home_plan(world, population, agent);
}

const ActivityRecord ACTIVITY_RECORD[ACTIVITY_COUNT] =
{
    [ACTIVITY_REST] =
    {
        "Rest",
        +1.0f / (f32)NEED_REST_ENERGY_STEPS,
        survival_is_rest_wanted,
        survival_plan_rest
    },
    [ACTIVITY_SCAVENGE] =
    {
        "Scavenge",
        -1.0f / (f32)NEED_SCAVENGE_ENERGY_STEPS,
        survival_is_scavenge_wanted,
        scavenge_plan
    },
    [ACTIVITY_TRADE] =
    {
        "Trade",
        -1.0f / (f32)NEED_TRADE_ENERGY_STEPS,
        survival_is_trade_wanted,
        trade_plan
    },
    [ACTIVITY_BUILD] =
    {
        "Build",
        -1.0f / (f32)NEED_BUILD_ENERGY_STEPS,
        survival_is_build_wanted,
        survival_plan_build
    },
    [ACTIVITY_WORSHIP] =
    {
        "Worship",
        +0.0f,
        survival_is_worship_wanted,
        survival_plan_worship
    },
    [ACTIVITY_SALVAGE] =
    {
        "Salvage",
        -1.0f / (f32)NEED_TRADE_ENERGY_STEPS,
        survival_is_salvage_wanted,
        salvage_plan
    },
    [ACTIVITY_CARE] =
    {
        "Care",
        +0.0f,
        survival_is_care_wanted,
        survival_plan_care
    },
    [ACTIVITY_PRODUCE] =
    {
        "Produce",
        -1.0f / (f32)NEED_TRADE_ENERGY_STEPS,
        survival_is_produce_wanted,
        survival_plan_produce
    },
    [ACTIVITY_HOME] =
    {
        "Home",
        -1.0f / (f32)NEED_TRADE_ENERGY_STEPS,
        survival_is_home_wanted,
        survival_plan_home
    }
};

const ActivityType SURVIVAL_PRIORITY[ACTIVITY_COUNT] =
{
    ACTIVITY_REST,
    ACTIVITY_CARE,
    ACTIVITY_HOME,
    ACTIVITY_PRODUCE,
    ACTIVITY_TRADE,
    ACTIVITY_SALVAGE,
    ACTIVITY_SCAVENGE,
    ACTIVITY_WORSHIP,
    ACTIVITY_BUILD
};

ActivityType
survival_choose_activity(const World *world,
                         Population *population,
                         const Agent *agent)
{
    if (!agent_has_needs(agent) || agent->nation_type >= NATION_TYPE_COUNT)
    {
        return ACTIVITY_REST;
    }

    for (s32 rank = 0; rank < ACTIVITY_COUNT; ++rank)
    {
        const ActivityType activity = SURVIVAL_PRIORITY[rank];

        if (ACTIVITY_RECORD[activity].is_wanted(world, population, agent))
        {
            return activity;
        }
    }

    return ACTIVITY_REST;
}

void
survival_plan(World *world,
              Population *population,
              Agent *agent)
{
    const ActivityType activity = survival_choose_activity(world, population, agent);

    agent->activity = (u8)activity;
    ACTIVITY_RECORD[activity].plan(world, population, agent);
}
