#include "test.h"

#include <string.h>

#include "app/action.h"
#include "app/agent.h"
#include "app/direction.h"
#include "app/judge.h"
#include "app/need.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/survival.h"
#include "app/trade.h"

#define TEST_RULING_GAME_STEPS STEPS_FROM_SECONDS(2400)
#define TEST_RULING_JUDGE_GAME_STEPS STEPS_FROM_SECONDS(7200)
#define TEST_RULING_PLATFORM_VALUE (8 * 3 + 8 * 5)

static void
test_ruling_server_blocks(void)
{
    TEST_TALLY_BEGIN();
    for (s32 i = 1; i < SERVER_BLOCK_COUNT; ++i)
    {
        TEST_CHECK(SERVER_BLOCK_RECORD[i].gather_cost > SERVER_BLOCK_RECORD[i - 1].gather_cost);
        TEST_CHECK(SERVER_BLOCK_RECORD[i].components > SERVER_BLOCK_RECORD[i - 1].components);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 floor_number = 1; floor_number < ROOF_FLOOR_NUMBER; ++floor_number)
    {
        TEST_CHECK(
            block_get_gather_work(BLOCK_TYPE_SERVER1, floor_number - 1) > block_get_gather_work(
                BLOCK_TYPE_SERVER1,
                floor_number));
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(
        block_get_gather_work(BLOCK_TYPE_SERVER1, ROOF_FLOOR_NUMBER - 1),
        block_get_gather_cost(BLOCK_TYPE_SERVER1));
    TEST_CHECK_S32(block_get_gather_work(BLOCK_TYPE_METAL2, 0), 0);
    TEST_CHECK_S32(
        block_get_components(BLOCK_TYPE_SERVER7),
        SERVER_BLOCK_RECORD[SERVER_BLOCK_COUNT - 1].components);
    TEST_CHECK_S32(block_get_components(BLOCK_TYPE_NONE), 0);
    TEST_CHECK_S32(block_get_components(BLOCK_TYPE_STORAGE), 0);
    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_STORAGE), 0);
    TEST_CHECK(
        world_get_content_level(world_get_height(0)) > world_get_content_level(
            world_get_height(ROOF_FLOOR_NUMBER - 1)));
}

static void
test_ruling_needs(void)
{
    static Population population;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    TEST_CHECK_F32(need_get_strength(1.0f, 1.0f, 1.0f), 1.0f, 0.0f);
    TEST_CHECK_F32(need_get_strength(NEED_WEAK_BELOW, 1.0f, 1.0f), 1.0f, 0.0f);
    TEST_CHECK_F32(need_get_strength(0.0f, 1.0f, 1.0f), NEED_STRENGTH_MIN, 0.0001f);
    TEST_CHECK_F32(need_get_strength(1.0f, 0.0f, 1.0f), NEED_STRENGTH_MIN, 0.0001f);
    TEST_CHECK_F32(need_get_strength(1.0f, 1.0f, 0.0f), NEED_STRENGTH_MIN, 0.0001f);
    TEST_CHECK(need_get_strength(NEED_WEAK_BELOW / 2.0f, 1.0f, 1.0f) < 1.0f);

    TEST_CHECK(ACTIVITY_RECORD[ACTIVITY_REST].energy_per_step > 0.0f);
    TEST_CHECK(
        ACTIVITY_RECORD[ACTIVITY_SCAVENGE].energy_per_step <
        ACTIVITY_RECORD[ACTIVITY_BUILD].energy_per_step);
    TEST_CHECK(
        ACTIVITY_RECORD[ACTIVITY_BUILD].energy_per_step <
        ACTIVITY_RECORD[ACTIVITY_TRADE].energy_per_step);
    TEST_CHECK(ACTIVITY_RECORD[ACTIVITY_TRADE].energy_per_step < 0.0f);

    Agent *agent = NULL;

    for (s32 index = 0; index < population.agents.count && agent == NULL; ++index)
    {
        Agent *candidate = &population.agents.agent[index];

        agent = agent_has_needs(candidate) ? candidate : NULL;
    }

    TEST_CHECK(agent != NULL);

    agent->activity = ACTIVITY_SCAVENGE;

    for (s32 step = 0; step < NEED_SCAVENGE_ENERGY_STEPS; ++step)
    {
        need_update(&population);
    }

    TEST_CHECK_F32(agent->energy, 0.0f, 0.01f);
    TEST_CHECK(agent->food < 1.0f);
    TEST_CHECK(agent->water < 1.0f);
    TEST_CHECK_F32(agent->strength, NEED_STRENGTH_MIN, 0.05f);

    agent->activity = ACTIVITY_REST;
    agent->position.z = (f32)world_get_height(0) + 2.0f;
    agent->energy = 0.0f;
    need_update(&population);
    TEST_CHECK_F32(agent->energy, 0.0f, 0.0f);

    agent->position.z = (f32)ROOF_Z + 2.0f;
    agent->food = 1.0f;
    agent->water = 1.0f;
    need_update(&population);
    const f32 fed_gain = agent->energy;

    agent->energy = 0.0f;
    agent->food = 0.0f;
    need_update(&population);
    TEST_CHECK(agent->energy > 0.0f);
    TEST_CHECK(agent->energy < fed_gain);

    population_quit(&population);
}

