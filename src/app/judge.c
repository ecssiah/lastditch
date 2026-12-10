// ============================================================================
// File:    src/app/judge.c
// Layer:   app
// Purpose: Implementation of the judges' minds declared in app/judge.h.
// ============================================================================

#include "app/judge.h"

#include "app/construction.h"
#include "app/data/constants.h"
#include "app/population.h"
#include "app/scavenge.h"
#include "app/trade.h"
#include "app/world.h"
#include "core/log.h"

const JudgeTemperamentRecord JUDGE_TEMPERAMENT_TABLE[NATION_TYPE_COUNT] =
{
    // rest below, until, hunger below, stock per agent, first floor, deepest, yield,
    // steps, share of time to build, then agents made military, religious, economic
    // Bear: cautious, keeps a big store and stays near the surface.
    { 0.40f, 0.85f, 0.50f, 2, 13, 8, 5, 900, 0.50f, { 2, 1, 5 } },
    // Eagle: bold, pushes its agents hard and deep.
    { 0.22f, 0.65f, 0.35f, 1, 8, 2, 14, 900, 0.40f, { 2, 1, 5 } },
    // Lion: rules this way only when the player does not embody it.
    { 0.30f, 0.75f, 0.40f, 2, 10, 2, 10, 900, 0.35f, { 2, 2, 4 } },
    // Wolf: steady, keeps its agents working in moderation.
    { 0.35f, 0.80f, 0.45f, 2, 10, 5, 8, 900, 0.35f, { 1, 2, 5 } }
};

// Documented in src/app/judge.h.
JudgeNationView
judge_view_nation(const Population *population,
                  const NationType nation)
{
    const NeedTable *need = &population->need;
    const ActorTable *actor = &population->actor;

    JudgeNationView view;
    view.agent_count = 0;
    view.food = 0.0f;
    view.water = 0.0f;
    view.energy = 0.0f;

    for (s32 row = 0; row < need->row_count; ++row)
    {
        if (actor->nation_type[actor_table_find_row(actor, need->actor_id[row])] == nation)
        {
            ++view.agent_count;
            view.food += need->food[row];
            view.water += need->water[row];
            view.energy += need->energy[row];
        }
    }

    if (view.agent_count == 0)
    {
        view.food = 1.0f;
        view.water = 1.0f;
        view.energy = 1.0f;

        return view;
    }

    view.food /= (f32)view.agent_count;
    view.water /= (f32)view.agent_count;
    view.energy /= (f32)view.agent_count;

    return view;
}

// Documented in src/app/judge.h.
RuleType
judge_choose_rule(const Population *population,
                  const NationType nation,
                  const JudgeNationView *view)
{
    const JudgeTemperamentRecord *temperament = &JUDGE_TEMPERAMENT_TABLE[nation];
    const ShipTable *ship = &population->ship;
    const RuleType rule = (RuleType)population->nation_rule[nation];
    const s32 rations = population->nation_rations[nation];
    const s32 water = population->nation_water[nation];
    const s32 wealth = population->nation_components[nation] + population->nation_pile_value[nation];

    const s32 stock_wanted = temperament->stock_per_agent * view->agent_count;
    const int store_is_short = rations < stock_wanted || water < stock_wanted;
    const int ship_has_stock = ship->phase[nation] == SHIP_PHASE_AWAY ||
        ship->ration_stock[nation] > 0 || ship->water_stock[nation] > 0;
    const s32 until_open = trade_steps_until_open(population, nation);
    const int should_trade = store_is_short && ship_has_stock && wealth >= TRADE_PRICE_WATER && until_open <= JUDGE_TRADE_LEAD_STEPS;

    // Worn out agents come home whatever else is going on.
    if (view->energy < temperament->rest_below)
    {
        return RULE_REST;
    }

    // A ship does not wait, so it comes before finishing a rest.
    if (should_trade)
    {
        return RULE_TRADE;
    }

    const int can_feed = (view->food < temperament->hunger_below && rations > 0) ||
        (view->water < temperament->hunger_below && water > 0);

    if (can_feed)
    {
        return RULE_REST;
    }

    // Once called home, agents stay until they are rested and have eaten.
    if (rule == RULE_REST)
    {
        const int still_feeding = (view->food < NEED_CONSUME_BELOW && rations > 0) ||
            (view->water < NEED_CONSUME_BELOW && water > 0);

        if (view->energy < temperament->rest_until || still_feeding)
        {
            return RULE_REST;
        }
    }

    // Rest, feeding and the trader have all had their say by now, so what is left is
    // scavenging and building. With its stores seen to, a judge builds. A yard with
    // no room left takes nothing more in: the judge builds with what is in it, or,
    // with nothing to build, lets its agents rest.
    const int yard_is_full = population->nation_yard_is_full[nation];

    if (!construction_nation_has_work(population, nation))
    {
        return yard_is_full ? RULE_REST : RULE_SCAVENGE;
    }

    if (!store_is_short || yard_is_full)
    {
        return RULE_DEVELOP;
    }

    // Stores short: building gets its share of the game and no more, however often the
    // other rules break in. A shift, once begun, runs until it has made up what was owed.
    const f32 owed = temperament->develop_share * (f32)population->judge_total_steps[nation] - (f32)population->judge_develop_steps[nation];

    return owed >= (rule == RULE_DEVELOP ? 0.0f : (f32)JUDGE_DEVELOP_SHIFT_STEPS) ? RULE_DEVELOP : RULE_SCAVENGE;
}

