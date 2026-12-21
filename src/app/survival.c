// ============================================================================
// File:    src/app/survival.c
// Layer:   app
// Purpose: Implementation of the agents' own survival declared in app/survival.h.
// ============================================================================

#include "app/survival.h"

#include "app/construction.h"
#include "app/need.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/task.h"
#include "app/trade.h"
#include "app/world.h"
#include "core/geometry.h"

const ActivityRecord ACTIVITY_TABLE[ACTIVITY_COUNT] =
{
                                // name         rest per step
    { "Rest",       +1.0f / (f32)NEED_REST_ENERGY_STEPS },
    { "Scavenge",   -1.0f / (f32)NEED_SCAVENGE_ENERGY_STEPS },
    { "Trade",      -1.0f / (f32)NEED_TRADE_ENERGY_STEPS },
    { "Build",      -1.0f / (f32)NEED_BUILD_ENERGY_STEPS },
    { "Worship",    +0.0f }
};

// ----------------------------------------------------------------------------
// Function: survival_get_wealth
// Purpose:  Tells what a nation has to pay its trader with: its credit, what its
//           piles are worth and what its agents hold, on their way to the trader or
//           the yard.
// Params:   population - population database
//           nation     - nation to query
// Returns:  The components.
// Reads:    population.nation_components, population.nation_pile_value,
//           population.nation_held_value
// Writes:   nothing
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: survival_wants_trade
// Purpose:  Tests whether a nation's economic agents should deal with its trader
//           now: its store holds less than its focus wants, the ship has something to
//           sell or is away restocking, the nation can pay for the cheapest thing and
//           the trader opens soon enough to be worth the walk.
// Params:   population - population database
//           nation     - nation to query
// Returns:  true when they should.
// Reads:    population.nation_agent_count, population.nation_focus, FOCUS_TABLE,
//           the nation's store, credit, piles and ship
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
survival_wants_trade(const Population *population,
                     const NationType nation)
{
    const ShipTable *ship = &population->ship;
    
    const s32 stock_wanted =
        FOCUS_TABLE[population->nation_focus[nation]].stock_per_agent *
        population->nation_agent_count[nation];
    
    const int store_is_short =
        population->nation_rations[nation] < stock_wanted ||
        population->nation_water[nation] < stock_wanted;

    if (!store_is_short || ship->row_count == 0)
    {
        return false;
    }

    const int ship_has_stock = ship->phase[nation] == SHIP_PHASE_AWAY ||
        ship->ration_stock[nation] > 0 || ship->water_stock[nation] > 0;

    return ship_has_stock &&
        survival_get_wealth(population, nation) >= TRADE_PRICE_WATER &&
        trade_steps_until_open(population, nation) <= SURVIVAL_TRADE_LEAD_STEPS;
}

// ----------------------------------------------------------------------------
// Function: survival_wants_scavenge
// Purpose:  Tests whether a nation has less in reserve than its focus wants, and room
//           in its yard to put more.
// Params:   population - population database
//           nation     - nation to query
// Returns:  true when its agents should scavenge.
// Reads:    population.nation_agent_count, population.nation_focus, FOCUS_TABLE,
//           population.nation_yard_is_full, the nation's credit, piles and hands
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
survival_wants_scavenge(const Population *population,
                        const NationType nation)
{
    const s32 reserve = (
        FOCUS_TABLE[population->nation_focus[nation]].reserve_per_agent *
        population->nation_agent_count[nation]
    );

    return (
        survival_get_wealth(population, nation) < reserve &&
        !population->nation_yard_is_full[nation]
    );
}