static void
test_ruling_ships(void)
{
    static Population population;
    const Ship *ship = population.ship;
    s32 phase_seen[SHIP_PHASE_COUNT];

    memset(&population, 0, sizeof(population));
    memset(phase_seen, 0, sizeof(phase_seen));
    test_init_population(&population);

    TEST_CHECK_S32(NATION_TYPE_COUNT, NATION_TYPE_COUNT);
    TEST_CHECK_S32(SHIP_PHASE_STEPS[SHIP_PHASE_ARRIVING], SHIP_PHASE_STEPS[SHIP_PHASE_LEAVING]);

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < NATION_TYPE_COUNT; ++i)
    {
        TEST_CHECK_S32(ship[i].phase, SHIP_PHASE_AWAY);
        TEST_CHECK_S32(
            ship[i].steps_left,
            SHIP_FIRST_ARRIVAL_STEPS + i * SHIP_ARRIVAL_STAGGER_STEPS);
    }
    TEST_TALLY_END();

    s32 round_steps = 0;

    for (s32 phase = 0; phase < SHIP_PHASE_COUNT; ++phase)
    {
        round_steps += SHIP_PHASE_STEPS[phase];
    }

    const NationType nation = NATION_TYPE_WOLF;
    const IBounds2 platform = nation_get_platform_bounds(nation);
    const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation]];
    const f32 along_x = (f32)-normal[AXIS_Y];
    const f32 along_y = (f32)normal[AXIS_X];
    f32 dock_depth = 0.0f;
    f32 arrival_side = 0.0f;
    f32 leaving_side = 0.0f;
    f32 lowest = f32_infinity();

    TEST_TALLY_BEGIN();
    for (
        s32 step = 0;
        step < (
            round_steps +
            SHIP_FIRST_ARRIVAL_STEPS +
            NATION_TYPE_COUNT * SHIP_ARRIVAL_STAGGER_STEPS
        );
        ++step)
    {
        trade_update_ships(&population);

        ++phase_seen[ship[nation].phase];

        const Agent *trader = agent_list_find(&population.agents, ship[nation].trader_id);

        const f32 ship_dx = ship[nation].position.x - (f32)WORLD_CENTER_S32;
        const f32 ship_dy = ship[nation].position.y - (f32)WORLD_CENTER_S32;
        const f32 side = ship_dx * along_x + ship_dy * along_y;

        dock_depth = ship_dx * (f32)normal[AXIS_X] + ship_dy * (f32)normal[AXIS_Y];

        TEST_CHECK_F32(dock_depth, TOWER_SIZE / 2 + SHIP_DOCK_DEPTH, 0.001f);
        TEST_CHECK(ship[nation].position.z >= (f32)ROOF_Z);
        TEST_CHECK(ship[nation].position.z <= (f32)ROOF_Z + SHIP_FLIGHT_HEIGHT);

        lowest = ship[nation].position.z < lowest ? ship[nation].position.z : lowest;

        if (ship[nation].phase == SHIP_PHASE_ARRIVING)
        {
            arrival_side = side < arrival_side ? side : arrival_side;
        }
        else if (ship[nation].phase == SHIP_PHASE_LEAVING)
        {
            leaving_side = side > leaving_side ? side : leaving_side;
        }
        else if (ship[nation].phase != SHIP_PHASE_AWAY)
        {
            TEST_CHECK_F32(side, 0.0f, 0.001f);
            TEST_CHECK_F32(ship[nation].position.z, (f32)ROOF_Z, 0.001f);
        }

        if (ship[nation].phase == SHIP_PHASE_ARRIVING || ship[nation].phase == SHIP_PHASE_LEAVING)
        {
            TEST_CHECK_F32(
                trader->position.x,
                ship[nation].position.x,
                0.001f);
            TEST_CHECK_F32(
                trader->position.y,
                ship[nation].position.y,
                0.001f);
            TEST_CHECK_F32(
                trader->position.z,
                ship[nation].position.z + 1.0f + TRADER_CENTER_HEIGHT,
                0.001f);
        }

        if (
            ship[nation].phase == SHIP_PHASE_UNLOADING &&
            ship[nation].steps_left > SHIP_TRADER_WALK_STEPS - 10)
        {
            TEST_CHECK_F32(
                trader->position.x,
                ship[nation].position.x,
                0.001f);
            TEST_CHECK_F32(
                trader->position.y,
                ship[nation].position.y,
                0.001f);
        }

        if (ship[nation].phase == SHIP_PHASE_OPEN)
        {
            const f32 x = trader->position.x;
            const f32 y = trader->position.y;

            TEST_CHECK_S32(trade_steps_until_open(&population, nation), 0);
            TEST_CHECK(x >= (f32)platform.min.x && x < (f32)platform.max.x);
            TEST_CHECK(y >= (f32)platform.min.y && y < (f32)platform.max.y);
            TEST_CHECK_F32(
                trader->position.z,
                (f32)(ROOF_Z + 1) + TRADER_CENTER_HEIGHT,
                0.001f);
            TEST_CHECK_S32(ship[nation].ration_stock, SHIP_RATION_STOCK);
            TEST_CHECK_S32(ship[nation].water_stock, SHIP_WATER_STOCK);
        }
        else
        {
            TEST_CHECK(trade_steps_until_open(&population, nation) > 0);
        }
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 phase = 0; phase < SHIP_PHASE_COUNT; ++phase)
    {
        TEST_CHECK(phase_seen[phase] > 0);
    }
    TEST_TALLY_END();

    TEST_CHECK(arrival_side < -(f32)TOWER_SIZE / 2.0f);
    TEST_CHECK(leaving_side > (f32)TOWER_SIZE / 2.0f);
    TEST_CHECK_F32(lowest, (f32)ROOF_Z, 0.001f);
    TEST_CHECK_S32(SHIP_DOCK_DEPTH - 4, PLATFORM_SIZE_Y);

    population_quit(&population);
}

