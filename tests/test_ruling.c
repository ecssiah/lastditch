// ============================================================================
// File:    tests/test_ruling.c
// Layer:   test
// Purpose: Checks of the tribes' economy and of what their agents decide for
//          themselves: what server blocks are worth, how needs weaken agents, the
//          ships' round, buying and consuming provisions, the split of callings,
//          and tribes that keep themselves going with nobody ruling them.
// ============================================================================

#include "test.h"

#include <string.h>

#include "app/action.h"
#include "app/direction.h"
#include "app/judge.h"
#include "app/need.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/survival.h"
#include "app/trade.h"

// ----------------------------------------------------------------------------
// Constants: ruling test sizes
// Purpose:   Run lengths used by the ruling checks.
// ----------------------------------------------------------------------------
// Simulation steps of the whole-game run: 40 minutes.
#define TEST_RULING_GAME_STEPS STEPS_FROM_SECONDS(2400)
// Length of the game in which the tribes are left to themselves, long enough for them to
// go through their starting stores many times over: 2 hours.
#define TEST_RULING_JUDGE_GAME_STEPS STEPS_FROM_SECONDS(7200)
// Components a nation has on its platform at the start: two stacks of eight blocks.
#define TEST_RULING_PLATFORM_VALUE (8 * 3 + 8 * 5)

// ----------------------------------------------------------------------------
// Function: test_ruling_server_blocks
// Purpose:  Checks that server blocks are worth more and take longer the higher
//           their type, that the same block takes longer deeper down, and that
//           deep floors hold the valuable blocks.
// Params:   none
// Returns:  nothing
// Reads:    SERVER_BLOCK_TABLE, CONTENT_BLOCK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_server_blocks(void)
{
    TEST_TALLY_BEGIN();
    for (s32 row = 1; row < SERVER_BLOCK_COUNT; ++row)
    {
        TEST_CHECK(SERVER_BLOCK_TABLE[row].gather_cost > SERVER_BLOCK_TABLE[row - 1].gather_cost);
        TEST_CHECK(SERVER_BLOCK_TABLE[row].components > SERVER_BLOCK_TABLE[row - 1].components);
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
        SERVER_BLOCK_TABLE[SERVER_BLOCK_COUNT - 1].components);
    TEST_CHECK_S32(block_get_components(BLOCK_TYPE_NONE), 0);
    TEST_CHECK_S32(block_get_components(BLOCK_TYPE_STORAGE), 0);
    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_STORAGE), 0);
    TEST_CHECK(
        world_get_content_level(world_get_height(0)) > world_get_content_level(
            world_get_height(ROOF_FLOOR_NUMBER - 1)));
}