// Documented in src/app/survival.h.
ActivityType
survival_choose_activity(const Population *population,
                         const s32 actor_row)
{
    const ActorTable *actor = &population->actor;
    const NeedTable *need = &population->need;
    const NationType nation = actor->nation_type[actor_row];
    const s32 need_row = need_table_find_row(need, actor->actor_id[actor_row]);

    // Only a tribe's agents look after themselves this way.
    if (need_row == TABLE_ROW_NONE || nation >= NATION_TYPE_COUNT)
    {
        return ACTIVITY_REST;
    }

    const FocusRecord *focus = &FOCUS_TABLE[population->nation_focus[nation]];
    const int in_unrest = population->nation_stability[nation] < STABILITY_UNREST;
    const f32 energy = need->energy[need_row];
    const int is_resting = actor->activity[actor_row] == (u8)ACTIVITY_REST;

    // A child does no work: it rests, eats and wanders near home.
    if (actor->is_child[actor_row])
    {
        return ACTIVITY_REST;
    }

    // Worn out, an agent goes home, and once there it stays until it is rested: fully,
    // when its people are in unrest.
    const f32 rest_until = in_unrest ? 1.0f : focus->rest_until;

    if (energy < focus->rest_below || (is_resting && energy < rest_until))
    {
        return ACTIVITY_REST;
    }

    const int wants_food =
        need->food[need_row] < NEED_CONSUME_BELOW && population->nation_rations[nation] > 0;
    
    const int wants_water =
        need->water[need_row] < NEED_CONSUME_BELOW && population->nation_water[nation] > 0;

    if (wants_food || wants_water)
    {
        return ACTIVITY_REST;
    }

    if (actor->specialization[actor_row] == (u8)SPECIALIZATION_ECONOMIC &&
        survival_wants_trade(population, nation))
    {
        return ACTIVITY_TRADE;
    }

    if (survival_wants_scavenge(population, nation))
    {
        return ACTIVITY_SCAVENGE;
    }

    // The religious worship whenever the tribe's devotion is short of what its focus
    // aims for; under Devotion, so does everyone once there is nothing to build.
    const int wants_worship = population->nation_devotion[nation] < focus->devotion_aim;

    if (wants_worship && actor->specialization[actor_row] == (u8)SPECIALIZATION_RELIGIOUS)
    {
        return ACTIVITY_WORSHIP;
    }

    // A people in unrest builds nothing.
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

// ----------------------------------------------------------------------------
// Function: survival_plan_worship
// Purpose:  The next step of worship: put away the block the agent holds, if there is
//           room for it at home, and the provisions it carries, or else walk to a
//           spot inside its temple, WORSHIP_INSET in from its edge, and stand there in
//           prayer for WORSHIP_STEPS. The spot is drawn at random among those it can
//           stand on, or is the temple's middle if none turns up in
//           WORSHIP_SPOT_TRIES draws.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    actor.held_block, actor.nation_type, population.inventory,
//           world.cell.block_type
// Writes:   population.tasks, population.random
// ----------------------------------------------------------------------------
static void
survival_plan_worship(World *world,
                      Population *population,
                      const s32 row,
                      const s32 actor_row)
{
    const ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];

    if (actor->held_block[actor_row] != BLOCK_TYPE_NONE &&
        scavenge_append_stash_tasks(world, population, row, actor_row))
    {
        return;
    }

    if (trade_agent_carries_provisions(population, actor->actor_id[actor_row]))
    {
        trade_append_store_tasks(world, population, row, actor_row);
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

    task_table_append(&population->tasks, row, TASK_TYPE_WALK, x, y, ROOF_FLOOR_NUMBER, 0);
    task_table_append(
        &population->tasks,
        row,
        TASK_TYPE_PAUSE,
        0,
        0,
        ROOF_FLOOR_NUMBER,
        WORSHIP_STEPS
    );
}

// ----------------------------------------------------------------------------
// Function: survival_plan_rest
// Purpose:  The next step of resting: put away the block the agent holds, if there
//           is room for it at home, and the provisions it carries, or else consume
//           what it wants from the storage block, or else get home and wander around
//           there, pausing after each leg. An agent away from home walks straight
//           back. One already close by looks ahead for somewhere to walk, as a search
//           does, staying within NATION_WANDER_RADIUS of home.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    actor.held_block, actor.position, actor.nation_type, NATION_DIRECTION,
//           population.inventory, population.need, the nation's store
// Writes:   population.tasks, population.random
// ----------------------------------------------------------------------------
static void
survival_plan_rest(World *world,
                   Population *population,
                   const s32 row,
                   const s32 actor_row)
{
    const ActorTable *actor = &population->actor;
    const IVec3 home = nation_get_home(actor->nation_type[actor_row]);
    const s32 floor_number = world_get_floor(home.z);
    const s32 x = (s32)f32_floor(actor->position[AXIS_X][actor_row]);
    const s32 y = (s32)f32_floor(actor->position[AXIS_Y][actor_row]);
    const s32 actor_floor = world_get_floor((s32)f32_floor(actor->position[AXIS_Z][actor_row]));

    // A block with no room for it at home stays in hand while the agent rests and
    // eats.
    if (
        actor->held_block[actor_row] != BLOCK_TYPE_NONE &&
        scavenge_append_stash_tasks(world, population, row, actor_row)
    )
    {
        return;
    }

    if (trade_agent_carries_provisions(population, actor->actor_id[actor_row]))
    {
        trade_append_store_tasks(world, population, row, actor_row);
        return;
    }

    if (need_append_consume_tasks(world, population, row, actor_row))
    {
        return;
    }

    if (actor_floor == floor_number &&
        x >= home.x - NATION_WANDER_RADIUS && x <= home.x + NATION_WANDER_RADIUS &&
        y >= home.y - NATION_WANDER_RADIUS && y <= home.y + NATION_WANDER_RADIUS)
    {
        task_table_append(
            &population->tasks,
            row,
            TASK_TYPE_WANDER,
            home.x,
            home.y,
            floor_number,
            NATION_WANDER_RADIUS
        );
    }
    else
    {
        task_table_append(&population->tasks, row, TASK_TYPE_WALK, home.x, home.y, floor_number, 0);
    }

    task_table_append(
        &population->tasks, row, TASK_TYPE_PAUSE, 0, 0, floor_number,
        random_uniform_s32(&population->random, WANDER_PAUSE_STEPS_MIN, WANDER_PAUSE_STEPS_MAX)
    );
}

// Documented in src/app/survival.h.
void
survival_plan(World *world,
              Population *population,
              const s32 row,
              const s32 actor_row)
{
    const ActivityType activity = survival_choose_activity(population, actor_row);

    population->actor.activity[actor_row] = (u8)activity;

    // Plating left over from building goes back to the nation's.
    if (activity != ACTIVITY_BUILD)
    {
        construction_return_load(population, row, actor_row);
    }

    switch (activity)
    {
        case ACTIVITY_TRADE:
            trade_plan(world, population, row, actor_row);
            break;

        case ACTIVITY_SCAVENGE:
            scavenge_plan(world, population, row, actor_row);
            break;

        case ACTIVITY_BUILD:
            if (!construction_plan(world, population, row, actor_row))
            {
                population->actor.activity[actor_row] = (u8)ACTIVITY_REST;
                survival_plan_rest(world, population, row, actor_row);
            }
            break;

        case ACTIVITY_WORSHIP:
            survival_plan_worship(world, population, row, actor_row);
            break;

        case ACTIVITY_REST:
        case ACTIVITY_COUNT:
        default:
            survival_plan_rest(world, population, row, actor_row);
            break;
    }
}