static void
test_ruling_storage(void)
{
    const World *world = test_get_world();

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < NATION_TYPE_COUNT; ++i)
    {
        const NationType nation = (NationType)i;
        const IVec3 storage = nation_get_storage_cell(nation);
        const IBounds2 temple = nation_get_temple_bounds(nation);
        s32 open_side_count = 0;

        TEST_CHECK_S32(
            world_get_block_type(world, storage.x, storage.y, storage.z),
            BLOCK_TYPE_STORAGE);
        TEST_CHECK(
            storage.x < temple.min.x ||
            storage.x >= temple.max.x ||
            storage.y < temple.min.y ||
            storage.y >= temple.max.y);

        for (s32 direction = 0; direction < DIRECTION_UP; ++direction)
        {
            open_side_count += world_is_standable(
                world,
                storage.x + DIRECTION_NORMAL[direction][AXIS_X],
                storage.y + DIRECTION_NORMAL[direction][AXIS_Y],
                ROOF_FLOOR_NUMBER);
        }

        TEST_CHECK_S32(open_side_count, 4);

        for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
        {
            s32 x;
            s32 y;
            scavenge_get_stash_spot(nation, spot, &x, &y);

            TEST_CHECK(x != storage.x || y != storage.y);
        }
    }
    TEST_TALLY_END();
}

static void
test_ruling_trade(void)
{
    static World world;
    static Population population;
    static Action action;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    world_init(&world);
    test_clear_yard_stock(&world);
    test_init_population(&population);
    action_init(&action);

    const NationType nation = rule_get_judge_nation(&population);
    const Ship *ship = population.ship;

    population.nation_structure_limit[nation] = 0;
    population.nation_rations[nation] = 0;
    population.nation_water[nation] = 0;

    for (s32 index = 0; index < population.agents.count; ++index)
    {
        Agent *agent = &population.agents.agent[index];

        if (agent->role == AGENT_ROLE_MEMBER)
        {
            agent->specialization = (u8)SPECIALIZATION_ECONOMIC;
        }
    }

    s32 x;
    s32 y;
    TEST_CHECK(scavenge_get_stash_spot(nation, 0, &x, &y));

    for (s32 level = 0; level < STASH_HEIGHT_MAX; ++level)
    {
        world_edit_block(&world, x, y, ROOF_Z + 1 + level, BLOCK_TYPE_SERVER7);
    }

    const s32 pile_value = trade_get_pile_value(&world, nation);
    const s32 rations_before = population.nation_rations[nation];
    const s32 water_before = population.nation_water[nation];

    TEST_CHECK_S32(
        pile_value,
        STASH_HEIGHT_MAX * block_get_components(BLOCK_TYPE_SERVER7) + TEST_RULING_PLATFORM_VALUE);

    TEST_CHECK(
        pile_value >= (
            FOCUS_RECORD[population.nation_focus[nation]].reserve_per_agent *
            INITIAL_POPULATION_SIZE +
            SHIP_RATION_STOCK * TRADE_PRICE_RATION +
            SHIP_WATER_STOCK * TRADE_PRICE_WATER
        ));

    s32 was_open = false;
    s32 traded = false;
    s32 step = 0;

    for (
        step = 0;
        step < TEST_RULING_GAME_STEPS && ship[nation].phase != SHIP_PHASE_LEAVING;
        ++step)
    {
        action_update(&action, &world, &population);

        was_open = was_open || ship[nation].phase == SHIP_PHASE_OPEN;

        for (s32 index = 0; index < population.agents.count; ++index)
        {
            traded = traded || population.agents.agent[index].activity == ACTIVITY_TRADE;
        }
    }

    TEST_CHECK(was_open);
    TEST_CHECK(traded);
    TEST_CHECK_S32(ship[nation].phase, SHIP_PHASE_LEAVING);

    const s32 sold_rations = SHIP_RATION_STOCK - ship[nation].ration_stock;
    const s32 sold_water = SHIP_WATER_STOCK - ship[nation].water_stock;
    s32 carried_rations = 0;
    s32 carried_water = 0;
    s32 held_value = 0;

    for (s32 i = 0; i < population.agents.count; ++i)
    {
        const Agent *agent = &population.agents.agent[i];

        if (agent->nation_type != nation)
        {
            continue;
        }

        held_value += block_get_components(agent->held_block);

        for (s32 index = 0; index < agent->item_count; ++index)
        {
            const Item *item = &agent->item[index];

            carried_rations += item->type == ITEM_TYPE_RATION ? item->quantity : 0;
            carried_water += item->type == ITEM_TYPE_WATER ? item->quantity : 0;
        }
    }

    TEST_CHECK(sold_rations > 0);
    TEST_CHECK(sold_water > 0);
    TEST_CHECK_S32(
        population.nation_rations[nation] + carried_rations,
        rations_before + sold_rations);
    TEST_CHECK_S32(population.nation_water[nation] + carried_water, water_before + sold_water);
    TEST_CHECK(trade_get_pile_value(&world, nation) < pile_value);
    TEST_CHECK_S32(
        trade_get_pile_value(&world, nation) + held_value + population.nation_components[nation] +
        sold_rations * TRADE_PRICE_RATION + sold_water * TRADE_PRICE_WATER,
        pile_value
    );

    for (s32 i = 0; i < population.agents.count; ++i)
    {
        Agent *agent = &population.agents.agent[i];

        if (agent_has_needs(agent))
        {
            agent->food = 0.1f;
            agent->water = 0.1f;
        }
    }

    const s32 rations_stored = population.nation_rations[nation] + carried_rations;
    const s32 water_stored = population.nation_water[nation] + carried_water;

    TEST_CHECK(rations_stored > 0 && water_stored > 0);

    for (step = 0; step < STEPS_FROM_SECONDS(120); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(population.nation_rations[nation] < rations_stored);
    TEST_CHECK(population.nation_water[nation] < water_stored);

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < population.agents.count; ++i)
    {
        const Agent *agent = &population.agents.agent[i];

        if (agent_has_needs(agent) && agent->nation_type == nation)
        {
            TEST_CHECK(agent->food > 0.2f);
            TEST_CHECK(agent->water > 0.2f);
        }
    }
    TEST_TALLY_END();

    population_quit(&population);
    world_quit(&world);
}