// ----------------------------------------------------------------------------
// Function: test_ruling_needs
// Purpose:  Checks that needs run down and recover with what an agent is doing,
//           that low needs weaken an agent and that resting recovers only on the
//           roof.
// Params:   none
// Returns:  nothing
// Reads:    ACTIVITY_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_needs(void)
{
    static Population population;
    NeedTable *need = &population.need;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    TEST_CHECK_F32(need_get_strength(1.0f, 1.0f, 1.0f), 1.0f, 0.0f);
    TEST_CHECK_F32(need_get_strength(NEED_WEAK_BELOW, 1.0f, 1.0f), 1.0f, 0.0f);
    TEST_CHECK_F32(need_get_strength(0.0f, 1.0f, 1.0f), NEED_STRENGTH_MIN, 0.0001f);
    TEST_CHECK_F32(need_get_strength(1.0f, 0.0f, 1.0f), NEED_STRENGTH_MIN, 0.0001f);
    TEST_CHECK_F32(need_get_strength(1.0f, 1.0f, 0.0f), NEED_STRENGTH_MIN, 0.0001f);
    TEST_CHECK(need_get_strength(NEED_WEAK_BELOW / 2.0f, 1.0f, 1.0f) < 1.0f);

    TEST_CHECK(ACTIVITY_TABLE[ACTIVITY_REST].energy_per_step > 0.0f);
    TEST_CHECK(
        ACTIVITY_TABLE[ACTIVITY_SCAVENGE].energy_per_step <
        ACTIVITY_TABLE[ACTIVITY_BUILD].energy_per_step);
    TEST_CHECK(
        ACTIVITY_TABLE[ACTIVITY_BUILD].energy_per_step <
        ACTIVITY_TABLE[ACTIVITY_TRADE].energy_per_step);
    TEST_CHECK(ACTIVITY_TABLE[ACTIVITY_TRADE].energy_per_step < 0.0f);

    const s32 actor_row = actor_table_find_row(&population.actor, need->actor_id[0]);

    // Scavenging wears an agent out; food and water fall whatever it does.
    population.actor.activity[actor_row] = ACTIVITY_SCAVENGE;

    for (s32 step = 0; step < NEED_SCAVENGE_ENERGY_STEPS; ++step)
    {
        need_update(&population);
    }

    TEST_CHECK_F32(need->energy[0], 0.0f, 0.01f);
    TEST_CHECK(need->food[0] < 1.0f);
    TEST_CHECK(need->water[0] < 1.0f);
    TEST_CHECK_F32(population.actor.strength[actor_row], NEED_STRENGTH_MIN, 0.05f);

    // Nobody recovers away from the roof.
    population.actor.activity[actor_row] = ACTIVITY_REST;
    population.actor.position[AXIS_Z][actor_row] = (f32)world_get_height(0) + 2.0f;
    need->energy[0] = 0.0f;
    need_update(&population);
    TEST_CHECK_F32(need->energy[0], 0.0f, 0.0f);

    // On the roof they do, and on an empty stomach far more slowly.
    population.actor.position[AXIS_Z][actor_row] = (f32)ROOF_Z + 2.0f;
    need->food[0] = 1.0f;
    need->water[0] = 1.0f;
    need_update(&population);
    const f32 fed_gain = need->energy[0];

    need->energy[0] = 0.0f;
    need->food[0] = 0.0f;
    need_update(&population);
    TEST_CHECK(need->energy[0] > 0.0f);
    TEST_CHECK(need->energy[0] < fed_gain);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_ruling_ships
// Purpose:  Checks a ship's round: it restocks, flies in along the tower edge to dock
//           beside its platform, opens its trader's post on the platform and flies out
//           the other way.
// Params:   none
// Returns:  nothing
// Reads:    SHIP_PHASE_STEPS
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_ships(void)
{
    static Population population;
    const ShipTable *ship = &population.ship;
    s32 phase_seen[SHIP_PHASE_COUNT];

    memset(&population, 0, sizeof(population));
    memset(phase_seen, 0, sizeof(phase_seen));
    test_init_population(&population);

    TEST_CHECK_S32(ship->row_count, NATION_TYPE_COUNT);
    TEST_CHECK_S32(SHIP_PHASE_STEPS[SHIP_PHASE_ARRIVING], SHIP_PHASE_STEPS[SHIP_PHASE_LEAVING]);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        TEST_CHECK_S32(ship->phase[row], SHIP_PHASE_AWAY);
        TEST_CHECK_S32(
            ship->steps_left[row],
            SHIP_FIRST_ARRIVAL_STEPS + row * SHIP_ARRIVAL_STAGGER_STEPS);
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

        ++phase_seen[ship->phase[nation]];

        const s32 trader = actor_table_find_row(&population.actor, ship->trader_id[nation]);

        // Depth stays that of the dock throughout: the ship only moves along the edge.
        const f32 ship_dx = ship->position[AXIS_X][nation] - (f32)WORLD_CENTER_S32;
        const f32 ship_dy = ship->position[AXIS_Y][nation] - (f32)WORLD_CENTER_S32;
        const f32 side = ship_dx * along_x + ship_dy * along_y;

        dock_depth = ship_dx * (f32)normal[AXIS_X] + ship_dy * (f32)normal[AXIS_Y];

        TEST_CHECK_F32(dock_depth, TOWER_SIZE / 2 + SHIP_DOCK_DEPTH, 0.001f);
        TEST_CHECK(ship->position[AXIS_Z][nation] >= (f32)ROOF_Z);
        TEST_CHECK(ship->position[AXIS_Z][nation] <= (f32)ROOF_Z + SHIP_FLIGHT_HEIGHT);

        lowest = ship->position[AXIS_Z][nation] < lowest ? ship->position[AXIS_Z][nation] : lowest;

        if (ship->phase[nation] == SHIP_PHASE_ARRIVING)
        {
            arrival_side = side < arrival_side ? side : arrival_side;
        }
        else if (ship->phase[nation] == SHIP_PHASE_LEAVING)
        {
            leaving_side = side > leaving_side ? side : leaving_side;
        }
        else if (ship->phase[nation] != SHIP_PHASE_AWAY)
        {
            TEST_CHECK_F32(side, 0.0f, 0.001f);
            TEST_CHECK_F32(ship->position[AXIS_Z][nation], (f32)ROOF_Z, 0.001f);
        }

        // In flight the trader rides in the hold, standing on the deck.
        if (ship->phase[nation] == SHIP_PHASE_ARRIVING || ship->phase[nation] == SHIP_PHASE_LEAVING)
        {
            TEST_CHECK_F32(
                population.actor.position[AXIS_X][trader],
                ship->position[AXIS_X][nation],
                0.001f);
            TEST_CHECK_F32(
                population.actor.position[AXIS_Y][trader],
                ship->position[AXIS_Y][nation],
                0.001f);
            TEST_CHECK_F32(
                population.actor.position[AXIS_Z][trader],
                ship->position[AXIS_Z][nation] + 1.0f + TRADER_CENTER_HEIGHT,
                0.001f);
        }

        // It starts each walk still in the hold.
        if (
            ship->phase[nation] == SHIP_PHASE_UNLOADING &&
            ship->steps_left[nation] > SHIP_TRADER_WALK_STEPS - 10)
        {
            TEST_CHECK_F32(
                population.actor.position[AXIS_X][trader],
                ship->position[AXIS_X][nation],
                0.001f);
            TEST_CHECK_F32(
                population.actor.position[AXIS_Y][trader],
                ship->position[AXIS_Y][nation],
                0.001f);
        }

        if (ship->phase[nation] == SHIP_PHASE_OPEN)
        {
            const f32 x = population.actor.position[AXIS_X][trader];
            const f32 y = population.actor.position[AXIS_Y][trader];

            TEST_CHECK_S32(trade_steps_until_open(&population, nation), 0);
            TEST_CHECK(x >= (f32)platform.min.x && x < (f32)platform.max.x);
            TEST_CHECK(y >= (f32)platform.min.y && y < (f32)platform.max.y);
            TEST_CHECK_F32(
                population.actor.position[AXIS_Z][trader],
                (f32)(ROOF_Z + 1) + TRADER_CENTER_HEIGHT,
                0.001f);
            TEST_CHECK_S32(ship->ration_stock[nation], SHIP_RATION_STOCK);
            TEST_CHECK_S32(ship->water_stock[nation], SHIP_WATER_STOCK);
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

    // It comes in past one corner of the tower and leaves past the other, and its cargo
    // door, 4 cells from its center, stops at the edge of the platform.
    TEST_CHECK(arrival_side < -(f32)TOWER_SIZE / 2.0f);
    TEST_CHECK(leaving_side > (f32)TOWER_SIZE / 2.0f);
    TEST_CHECK_F32(lowest, (f32)ROOF_Z, 0.001f);
    TEST_CHECK_S32(SHIP_DOCK_DEPTH - 4, PLATFORM_SIZE_Y);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_ruling_storage
// Purpose:  Checks that every nation has its one storage block on its temple floor,
//           reachable from the side and clear of its stash spots.
// Params:   none
// Returns:  nothing
// Reads:    the shared world fixture
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_storage(void)
{
    const World *world = test_get_world();

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        const NationType nation = (NationType)row;
        const IVec3 storage = nation_get_storage_cell(nation);
        const IBounds2 temple = nation_get_temple_bounds(nation);
        s32 open_side_count = 0;

        TEST_CHECK_S32(
            world_get_block_type(world, storage.x, storage.y, storage.z),
            BLOCK_TYPE_STORAGE);
        // The temple is holy ground, so the store stands out in the yard behind it.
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

// ----------------------------------------------------------------------------
// Function: test_ruling_trade
// Purpose:  Runs the player's nation through one visit of its ship with an empty
//           store and one rich pile, so that its economic agents go to the trader
//           of their own accord: they carry blocks out, the trader credits their
//           components and sells provisions, and nothing is created or lost along
//           the way. Hungry agents then rest and consume from the store.
// Params:   none
// Returns:  nothing
// Reads:    WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_trade(void)
{
    static World world;
    static Population population;
    static Action action;
    NeedTable *need = &population.need;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    world_init(&world);
    // These checks count only the pile they make, so the yards' starting stock goes.
    test_clear_yard_stock(&world);
    test_init_population(&population);
    action_init(&action);

    const NationType nation = rule_get_judge_nation(&population);
    const ShipTable *ship = &population.ship;

    // All of them work the trade, and the pile is rich enough that nobody needs to
    // scavenge. Nobody builds, so no block goes into a building, and the store
    // starts empty, so the agents trade until they have filled it.
    population.nation_structure_limit[nation] = 0;
    population.nation_rations[nation] = 0;
    population.nation_water[nation] = 0;

    for (s32 row = 0; row < population.actor.row_count; ++row)
    {
        if (population.actor.actor_type[row] == ACTOR_TYPE_AGENT)
        {
            population.actor.specialization[row] = (u8)SPECIALIZATION_ECONOMIC;
        }
    }

    // Six valuable blocks in the backmost pile.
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
            FOCUS_TABLE[population.nation_focus[nation]].reserve_per_agent *
            INITIAL_POPULATION_SIZE +
            SHIP_RATION_STOCK * TRADE_PRICE_RATION +
            SHIP_WATER_STOCK * TRADE_PRICE_WATER
        ));

    s32 was_open = false;
    s32 traded = false;
    s32 step = 0;

    // One whole visit, ending as the ship flies off.
    for (
        step = 0;
        step < TEST_RULING_GAME_STEPS && ship->phase[nation] != SHIP_PHASE_LEAVING;
        ++step)
    {
        action_update(&action, &world, &population);

        was_open = was_open || ship->phase[nation] == SHIP_PHASE_OPEN;

        for (s32 row = 0; row < population.actor.row_count; ++row)
        {
            traded = traded || population.actor.activity[row] == ACTIVITY_TRADE;
        }
    }

    TEST_CHECK(was_open);
    TEST_CHECK(traded);
    TEST_CHECK_S32(ship->phase[nation], SHIP_PHASE_LEAVING);

    // Nothing is created or lost along the way. Nobody is hungry yet, so nobody eats and every
    // provision the ship sold is in the store or being carried there. Every component
    // that left the piles is in hand, in credit or paid for those provisions.
    const s32 sold_rations = SHIP_RATION_STOCK - ship->ration_stock[nation];
    const s32 sold_water = SHIP_WATER_STOCK - ship->water_stock[nation];
    s32 carried_rations = 0;
    s32 carried_water = 0;
    s32 held_value = 0;

    for (s32 row = 0; row < population.inventory.row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(
            &population.actor,
            population.inventory.actor_id[row]);

        if (population.actor.nation_type[actor_row] != nation)
        {
            continue;
        }

        held_value += block_get_components(population.actor.held_block[actor_row]);

        for (s32 index = 0; index < population.inventory.item_count[row]; ++index)
        {
            const Item *item = &population.inventory.item[row * INVENTORY_CAPACITY + index];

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

    // Hungry agents go home to eat from the store, and nothing else moves it.
    for (s32 row = 0; row < need->row_count; ++row)
    {
        need->food[row] = 0.1f;
        need->water[row] = 0.1f;
    }

    const s32 rations_stored = population.nation_rations[nation] + carried_rations;
    const s32 water_stored = population.nation_water[nation] + carried_water;

    TEST_CHECK(rations_stored > 0 && water_stored > 0);

    // Long enough for weak agents to walk back and put away what they hold.
    for (step = 0; step < STEPS_FROM_SECONDS(120); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(population.nation_rations[nation] < rations_stored);
    TEST_CHECK(population.nation_water[nation] < water_stored);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < need->row_count; ++row)
    {
        const s32 need_actor_row = actor_table_find_row(&population.actor, need->actor_id[row]);

        if (population.actor.nation_type[need_actor_row] == nation)
        {
            TEST_CHECK(need->food[row] > 0.2f);
            TEST_CHECK(need->water[row] > 0.2f);
        }
    }
    TEST_TALLY_END();

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_ruling_line
// Purpose:  Checks the trader's line. Every place stands on walkable ground in a straight
//           line from the trader. Running a visit, the trader never deals with two
//           agents at once, each deal takes its full time, agents wait at their places,
//           and those behind move up when someone leaves, whatever the reason.
// Params:   none
// Returns:  nothing
// Reads:    WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_line(void)
{
    static World world;
    static Population population;
    static Action action;
    TaskTable *tasks = &population.tasks;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    world_init(&world);
    test_init_population(&population);
    action_init(&action);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        for (s32 place = 0; place <= TRADE_LINE_PLACE_MAX; ++place)
        {
            const IVec2 spot = trade_get_line_spot((NationType)row, place);

            TEST_CHECK(world_is_standable(&world, spot.x, spot.y, ROOF_FLOOR_NUMBER));
            TEST_CHECK(
                world_find_area(&world, spot.x, spot.y, ROOF_FLOOR_NUMBER) != TABLE_ROW_NONE);
        }

        TEST_CHECK_S32(
            trade_get_line_spot((NationType)row, TRADE_LINE_PLACE_MAX + 5).x,
            trade_get_line_spot((NationType)row, TRADE_LINE_PLACE_MAX).x);
    }
    TEST_TALLY_END();

    const NationType nation = rule_get_judge_nation(&population);
    const ShipTable *ship = &population.ship;

    // An empty store sends the economic agents to the trader.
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
        step < TEST_RULING_GAME_STEPS && ship->phase[nation] != SHIP_PHASE_LEAVING;
        ++step)
    {
        action_update(&action, &world, &population);

        s32 dealing = 0;
        s32 in_line = 0;
        s32 seen_places = 0;

        for (s32 row = 0; row < tasks->row_count; ++row)
        {
            const s32 offset = row * TASK_CAPACITY;

            const s32 task_actor_row = actor_table_find_row(
                &population.actor,
                tasks->actor_id[row]);

            if (
                population.actor.nation_type[task_actor_row] != nation ||
                tasks->task_count[row] == 0 ||
                tasks->type[offset] != TASK_TYPE_OFFER ||
                tasks->phase[offset] == 0)
            {
                continue;
            }

            const s32 place = trade_get_line_place(&population, row, nation);

            ++in_line;
            dealing += tasks->counter[offset] > 0;

            // Only the front deals, and no two share a place.
            TEST_CHECK(place == 0 || tasks->counter[offset] == 0);
            TEST_CHECK((seen_places & (1 << place)) == 0);

            seen_places |= 1 << place;
        }

        most_dealing = s32_max(most_dealing, dealing);
        most_in_line = s32_max(most_in_line, in_line);

        const s32 sold_now = (
            SHIP_RATION_STOCK +
            SHIP_WATER_STOCK -
            ship->ration_stock[nation] -
            ship->water_stock[nation]
        );

        if (ship->phase[nation] == SHIP_PHASE_OPEN && sold_now != sold)
        {
            ++deal_count;

            if (last_sale_step >= 0)
            {
                closest_sales = s32_min(closest_sales, step - last_sale_step);
            }

            last_sale_step = step;
        }

        sold = (
            (ship->phase[nation] == SHIP_PHASE_OPEN || ship->phase[nation] == SHIP_PHASE_LOADING)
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

    // Leaving the line, for any reason, moves up everyone behind.
    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    const s32 first = 0;
    const s32 second = 1;
    const s32 third = 2;
    const NationType same = population.actor.nation_type[
        actor_table_find_row(&population.actor, tasks->actor_id[first])
    ];

    TEST_CHECK_S32(
        population.actor.nation_type[
            actor_table_find_row(&population.actor, tasks->actor_id[third])
        ],
        same);

    for (s32 row = first; row <= third; ++row)
    {
        task_table_append(tasks, row, TASK_TYPE_OFFER, row, 0, ROOF_FLOOR_NUMBER, 0);
        tasks->phase[row * TASK_CAPACITY] = 1;
    }

    TEST_CHECK_S32(trade_get_line_place(&population, first, same), 0);
    TEST_CHECK_S32(trade_get_line_place(&population, second, same), 1);
    TEST_CHECK_S32(trade_get_line_place(&population, third, same), 2);

    tasks->task_count[first] = 0;

    TEST_CHECK_S32(trade_get_line_place(&population, second, same), 0);
    TEST_CHECK_S32(trade_get_line_place(&population, third, same), 1);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_ruling_check_hats
// Purpose:  Checks that what every actor wears on its head shows what it is: each
//           judge its nation's crown, each agent the hat of its class, and an agent
//           with no class nothing.
// Params:   population - population database
// Returns:  The number of agents with no class.
// Reads:    population.actor, population.equipment, SPECIALIZATION_HAT
// Writes:   the check counters
// ----------------------------------------------------------------------------
static s32
test_ruling_check_hats(const Population *population)
{
    const ActorTable *actor = &population->actor;
    s32 bare_count = 0;

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < actor->row_count; ++row)
    {
        const s32 equipment_row = equipment_table_find_row(
            &population->equipment,
            actor->actor_id[row]);
        const Item *worn = equipment_table_get_worn(
            &population->equipment,
            equipment_row,
            EQUIPMENT_SLOT_HEAD);

        if (actor->actor_type[row] == ACTOR_TYPE_JUDGE)
        {
            TEST_CHECK(worn != NULL && worn->type == ITEM_TYPE_JUDGE_CROWN);
        }
        else if (actor->specialization[row] < SPECIALIZATION_COUNT)
        {
            TEST_CHECK(
                worn != NULL &&
                worn->type == SPECIALIZATION_HAT[actor->specialization[row]]);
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

// ----------------------------------------------------------------------------
// Function: test_ruling_specializations
// Purpose:  Checks the split of a nation's agents: it starts as the judge's temperament
//           says, and can be changed one agent at a time, with no agent lost. With the
//           store short only economic agents go to the trader. The others, with
//           nothing else to do, rest, and recover as they do. Someone removed from the
//           line gives up its place at once.
// Params:   none
// Returns:  nothing
// Reads:    JUDGE_TEMPERAMENT_TABLE, WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_specializations(void)
{
    static World world;
    static Population population;
    static Action action;
    const ActorTable *actor = &population.actor;
    TaskTable *tasks = &population.tasks;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    world_init(&world);
    test_init_population(&population);
    action_init(&action);

    TEST_TALLY_BEGIN();
    // Every nation starts fully assigned, as its judge's temperament says, and a judge
    // itself has no calling.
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
                FOCUS_TABLE[JUDGE_TEMPERAMENT_TABLE[nation].first_focus]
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
        actor->specialization[actor_table_find_row(actor, population.judge_id)],
        SPECIALIZATION_NONE);

    // Each starts in the hat of its class.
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

    // A specialization can only be given to someone unassigned.
    TEST_CHECK(!rule_add_specialization(&world, &population, nation, SPECIALIZATION_MILITARY));
    TEST_CHECK_S32(
        rule_count_specialization(&population, nation, SPECIALIZATION_MILITARY),
        military_start);

    // A change of class changes the hat: the merchant's cap comes off the agent
    // made unassigned, and a military cap goes on it once it is given that class.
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

    // Setting a class directly does the same, and taking a judge's class away
    // leaves its crown on.
    {
        const s32 judge_row = actor_table_find_row(actor, population.judge_id);
        s32 agent_row = TABLE_ROW_NONE;

        for (s32 row = 0; row < actor->row_count && agent_row == TABLE_ROW_NONE; ++row)
        {
            agent_row = actor->actor_type[row] == ACTOR_TYPE_AGENT ? row : TABLE_ROW_NONE;
        }

        const SpecializationType kept = (SpecializationType)actor->specialization[agent_row];

        TEST_TALLY_BEGIN();
        for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
        {
            population_set_specialization(&population, agent_row, (SpecializationType)kind);
            TEST_CHECK_S32(test_ruling_check_hats(&population), 0);
        }
        TEST_TALLY_END();

        population_set_specialization(&population, agent_row, SPECIALIZATION_NONE);
        population_set_specialization(&population, agent_row, SPECIALIZATION_NONE);
        TEST_CHECK_S32(test_ruling_check_hats(&population), 1);

        population_set_specialization(&population, agent_row, kept);

        population_set_specialization(&population, judge_row, SPECIALIZATION_NONE);
        TEST_CHECK_S32(test_ruling_check_hats(&population), 0);
    }

    // None can be taken from a specialization nobody has.
    while (rule_remove_specialization(&world, &population, nation, SPECIALIZATION_RELIGIOUS))
    {
    }

    TEST_CHECK_S32(rule_count_specialization(&population, nation, SPECIALIZATION_RELIGIOUS), 0);
    TEST_CHECK(!rule_remove_specialization(&world, &population, nation, SPECIALIZATION_RELIGIOUS));
    TEST_CHECK_S32(
        test_ruling_check_hats(&population),
        rule_count_specialization(&population, nation, SPECIALIZATION_NONE));

    // With the store empty, only the economic agents ever touch a block or join the
    // line. The stocked yard spares the rest from scavenging, and with nothing to
    // build they stay near home and recover.
    population.nation_rations[nation] = 0;
    population.nation_water[nation] = 0;
    population.nation_structure_limit[nation] = 0;

    s32 others_trading = 0;
    s32 others_far_from_home = 0;
    s32 economic_in_line = 0;
    s32 tired_count = 0;
    const IVec3 home = nation_get_home(nation);

    for (s32 row = 0; row < population.need.row_count; ++row)
    {
        population.need.energy[row] = 0.5f;
    }

    for (
        s32 step = 0;
        step < SHIP_FIRST_ARRIVAL_STEPS + 2 * SHIP_ARRIVAL_STAGGER_STEPS + 600;
        ++step)
    {
        action_update(&action, &world, &population);

        for (s32 row = 0; row < tasks->row_count; ++row)
        {
            const s32 actor_row = actor_table_find_row(actor, tasks->actor_id[row]);

            if (actor->nation_type[actor_row] != nation)
            {
                continue;
            }

            const int is_offering = (
                tasks->task_count[row] > 0 &&
                (
                    tasks->type[row * TASK_CAPACITY] == TASK_TYPE_OFFER ||
                    tasks->type[row * TASK_CAPACITY] == TASK_TYPE_TAKE_BLOCK
                )
            );

            if (actor->specialization[actor_row] == SPECIALIZATION_ECONOMIC)
            {
                economic_in_line += is_offering;
            }
            else
            {
                others_trading += is_offering || actor->held_block[actor_row] != BLOCK_TYPE_NONE;
                others_far_from_home += (
                    f32_abs(actor->position[AXIS_Y][actor_row] - (f32)home.y) > 40.0f
                );
            }
        }
    }

    TEST_CHECK(economic_in_line > 0);
    TEST_CHECK_S32(others_trading, 0);
    TEST_CHECK_S32(others_far_from_home, 0);

    for (s32 row = 0; row < population.need.row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, population.need.actor_id[row]);

        if (
            actor->nation_type[actor_row] == nation &&
            actor->specialization[actor_row] != SPECIALIZATION_ECONOMIC)
        {
            tired_count += population.need.energy[row] < 0.5f;
        }
    }

    TEST_CHECK_S32(tired_count, 0);

    // With nobody economic, nobody is left in line at all.
    while (rule_remove_specialization(&world, &population, nation, SPECIALIZATION_ECONOMIC))
    {
    }

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < tasks->row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, tasks->actor_id[row]);

        if (actor->nation_type[actor_row] == nation)
        {
            TEST_CHECK(
                tasks->task_count[row] == 0 ||
                tasks->type[row * TASK_CAPACITY] != TASK_TYPE_OFFER);
        }
    }
    TEST_TALLY_END();

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_ruling_ship_warnings
// Purpose:  Checks that the player is warned of its own nation's ship, three times on
//           each visit and no other nation's: at 30 and 10 seconds from docking, and
//           as it docks.
// Params:   none
// Returns:  nothing
// Reads:    SHIP_PHASE_STEPS
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_ship_warnings(void)
{
    static Population population;
    const ShipTable *ship = &population.ship;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    const NationType nation = rule_get_judge_nation(&population);

    TEST_CHECK_S32(population.message.row_count, 0);

    s32 sent = 0;
    s32 step = 0;
    s32 docked_step = -1;
    s32 sent_step[3];

    for (s32 row = 0; row < 3; ++row)
    {
        sent_step[row] = -1;
    }

    TEST_TALLY_BEGIN();
    // Up to the first departure, when the first visit is over.
    for (step = 0; ship->phase[nation] != SHIP_PHASE_LEAVING; ++step)
    {
        const s32 before = population.message.row_count;

        message_table_update(&population.message);

        const s32 expired = before - population.message.row_count;

        trade_update_ships(&population);

        if (population.message.row_count + expired > before)
        {
            const char *text = population.message.text[population.message.row_count - 1];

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

        if (docked_step < 0 && ship->phase[nation] == SHIP_PHASE_UNLOADING)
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

// ----------------------------------------------------------------------------
// Function: test_ruling_platform_stock
// Purpose:  Checks that a nation with an empty store and nothing but what its
//           platform starts with can trade straight away: its economic agents take
//           blocks from that stock to its first ship, with no credit and no piles,
//           and the ship sells to it.
// Params:   none
// Returns:  nothing
// Reads:    WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_platform_stock(void)
{
    static World world;
    static Population population;
    static Action action;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    world_init(&world);
    // The stock in the yards would be traded too; these checks follow the platform's.
    test_clear_yard_stock(&world);
    test_init_population(&population);
    action_init(&action);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        const NationType nation = (NationType)row;

        TEST_CHECK_S32(population.nation_components[nation], 0);
        TEST_CHECK_S32(trade_get_pile_value(&world, nation), TEST_RULING_PLATFORM_VALUE);

        population.nation_rations[nation] = 0;
        population.nation_water[nation] = 0;
    }
    TEST_TALLY_END();

    const NationType nation = rule_get_judge_nation(&population);
    const s32 before = population.nation_rations[nation] + population.nation_water[nation];
    const ShipTable *ship = &population.ship;

    for (
        s32 step = 0;
        step < TEST_RULING_GAME_STEPS && ship->phase[nation] != SHIP_PHASE_LEAVING;
        ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_S32(ship->phase[nation], SHIP_PHASE_LEAVING);
    TEST_CHECK(
        ship->ration_stock[nation] < SHIP_RATION_STOCK ||
        ship->water_stock[nation] < SHIP_WATER_STOCK);
    TEST_CHECK(population.nation_rations[nation] + population.nation_water[nation] > before);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_ruling_scavenge_floor
// Purpose:  Checks that scavenging agents choose floors down to their nation's
//           lowest floor and no deeper.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_scavenge_floor(void)
{
    static World world;
    static Population population;
    TaskTable *tasks = &population.tasks;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    world_init(&world);
    test_init_population(&population);

    const NationType nation = rule_get_judge_nation(&population);

    population.nation_scavenge_floor[nation] = 1;

    s32 lowest_seen = ROOF_FLOOR_NUMBER;

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < tasks->row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(&population.actor, tasks->actor_id[row]);

        if (population.actor.nation_type[actor_row] != nation)
        {
            continue;
        }

        for (s32 attempt = 0; attempt < 64; ++attempt)
        {
            tasks->task_count[row] = 0;
            scavenge_plan(&world, &population, row, actor_row);

            const s32 floor_number = tasks->floor_number[row * TASK_CAPACITY];

            TEST_CHECK(floor_number >= 1 && floor_number < ROOF_FLOOR_NUMBER);

            lowest_seen = s32_min(lowest_seen, floor_number);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(lowest_seen, 1);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_ruling_find_agent
// Purpose:  Finds the first agent of a nation with or without a specialization.
// Params:   population     - population database
//           nation         - nation to look in
//           specialization - specialization to look for
//           wanted         - true for an agent with it, false for one without
// Returns:  The row of the agent in the actor table, or TABLE_ROW_NONE.
// Reads:    actor.actor_type, actor.nation_type, actor.specialization
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
test_ruling_find_agent(const Population *population,
                       const NationType nation,
                       const SpecializationType specialization,
                       const int wanted)
{
    const ActorTable *actor = &population->actor;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (actor->actor_type[row] == ACTOR_TYPE_AGENT && actor->nation_type[row] == nation &&
            (actor->specialization[row] == (u8)specialization) == wanted)
        {
            return row;
        }
    }

    return TABLE_ROW_NONE;
}

// ----------------------------------------------------------------------------
// Function: test_ruling_survival_choice
// Purpose:  Checks what an agent decides for itself in clear cases.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_survival_choice(void)
{
    static Population population;
    ActorTable *actor = &population.actor;
    NeedTable *need = &population.need;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    // The Wolf starts under Stability.
    const NationType nation = NATION_TYPE_WOLF;
    const FocusRecord *focus = &FOCUS_TABLE[FOCUS_STABILITY];
    const s32 economic = test_ruling_find_agent(&population, nation, SPECIALIZATION_ECONOMIC, true);
    const s32 other = test_ruling_find_agent(&population, nation, SPECIALIZATION_MILITARY, true);
    const s32 religious = test_ruling_find_agent(
        &population,
        nation,
        SPECIALIZATION_RELIGIOUS,
        true);
    const s32 need_row = need_table_find_row(need, actor->actor_id[other]);

    TEST_CHECK(
        economic != TABLE_ROW_NONE &&
        other != TABLE_ROW_NONE &&
        religious != TABLE_ROW_NONE);
    TEST_CHECK_S32(population.nation_focus[nation], FOCUS_STABILITY);
    TEST_CHECK_S32(population.nation_agent_count[nation], INITIAL_POPULATION_SIZE);
    TEST_CHECK_S32(population.nation_structure_limit[nation], focus->structure_limit);
    TEST_CHECK_S32(actor->activity[other], ACTIVITY_REST);

    // Well, with a full store, a rich yard and nothing to build: rest.
    population.nation_rations[nation] = 1000;
    population.nation_water[nation] = 1000;
    population.nation_pile_value[nation] = 1000;
    population.nation_structure_limit[nation] = 0;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_REST);

    // A shelter still to build: build.
    population.nation_structure_limit[nation] = focus->structure_limit;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_BUILD);

    // Short of what it takes to keep buying: scavenge, unless the yard is full.
    population.nation_pile_value[nation] = focus->reserve_per_agent * INITIAL_POPULATION_SIZE - 1;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_SCAVENGE);

    population.nation_yard_is_full[nation] = 1;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_BUILD);
    population.nation_yard_is_full[nation] = 0;

    // Worn out: home, and once resting, it stays until rested.
    need->energy[need_row] = focus->rest_below - 0.01f;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_REST);

    need->energy[need_row] = focus->rest_until - 0.01f;
    actor->activity[other] = ACTIVITY_REST;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_REST);

    actor->activity[other] = ACTIVITY_SCAVENGE;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_SCAVENGE);
    need->energy[need_row] = 1.0f;

    // Hungry with a store: home to eat. With nothing to eat, resting will not help.
    need->food[need_row] = NEED_CONSUME_BELOW - 0.01f;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_REST);

    population.nation_rations[nation] = 0;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_SCAVENGE);
    need->food[need_row] = 1.0f;

    // A short store, something to pay with and the ship about to open: the economic
    // agent trades, and nobody else does.
    population.nation_components[nation] = 100;
    population.ship.phase[nation] = SHIP_PHASE_ARRIVING;
    population.ship.steps_left[nation] = 10;
    population.ship.ration_stock[nation] = SHIP_RATION_STOCK;
    population.ship.water_stock[nation] = SHIP_WATER_STOCK;
    TEST_CHECK_S32(survival_choose_activity(&population, economic), ACTIVITY_TRADE);
    TEST_CHECK(survival_choose_activity(&population, other) != ACTIVITY_TRADE);

    // A sold out ship has nothing to come for.
    population.ship.ration_stock[nation] = 0;
    population.ship.water_stock[nation] = 0;
    TEST_CHECK(survival_choose_activity(&population, economic) != ACTIVITY_TRADE);

    // Nor has one that opens long after the agent would get there.
    population.ship.ration_stock[nation] = SHIP_RATION_STOCK;
    population.ship.steps_left[nation] = SURVIVAL_TRADE_LEAD_STEPS + 1;
    TEST_CHECK(survival_choose_activity(&population, economic) != ACTIVITY_TRADE);

    // A full store needs nothing from the ship.
    population.ship.steps_left[nation] = 10;
    population.nation_rations[nation] = focus->stock_per_agent * INITIAL_POPULATION_SIZE;
    population.nation_water[nation] = focus->stock_per_agent * INITIAL_POPULATION_SIZE;
    TEST_CHECK(survival_choose_activity(&population, economic) != ACTIVITY_TRADE);

    // Faith short of the focus's aim: the religious worship, and the rest build.
    population.nation_pile_value[nation] = 1000;
    population.nation_devotion[nation] = focus->devotion_aim - 0.1f;
    TEST_CHECK_S32(survival_choose_activity(&population, religious), ACTIVITY_WORSHIP);
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_BUILD);

    population.nation_devotion[nation] = focus->devotion_aim;
    TEST_CHECK(survival_choose_activity(&population, religious) != ACTIVITY_WORSHIP);

    // Under Devotion everyone worships once there is nothing to build, and the
    // religious before building.
    population.nation_focus[nation] = FOCUS_DEVOTION;
    population.nation_devotion[nation] = 0.5f;
    TEST_CHECK_S32(survival_choose_activity(&population, religious), ACTIVITY_WORSHIP);
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_BUILD);

    population.nation_structure_limit[nation] = 0;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_WORSHIP);

    // Under Expansion nobody worships, and agents work on when more tired.
    population.nation_focus[nation] = FOCUS_EXPANSION;
    population.nation_structure_limit[nation] = FOCUS_TABLE[FOCUS_EXPANSION].structure_limit;
    population.nation_devotion[nation] = 0.0f;
    TEST_CHECK(survival_choose_activity(&population, religious) != ACTIVITY_WORSHIP);

    actor->activity[other] = ACTIVITY_BUILD;
    need->energy[need_row] = FOCUS_TABLE[FOCUS_STABILITY].rest_below - 0.01f;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_BUILD);

    // A people in unrest builds nothing, and rests until fully rested.
    population.nation_stability[nation] = STABILITY_UNREST - 0.01f;
    need->energy[need_row] = 1.0f;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_REST);

    actor->activity[other] = ACTIVITY_REST;
    need->energy[need_row] = 0.95f;
    population.nation_stability[nation] = STABILITY_START;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_BUILD);
    population.nation_stability[nation] = STABILITY_UNREST - 0.01f;
    TEST_CHECK_S32(survival_choose_activity(&population, other), ACTIVITY_REST);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_ruling_focus