// ----------------------------------------------------------------------------
// Function: judge_end_shift
// Purpose:  Weighs up a scavenging shift that has just ended and, if it brought in
//           too little, sends the next one a floor deeper.
// Params:   world      - the world the agents act in
//           population - population database
//           nation     - nation of the judge
//           view       - what the judge sees of it
// Returns:  nothing
// Reads:    population.judge_shift_wealth, population.nation_pile_value,
//           JUDGE_TEMPERAMENT_TABLE
// Writes:   see rule_set_nation_scavenge_floor
// ----------------------------------------------------------------------------
static void
judge_end_shift(World *world,
                Population *population,
                const NationType nation,
                const JudgeNationView *view)
{
    const JudgeTemperamentRecord *temperament = &JUDGE_TEMPERAMENT_TABLE[nation];
    const s32 brought = population->nation_pile_value[nation] - population->judge_shift_wealth[nation];
    const s32 floor_number = population->nation_scavenge_floor[nation];

    if (view->agent_count > 0 && brought / view->agent_count < temperament->shift_yield && floor_number > temperament->deepest_floor)
    {
        rule_set_nation_scavenge_floor(world, population, nation, floor_number - 1);
    }
}

// Documented in src/app/judge.h.
void
judge_update(World *world,
             Population *population,
             const s32 steps)
{
    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        const NationType nation = (NationType)row;

        population->nation_pile_value[nation] = trade_get_pile_value(world, nation);
        population->nation_yard_is_full[nation] = !scavenge_yard_has_room(world, nation, BLOCK_TYPE_NONE);
        population->judge_rule_steps[nation] += steps;
        population->judge_total_steps[nation] += steps;
        population->nation_construction_wait[nation] = s32_max(0, population->nation_construction_wait[nation] - steps);

        if (population->nation_rule[nation] == RULE_DEVELOP)
        {
            population->judge_develop_steps[nation] += steps;
        }

        if (!population->nation_judge_is_ai[nation] || population->judge_rule_steps[nation] < JUDGE_TEMPERAMENT_TABLE[nation].rule_steps_min)
        {
            continue;
        }

        const JudgeNationView view = judge_view_nation(population, nation);
        const RuleType rule = judge_choose_rule(population, nation, &view);
        const RuleType current = (RuleType)population->nation_rule[nation];

        if (rule == current)
        {
            continue;
        }

        if (current == RULE_SCAVENGE)
        {
            judge_end_shift(world, population, nation, &view);
        }

        if (rule == RULE_SCAVENGE)
        {
            population->judge_shift_wealth[nation] = population->nation_pile_value[nation];
        }

        population->judge_rule_steps[nation] = 0;

        rule_set_nation_rule(world, population, nation, rule);

        LOG_INFO("The %s judge rules: %s", NATION_TYPE_NAME[nation], RULE_TABLE[rule].name);
    }
}