static void
test_ruling_line(void)
{
    static World world;
    static Population population;
    static Action action;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    world_init(&world);
    test_init_population(&population);
    action_init(&action);

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < NATION_TYPE_COUNT; ++i)
    {
        for (s32 place = 0; place <= TRADE_LINE_PLACE_MAX; ++place)
        {
            const IVec2 spot = trade_get_line_spot((NationType)i, place);

            TEST_CHECK(world_is_standable(&world, spot.x, spot.y, ROOF_FLOOR_NUMBER));
            TEST_CHECK(
                world_find_area(&world, spot.x, spot.y, ROOF_FLOOR_NUMBER) != NULL);
        }

        TEST_CHECK_S32(
            trade_get_line_spot((NationType)i, TRADE_LINE_PLACE_MAX + 5).x,
            trade_get_line_spot((NationType)i, TRADE_LINE_PLACE_MAX).x);
    }
    TEST_TALLY_END();

    const NationType nation = rule_get_judge_nation(&population);
    const Ship *ship = population.ship;

    population.nation_rations[nation] = 0;
    population.nation_water[nation] = 0;

    s32 deal_count = 0;
    s32 most_dealing = 0;
    s32 most_in_line = 0;
    s32 sold = 0;
    s32 last_sale_step = -1;
    s32 closest_sales = TEST_RULING_GAME_STEPS;

    TEST_TALLY_BEGIN();
    for (
        s32 step = 0;
        step < TEST_RULING_GAME_STEPS && ship[nation].phase != SHIP_PHASE_LEAVING;
        ++step)
    {
        action_update(&action, &world, &population);

        s32 dealing = 0;
        s32 in_line = 0;
        s32 seen_places = 0;

        for (s32 i = 0; i < population.agents.count; ++i)
        {
            const Agent *agent = &population.agents.agent[i];

            if (
                !agent_has_tasks(agent) ||
                agent->nation_type != nation ||
                agent->task_count == 0 ||
                agent->task[0].type != TASK_TYPE_OFFER ||
                agent->task[0].phase == 0)
            {
                continue;
            }

            const s32 place = trade_get_line_place(&population, agent, nation);

            ++in_line;
            dealing += agent->task[0].counter > 0;

            TEST_CHECK(place == 0 || agent->task[0].counter == 0);
            TEST_CHECK((seen_places & (1 << place)) == 0);

            seen_places |= 1 << place;
        }

        most_dealing = s32_max(most_dealing, dealing);
        most_in_line = s32_max(most_in_line, in_line);

        const s32 sold_now = (
            SHIP_RATION_STOCK +
            SHIP_WATER_STOCK -
            ship[nation].ration_stock -
            ship[nation].water_stock
        );

        if (ship[nation].phase == SHIP_PHASE_OPEN && sold_now != sold)
        {
            ++deal_count;

            if (last_sale_step >= 0)
            {
                closest_sales = s32_min(closest_sales, step - last_sale_step);
            }

            last_sale_step = step;
        }

        sold = (
            (ship[nation].phase == SHIP_PHASE_OPEN || ship[nation].phase == SHIP_PHASE_LOADING)
            ? sold_now
            : 0
        );
    }
    TEST_TALLY_END();

    TEST_CHECK(deal_count > 1);
    TEST_CHECK_S32(most_dealing, 1);
    TEST_CHECK(most_in_line > 1);
    TEST_CHECK(closest_sales >= TRADE_DEAL_STEPS);

    population_quit(&population);
    world_quit(&world);

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    Agent *line[3];
    s32 line_count = 0;

    for (s32 index = 0; index < population.agents.count && line_count < 3; ++index)
    {
        Agent *agent = &population.agents.agent[index];

        if (agent_has_tasks(agent))
        {
            line[line_count] = agent;
            ++line_count;
        }
    }

    TEST_CHECK_S32(line_count, 3);

    Agent *first = line[0];
    Agent *second = line[1];
    Agent *third = line[2];
    const NationType same = first->nation_type;

    TEST_CHECK_S32(third->nation_type, same);

    for (s32 index = 0; index < 3; ++index)
    {
        task_append(line[index], TASK_TYPE_OFFER, index, 0, ROOF_FLOOR_NUMBER, 0);
        line[index]->task[0].phase = 1;
    }

    TEST_CHECK_S32(trade_get_line_place(&population, first, same), 0);
    TEST_CHECK_S32(trade_get_line_place(&population, second, same), 1);
    TEST_CHECK_S32(trade_get_line_place(&population, third, same), 2);

    first->task_count = 0;

    TEST_CHECK_S32(trade_get_line_place(&population, second, same), 0);
    TEST_CHECK_S32(trade_get_line_place(&population, third, same), 1);

    population_quit(&population);
}

static s32
test_ruling_check_hats(const Population *population)
{
    s32 bare_count = 0;

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < population->agents.count; ++i)
    {
        const Agent *agent = &population->agents.agent[i];
        const Item *worn = equipment_get_worn(agent, EQUIPMENT_SLOT_HEAD);

        if (agent->role == AGENT_ROLE_JUDGE)
        {
            TEST_CHECK(worn != NULL && worn->type == ITEM_TYPE_JUDGE_CROWN);
        }
        else if (agent->specialization < SPECIALIZATION_COUNT)
        {
            TEST_CHECK(
                worn != NULL &&
                worn->type == SPECIALIZATION_HAT[agent->specialization]);
        }
        else
        {
            TEST_CHECK(worn == NULL);
            ++bare_count;
        }
    }
    TEST_TALLY_END();

    return bare_count;
}