// Purpose:  Checks the focus: giving one sets its levers and shocks stability, giving
//           the same again does nothing; every tribe, the player's too, brings its split of
//           callings round to its focus's one agent at a time; and each focus moves
//           stability and devotion its own way.
// Params:   none
// Returns:  nothing
// Reads:    FOCUS_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_focus(void)
{
    static Population population;
    World *world = test_get_world();
    const NationType nation = NATION_TYPE_WOLF;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    // The other judges each start under a focus of their own.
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
        FOCUS_TABLE[FOCUS_EXPANSION].structure_limit);
    TEST_CHECK_F32(
        population.nation_stability[nation],
        STABILITY_START - FOCUS_CHANGE_SHOCK,
        1e-6f);

    // A judge ruling by itself moves its split to Expansion's.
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
            FOCUS_TABLE[FOCUS_EXPANSION].specialization_count[kind]);
    }
    TEST_TALLY_END();

    // The player's tribe spreads itself the same way: no one sets the split but the
    // focus, so after a change of focus the looks bring it to the new split.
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
            FOCUS_TABLE[FOCUS_EXPANSION].specialization_count[kind]);
    }
    TEST_TALLY_END();

    // Ten minutes of looks: Expansion wears stability and devotion down, Stability
    // holds stability up, and Devotion, with its agents at worship, raises devotion.
    {
        static Population other;
        const s32 looks = STEPS_FROM_SECONDS(600) / JUDGE_DECISION_STEPS;

        memset(&other, 0, sizeof(other));
        test_init_population(&other);

        rule_set_focus(&other, NATION_TYPE_BEAR, FOCUS_EXPANSION);
        rule_set_focus(&other, NATION_TYPE_LION, FOCUS_DEVOTION);
        rule_set_focus(&other, NATION_TYPE_WOLF, FOCUS_STABILITY);

        for (s32 row = 0; row < other.actor.row_count; ++row)
        {
            if (
                other.actor.actor_type[row] == ACTOR_TYPE_AGENT &&
                other.actor.nation_type[row] == NATION_TYPE_LION)
            {
                other.actor.activity[row] = ACTIVITY_WORSHIP;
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

// ----------------------------------------------------------------------------
// Function: test_ruling_tribes_survive
// Purpose:  Runs the whole game with every tribe under the focus its judge starts
//           with, the player's included, and no one changing anything. Every tribe
//           must rest, scavenge, trade and build, worship unless its focus aims for
//           no devotion, keep itself well most of the time and build no more than
//           its focus allows; and each focus must show: the expanding tribe builds
//           the most and is the least settled and least devout, the devoted one the
//           most devout.
// Params:   none
// Returns:  nothing
// Reads:    WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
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

        for (s32 row = 0; row < population.need.row_count; ++row)
        {
            const s32 actor_row = actor_table_find_row(
                &population.actor,
                population.need.actor_id[row]);
            const NationType nation = population.actor.nation_type[actor_row];

            if (population.actor.actor_type[actor_row] != ACTOR_TYPE_AGENT)
            {
                continue;
            }

            ++activity_seen[nation][population.actor.activity[actor_row]];
            fed_steps[nation] += need_get_strength(
                population.need.food[row],
                population.need.water[row],
                population.need.energy[row]) >= 1.0f;
            ++agent_steps[nation];
        }
    }

    s32 projects[NATION_TYPE_COUNT];

    memset(projects, 0, sizeof(projects));

    for (s32 row = 0; row < population.structure.row_count; ++row)
    {
        ++projects[population.structure.nation_type[row]];
    }

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const FocusRecord *focus = &FOCUS_TABLE[population.nation_focus[nation]];

        // Every tribe rests, scavenges, trades and builds; it worships only under a
        // focus that aims for any devotion.
        for (s32 activity = 0; activity < ACTIVITY_COUNT; ++activity)
        {
            TEST_CHECK(
                (activity_seen[nation][activity] > 0) ==
                (activity != ACTIVITY_WORSHIP || focus->devotion_aim > 0.0f));
        }

        // A tribe on its own stays well most of the time, and builds no more than its
        // focus allows.
        TEST_CHECK(fed_steps[nation] * 2 > agent_steps[nation]);
        TEST_CHECK(projects[nation] > 0);
        TEST_CHECK(projects[nation] <= focus->structure_limit);
    }
    TEST_TALLY_END();

    // Each focus shows in the end: the Eagle, expanding, has built the most and is the
    // least settled and least devout; the Lion, devoted, is the most devout.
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

// Documented in tests/test.h.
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