static void
test_ruling_specializations(void)
{
    static World world;
    static Population population;
    static Action action;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    world_init(&world);
    test_init_population(&population);
    action_init(&action);

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        s32 total = 0;

        for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
        {
            const s32 count = rule_count_specialization(
                &population,
                (NationType)nation,
                (SpecializationType)kind);

            TEST_CHECK_S32(
                count,
                FOCUS_RECORD[JUDGE_TEMPERAMENT_RECORD[nation].first_focus]
                    .specialization_count[kind]);

            total += count;
        }

        TEST_CHECK_S32(total, INITIAL_POPULATION_SIZE);
        TEST_CHECK_S32(
            rule_count_specialization(&population, (NationType)nation, SPECIALIZATION_NONE),
            0);
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(
        agent_list_find(&population.agents, population.judge_id)->specialization,
        SPECIALIZATION_NONE);

    TEST_CHECK_S32(test_ruling_check_hats(&population), 0);

    const NationType nation = rule_get_judge_nation(&population);
    const s32 economic_start = rule_count_specialization(
        &population,
        nation,
        SPECIALIZATION_ECONOMIC);
    const s32 military_start = rule_count_specialization(
        &population,
        nation,
        SPECIALIZATION_MILITARY);

    TEST_CHECK(!rule_add_specialization(&world, &population, nation, SPECIALIZATION_MILITARY));
    TEST_CHECK_S32(
        rule_count_specialization(&population, nation, SPECIALIZATION_MILITARY),
        military_start);

    TEST_CHECK(rule_remove_specialization(&world, &population, nation, SPECIALIZATION_ECONOMIC));
    TEST_CHECK_S32(
        rule_count_specialization(&population, nation, SPECIALIZATION_ECONOMIC),
        economic_start - 1);
    TEST_CHECK_S32(rule_count_specialization(&population, nation, SPECIALIZATION_NONE), 1);
    TEST_CHECK_S32(test_ruling_check_hats(&population), 1);

    TEST_CHECK(rule_add_specialization(&world, &population, nation, SPECIALIZATION_MILITARY));
    TEST_CHECK_S32(
        rule_count_specialization(&population, nation, SPECIALIZATION_MILITARY),
        military_start + 1);
    TEST_CHECK_S32(rule_count_specialization(&population, nation, SPECIALIZATION_NONE), 0);
    TEST_CHECK_S32(test_ruling_check_hats(&population), 0);

    {
        Agent *judge = agent_list_find(&population.agents, population.judge_id);
        Agent *agent = NULL;

        for (s32 i = 0; i < population.agents.count && agent == NULL; ++i)
        {
            Agent *candidate = &population.agents.agent[i];

            agent = candidate->role == AGENT_ROLE_MEMBER ? candidate : NULL;
        }

        const SpecializationType kept = (SpecializationType)agent->specialization;

        TEST_TALLY_BEGIN();
        for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
        {
            population_set_specialization(&population, agent, (SpecializationType)kind);
            TEST_CHECK_S32(test_ruling_check_hats(&population), 0);
        }
        TEST_TALLY_END();

        population_set_specialization(&population, agent, SPECIALIZATION_NONE);
        population_set_specialization(&population, agent, SPECIALIZATION_NONE);
        TEST_CHECK_S32(test_ruling_check_hats(&population), 1);

        population_set_specialization(&population, agent, kept);

        population_set_specialization(&population, judge, SPECIALIZATION_NONE);
        TEST_CHECK_S32(test_ruling_check_hats(&population), 0);
    }

    while (rule_remove_specialization(&world, &population, nation, SPECIALIZATION_RELIGIOUS))
    {
    }

    TEST_CHECK_S32(rule_count_specialization(&population, nation, SPECIALIZATION_RELIGIOUS), 0);
    TEST_CHECK(!rule_remove_specialization(&world, &population, nation, SPECIALIZATION_RELIGIOUS));
    TEST_CHECK_S32(
        test_ruling_check_hats(&population),
        rule_count_specialization(&population, nation, SPECIALIZATION_NONE));

    population.nation_rations[nation] = 0;
    population.nation_water[nation] = 0;
    population.nation_structure_limit[nation] = 0;

    s32 others_trading = 0;
    s32 others_far_from_home = 0;
    s32 economic_in_line = 0;
    s32 tired_count = 0;
    const IVec3 home = nation_get_home(nation);

    for (s32 i = 0; i < population.agents.count; ++i)
    {
        Agent *agent = &population.agents.agent[i];

        if (agent_has_needs(agent))
        {
            agent->energy = 0.5f;
        }
    }

    for (
        s32 step = 0;
        step < SHIP_FIRST_ARRIVAL_STEPS + 2 * SHIP_ARRIVAL_STAGGER_STEPS + 600;
        ++step)
    {
        action_update(&action, &world, &population);

        for (s32 i = 0; i < population.agents.count; ++i)
        {
            const Agent *agent = &population.agents.agent[i];

            if (!agent_has_tasks(agent) || agent->nation_type != nation)
            {
                continue;
            }

            const int is_offering = (
                agent->task_count > 0 &&
                (
                    agent->task[0].type == TASK_TYPE_OFFER ||
                    agent->task[0].type == TASK_TYPE_TAKE_BLOCK
                )
            );

            if (agent->specialization == SPECIALIZATION_ECONOMIC)
            {
                economic_in_line += is_offering;
            }
            else
            {
                others_trading += is_offering || agent->held_block != BLOCK_TYPE_NONE;
                others_far_from_home += f32_abs(agent->position.y - (f32)home.y) > 40.0f;
            }
        }
    }

    TEST_CHECK(economic_in_line > 0);
    TEST_CHECK_S32(others_trading, 0);
    TEST_CHECK_S32(others_far_from_home, 0);

    for (s32 i = 0; i < population.agents.count; ++i)
    {
        const Agent *agent = &population.agents.agent[i];

        if (
            agent_has_needs(agent) &&
            agent->nation_type == nation &&
            agent->specialization != SPECIALIZATION_ECONOMIC)
        {
            tired_count += agent->energy < 0.5f;
        }
    }

    TEST_CHECK_S32(tired_count, 0);

    while (rule_remove_specialization(&world, &population, nation, SPECIALIZATION_ECONOMIC))
    {
    }

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < population.agents.count; ++i)
    {
        const Agent *agent = &population.agents.agent[i];

        if (agent_has_tasks(agent) && agent->nation_type == nation)
        {
            TEST_CHECK(agent->task_count == 0 || agent->task[0].type != TASK_TYPE_OFFER);
        }
    }
    TEST_TALLY_END();

    population_quit(&population);
    world_quit(&world);
}

static void
test_ruling_ship_warnings(void)
{
    static Population population;
    const Ship *ship = population.ship;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    const NationType nation = rule_get_judge_nation(&population);

    TEST_CHECK_S32(population.message.count, 0);

    s32 sent = 0;
    s32 step = 0;
    s32 docked_step = -1;
    s32 sent_step[3];

    for (s32 i = 0; i < 3; ++i)
    {
        sent_step[i] = -1;
    }

    TEST_TALLY_BEGIN();
    for (step = 0; ship[nation].phase != SHIP_PHASE_LEAVING; ++step)
    {
        const s32 before = population.message.count;

        message_log_update(&population.message);

        const s32 expired = before - population.message.count;

        trade_update_ships(&population);

        if (population.message.count + expired > before)
        {
            const char *text = population.message.message[population.message.count - 1].text;

            TEST_CHECK(sent < 3);

            if (sent < 3)
            {
                sent_step[sent] = step;
                TEST_CHECK(
                    strcmp(
                        text,
                        sent == 0
                            ? "Trading ship 30 seconds away"
                            : sent == 1
                                ? "Trading ship 10 seconds away"
                                : "Trading ship arriving") == 0);
            }

            ++sent;
        }

        if (docked_step < 0 && ship[nation].phase == SHIP_PHASE_UNLOADING)
        {
            docked_step = step;
        }
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(sent, 3);
    TEST_CHECK_S32(sent_step[2], docked_step);
    TEST_CHECK_S32(sent_step[2] - sent_step[0], 30 * (s32)FRAMES_PER_SECOND);
    TEST_CHECK_S32(sent_step[2] - sent_step[1], 10 * (s32)FRAMES_PER_SECOND);

    population_quit(&population);
}

static void
test_ruling_platform_stock(void)
{
    static World world;
    static Population population;
    static Action action;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    world_init(&world);
    test_clear_yard_stock(&world);
    test_init_population(&population);
    action_init(&action);

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < NATION_TYPE_COUNT; ++i)
    {
        const NationType nation = (NationType)i;

        TEST_CHECK_S32(population.nation_components[nation], 0);
        TEST_CHECK_S32(trade_get_pile_value(&world, nation), TEST_RULING_PLATFORM_VALUE);

        population.nation_rations[nation] = 0;
        population.nation_water[nation] = 0;
    }
    TEST_TALLY_END();

    const NationType nation = rule_get_judge_nation(&population);
    const s32 before = population.nation_rations[nation] + population.nation_water[nation];
    const Ship *ship = population.ship;

    for (
        s32 step = 0;
        step < TEST_RULING_GAME_STEPS && ship[nation].phase != SHIP_PHASE_LEAVING;
        ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_S32(ship[nation].phase, SHIP_PHASE_LEAVING);
    TEST_CHECK(
        ship[nation].ration_stock < SHIP_RATION_STOCK ||
        ship[nation].water_stock < SHIP_WATER_STOCK);
    TEST_CHECK(population.nation_rations[nation] + population.nation_water[nation] > before);

    population_quit(&population);
    world_quit(&world);
}

static void
test_ruling_scavenge_floor(void)
{
    static World world;
    static Population population;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    world_init(&world);
    test_init_population(&population);

    const NationType nation = rule_get_judge_nation(&population);

    population.nation_scavenge_floor[nation] = 1;

    s32 lowest_seen = ROOF_FLOOR_NUMBER;

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < population.agents.count; ++i)
    {
        Agent *agent = &population.agents.agent[i];

        if (!agent_has_tasks(agent) || agent->nation_type != nation)
        {
            continue;
        }

        for (s32 attempt = 0; attempt < 64; ++attempt)
        {
            agent->task_count = 0;
            scavenge_plan(&world, &population, agent);

            const s32 floor_number = agent->task[0].floor_number;

            TEST_CHECK(floor_number >= 1 && floor_number < ROOF_FLOOR_NUMBER);

            lowest_seen = s32_min(lowest_seen, floor_number);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(lowest_seen, 1);

    population_quit(&population);
    world_quit(&world);
}

static Agent *
test_ruling_find_agent(Population *population,
                       const NationType nation,
                       const SpecializationType specialization,
                       const int wanted)
{
    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];

        if (
            agent->role == AGENT_ROLE_MEMBER &&
            agent->nation_type == nation &&
            (agent->specialization == (u8)specialization) == wanted)
        {
            return agent;
        }
    }

    return NULL;
}

static void
test_ruling_survival_choice(void)
{
    static Population population;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    const NationType nation = NATION_TYPE_WOLF;
    const FocusRecord *focus = &FOCUS_RECORD[FOCUS_STABILITY];
    Agent *economic = test_ruling_find_agent(&population, nation, SPECIALIZATION_ECONOMIC, true);
    Agent *other = test_ruling_find_agent(&population, nation, SPECIALIZATION_MILITARY, true);
    Agent *religious = test_ruling_find_agent(
        &population,
        nation,
        SPECIALIZATION_RELIGIOUS,
        true);

    TEST_CHECK(
        economic != NULL &&
        other != NULL &&
        religious != NULL);
    TEST_CHECK_S32(population.nation_focus[nation], FOCUS_STABILITY);
    TEST_CHECK_S32(population.nation_agent_count[nation], INITIAL_POPULATION_SIZE);
    TEST_CHECK_S32(population.nation_structure_limit[nation], focus->structure_limit);
    TEST_CHECK_S32(other->activity, ACTIVITY_REST);

    population.nation_rations[nation] = 1000;
    population.nation_water[nation] = 1000;
    population.nation_pile_value[nation] = 1000;
    population.nation_structure_limit[nation] = 0;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_REST);

    population.nation_structure_limit[nation] = focus->structure_limit;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_BUILD);

    population.nation_pile_value[nation] = focus->reserve_per_agent * INITIAL_POPULATION_SIZE - 1;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_SCAVENGE);

    population.nation_yard_is_full[nation] = 1;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_BUILD);
    population.nation_yard_is_full[nation] = 0;

    other->energy = focus->rest_below - 0.01f;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_REST);

    other->energy = focus->rest_until - 0.01f;
    other->activity = ACTIVITY_REST;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_REST);

    other->activity = ACTIVITY_SCAVENGE;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_SCAVENGE);
    other->energy = 1.0f;

    other->food = NEED_CONSUME_BELOW - 0.01f;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_REST);

    population.nation_rations[nation] = 0;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_SCAVENGE);
    other->food = 1.0f;

    population.nation_components[nation] = 100;
    population.ship[nation].phase = SHIP_PHASE_ARRIVING;
    population.ship[nation].steps_left = 10;
    population.ship[nation].ration_stock = SHIP_RATION_STOCK;
    population.ship[nation].water_stock = SHIP_WATER_STOCK;
    TEST_CHECK_S32(survival_choose_activity(&population, economic), ACTIVITY_TRADE);
    TEST_CHECK(survival_choose_activity(&population, other) != ACTIVITY_TRADE);

    population.ship[nation].ration_stock = 0;
    population.ship[nation].water_stock = 0;
    TEST_CHECK(survival_choose_activity(&population, economic) != ACTIVITY_TRADE);

    population.ship[nation].ration_stock = SHIP_RATION_STOCK;
    population.ship[nation].steps_left = SURVIVAL_TRADE_LEAD_STEPS + 1;
    TEST_CHECK(survival_choose_activity(&population, economic) != ACTIVITY_TRADE);

    population.ship[nation].steps_left = 10;
    population.nation_rations[nation] = focus->stock_per_agent * INITIAL_POPULATION_SIZE;
    population.nation_water[nation] = focus->stock_per_agent * INITIAL_POPULATION_SIZE;
    TEST_CHECK(survival_choose_activity(&population, economic) != ACTIVITY_TRADE);

    population.nation_pile_value[nation] = 1000;
    population.nation_devotion[nation] = focus->devotion_aim - 0.1f;
    TEST_CHECK_S32(survival_choose_activity(&population, religious), ACTIVITY_WORSHIP);
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_BUILD);

    population.nation_devotion[nation] = focus->devotion_aim;
    TEST_CHECK(survival_choose_activity(&population, religious) != ACTIVITY_WORSHIP);

    population.nation_focus[nation] = FOCUS_DEVOTION;
    population.nation_devotion[nation] = 0.5f;
    TEST_CHECK_S32(survival_choose_activity(&population, religious), ACTIVITY_WORSHIP);
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_BUILD);

    population.nation_structure_limit[nation] = 0;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_WORSHIP);

    population.nation_focus[nation] = FOCUS_EXPANSION;
    population.nation_structure_limit[nation] = FOCUS_RECORD[FOCUS_EXPANSION].structure_limit;
    population.nation_devotion[nation] = 0.0f;
    TEST_CHECK(survival_choose_activity(&population, religious) != ACTIVITY_WORSHIP);

    other->activity = ACTIVITY_BUILD;
    other->energy = FOCUS_RECORD[FOCUS_STABILITY].rest_below - 0.01f;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_BUILD);

    population.nation_stability[nation] = STABILITY_UNREST - 0.01f;
    other->energy = 1.0f;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_REST);

    other->activity = ACTIVITY_REST;
    other->energy = 0.95f;
    population.nation_stability[nation] = STABILITY_START;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_BUILD);
    population.nation_stability[nation] = STABILITY_UNREST - 0.01f;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_REST);

    population_quit(&population);
}

static void
test_ruling_focus(void)
{
    static Population population;
    World *world = test_get_world();
    const NationType nation = NATION_TYPE_WOLF;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    TEST_CHECK_S32(population.nation_focus[NATION_TYPE_EAGLE], FOCUS_EXPANSION);
    TEST_CHECK_S32(population.nation_focus[NATION_TYPE_LION], FOCUS_DEVOTION);
    TEST_CHECK_S32(population.nation_focus[NATION_TYPE_WOLF], FOCUS_STABILITY);
    TEST_CHECK_F32(population.nation_stability[nation], STABILITY_START, 0.0f);
    TEST_CHECK_F32(population.nation_devotion[nation], DEVOTION_START, 0.0f);

    rule_set_focus(&population, nation, FOCUS_STABILITY);
    TEST_CHECK_F32(population.nation_stability[nation], STABILITY_START, 0.0f);

    rule_set_focus(&population, nation, FOCUS_EXPANSION);
    TEST_CHECK_S32(population.nation_focus[nation], FOCUS_EXPANSION);
    TEST_CHECK_S32(
        population.nation_structure_limit[nation],
        FOCUS_RECORD[FOCUS_EXPANSION].structure_limit);
    TEST_CHECK_F32(
        population.nation_stability[nation],
        STABILITY_START - FOCUS_CHANGE_SHOCK,
        1e-6f);

    TEST_TALLY_BEGIN();
    for (s32 look = 0; look < 2 * INITIAL_POPULATION_SIZE; ++look)
    {
        rule_follow_focus(world, &population, nation);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
    {
        TEST_CHECK_S32(
            rule_count_specialization(&population, nation, (SpecializationType)kind),
            FOCUS_RECORD[FOCUS_EXPANSION].specialization_count[kind]);
    }
    TEST_TALLY_END();

    rule_set_focus(&population, NATION_TYPE_LION, FOCUS_EXPANSION);

    TEST_TALLY_BEGIN();
    for (s32 look = 0; look < 4 * INITIAL_POPULATION_SIZE; ++look)
    {
        judge_update(world, &population, JUDGE_DECISION_STEPS);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
    {
        TEST_CHECK_S32(
            rule_count_specialization(&population, NATION_TYPE_LION, (SpecializationType)kind),
            FOCUS_RECORD[FOCUS_EXPANSION].specialization_count[kind]);
    }
    TEST_TALLY_END();

    {
        static Population other;
        const s32 looks = STEPS_FROM_SECONDS(600) / JUDGE_DECISION_STEPS;

        memset(&other, 0, sizeof(other));
        test_init_population(&other);

        rule_set_focus(&other, NATION_TYPE_BEAR, FOCUS_EXPANSION);
        rule_set_focus(&other, NATION_TYPE_LION, FOCUS_DEVOTION);
        rule_set_focus(&other, NATION_TYPE_WOLF, FOCUS_STABILITY);

        for (s32 i = 0; i < other.agents.count; ++i)
        {
            Agent *agent = &other.agents.agent[i];

            if (agent->role == AGENT_ROLE_MEMBER && agent->nation_type == NATION_TYPE_LION)
            {
                agent->activity = ACTIVITY_WORSHIP;
            }
        }

        const f32 stability_before = other.nation_stability[NATION_TYPE_WOLF];

        TEST_TALLY_BEGIN();
        for (s32 look = 0; look < looks; ++look)
        {
            judge_update(world, &other, JUDGE_DECISION_STEPS);
        }
        TEST_TALLY_END();

        TEST_CHECK(
            other.nation_stability[NATION_TYPE_BEAR] < other.nation_stability[NATION_TYPE_WOLF]);
        TEST_CHECK(other.nation_devotion[NATION_TYPE_BEAR] < DEVOTION_START);
        TEST_CHECK(other.nation_devotion[NATION_TYPE_LION] > DEVOTION_START);
        TEST_CHECK(other.nation_stability[NATION_TYPE_WOLF] > stability_before);

        population_quit(&other);
    }

    population_quit(&population);
}

static void
test_ruling_tribes_survive(void)
{
    static World world;
    static Population population;
    static Action action;
    s32 activity_seen[NATION_TYPE_COUNT][ACTIVITY_COUNT];
    s32 fed_steps[NATION_TYPE_COUNT];
    s32 agent_steps[NATION_TYPE_COUNT];

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    memset(activity_seen, 0, sizeof(activity_seen));
    memset(fed_steps, 0, sizeof(fed_steps));
    memset(agent_steps, 0, sizeof(agent_steps));

    world_init(&world);
    test_init_population(&population);
    action_init(&action);

    for (s32 step = 0; step < TEST_RULING_JUDGE_GAME_STEPS; ++step)
    {
        action_update(&action, &world, &population);

        for (s32 i = 0; i < population.agents.count; ++i)
        {
            const Agent *agent = &population.agents.agent[i];

            if (!agent_has_needs(agent) || agent->role != AGENT_ROLE_MEMBER)
            {
                continue;
            }

            const NationType nation = agent->nation_type;

            ++activity_seen[nation][agent->activity];
            fed_steps[nation] += need_get_strength(
                agent->food,
                agent->water,
                agent->energy) >= 1.0f;
            ++agent_steps[nation];
        }
    }

    s32 projects[NATION_TYPE_COUNT];

    memset(projects, 0, sizeof(projects));

    for (s32 i = 0; i < population.structures.count; ++i)
    {
        ++projects[population.structures.structure[i].nation_type];
    }

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const FocusRecord *focus = &FOCUS_RECORD[population.nation_focus[nation]];

        for (s32 activity = 0; activity < ACTIVITY_COUNT; ++activity)
        {
            TEST_CHECK(
                (activity_seen[nation][activity] > 0) ==
                (activity != ACTIVITY_WORSHIP || focus->devotion_aim > 0.0f));
        }

        TEST_CHECK(fed_steps[nation] * 2 > agent_steps[nation]);
        TEST_CHECK(projects[nation] > 0);
        TEST_CHECK(projects[nation] <= focus->structure_limit);
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(population.nation_focus[NATION_TYPE_EAGLE], FOCUS_EXPANSION);
    TEST_CHECK_S32(population.nation_focus[NATION_TYPE_LION], FOCUS_DEVOTION);
    TEST_CHECK_S32(population.nation_focus[NATION_TYPE_WOLF], FOCUS_STABILITY);
    TEST_CHECK(projects[NATION_TYPE_EAGLE] > projects[NATION_TYPE_WOLF]);

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        if (nation != NATION_TYPE_EAGLE)
        {
            TEST_CHECK(
                population.nation_stability[NATION_TYPE_EAGLE] <
                population.nation_stability[nation]);
            TEST_CHECK(
                population.nation_devotion[NATION_TYPE_EAGLE] < population.nation_devotion[nation]);
        }

        if (nation != NATION_TYPE_LION)
        {
            TEST_CHECK(
                population.nation_devotion[NATION_TYPE_LION] > population.nation_devotion[nation]);
        }
    }
    TEST_TALLY_END();

    population_quit(&population);
    world_quit(&world);
}

void
test_ruling_run(void)
{
    test_ruling_server_blocks();
    test_ruling_needs();
    test_ruling_ships();
    test_ruling_storage();
    test_ruling_trade();
    test_ruling_line();
    test_ruling_specializations();
    test_ruling_ship_warnings();
    test_ruling_platform_stock();
    test_ruling_scavenge_floor();
    test_ruling_survival_choice();
    test_ruling_focus();
    test_ruling_tribes_survive();
}
