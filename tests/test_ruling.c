// ============================================================================
// File:    tests/test_ruling.c
// Layer:   test
// Purpose: Checks of the ruling system: what server blocks are worth, how needs
//          weaken agents, the ships' round, the rules that buy and consume
//          provisions, and judges that rule for themselves.
// ============================================================================

#include "test.h"

#include <string.h>

#include "app/action.h"
#include "app/data/direction.h"
#include "app/judge.h"
#include "app/need.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/trade.h"

// ----------------------------------------------------------------------------
// Constants: ruling test sizes
// Purpose:   Run lengths used by the ruling checks.
// ----------------------------------------------------------------------------
// Simulation steps of the whole-game run: 40 minutes.
#define TEST_RULING_GAME_STEPS 72000
// Length of the game in which the judges are watched, long enough for a tribe nobody rules
// to run out of food and water: 2 hours.
#define TEST_RULING_JUDGE_GAME_STEPS 216000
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
    for (s32 row = 1; row < SERVER_BLOCK_COUNT; ++row)
    {
        TEST_CHECK(SERVER_BLOCK_TABLE[row].gather_cost > SERVER_BLOCK_TABLE[row - 1].gather_cost);
        TEST_CHECK(SERVER_BLOCK_TABLE[row].components > SERVER_BLOCK_TABLE[row - 1].components);
    }

    for (s32 floor_number = 1; floor_number < ROOF_FLOOR_NUMBER; ++floor_number)
    {
        TEST_CHECK(block_get_gather_work(BLOCK_TYPE_SERVER1, floor_number - 1) > block_get_gather_work(BLOCK_TYPE_SERVER1, floor_number));
    }

    TEST_CHECK_S32(block_get_gather_work(BLOCK_TYPE_SERVER1, ROOF_FLOOR_NUMBER - 1), block_get_gather_cost(BLOCK_TYPE_SERVER1));
    TEST_CHECK_S32(block_get_gather_work(BLOCK_TYPE_METAL2, 0), 0);
    TEST_CHECK_S32(block_get_components(BLOCK_TYPE_SERVER7), SERVER_BLOCK_TABLE[SERVER_BLOCK_COUNT - 1].components);
    TEST_CHECK_S32(block_get_components(BLOCK_TYPE_NONE), 0);
    TEST_CHECK_S32(block_get_components(BLOCK_TYPE_STORAGE), 0);
    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_STORAGE), 0);
    TEST_CHECK(world_get_content_level(world_get_height(0)) > world_get_content_level(world_get_height(ROOF_FLOOR_NUMBER - 1)));
}

// ----------------------------------------------------------------------------
// Function: test_ruling_needs
// Purpose:  Checks that needs run down and recover with the rule, that low needs
//           weaken an agent and that Rest recovers only on the roof.
// Params:   none
// Returns:  nothing
// Reads:    RULE_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_needs(void)
{
    static Population population;
    NeedTable *need = &population.need;

    memset(&population, 0, sizeof(population));
    population_init(&population);

    TEST_CHECK_F32(need_get_strength(1.0f, 1.0f, 1.0f), 1.0f, 0.0f);
    TEST_CHECK_F32(need_get_strength(NEED_WEAK_BELOW, 1.0f, 1.0f), 1.0f, 0.0f);
    TEST_CHECK_F32(need_get_strength(0.0f, 1.0f, 1.0f), NEED_STRENGTH_MIN, 0.0001f);
    TEST_CHECK_F32(need_get_strength(1.0f, 0.0f, 1.0f), NEED_STRENGTH_MIN, 0.0001f);
    TEST_CHECK_F32(need_get_strength(1.0f, 1.0f, 0.0f), NEED_STRENGTH_MIN, 0.0001f);
    TEST_CHECK(need_get_strength(NEED_WEAK_BELOW / 2.0f, 1.0f, 1.0f) < 1.0f);

    TEST_CHECK(RULE_TABLE[RULE_REST].energy_per_step > 0.0f);
    TEST_CHECK(RULE_TABLE[RULE_SCAVENGE].energy_per_step < RULE_TABLE[RULE_TRADE].energy_per_step);
    TEST_CHECK(RULE_TABLE[RULE_TRADE].energy_per_step < 0.0f);

    const s32 actor_row = actor_table_find_row(&population.actor, need->actor_id[0]);
    const NationType nation = population.actor.nation_type[actor_row];

    // Scavenging wears an agent out; food and water fall under every rule.
    population.nation_rule[nation] = RULE_SCAVENGE;

    for (s32 step = 0; step < NEED_SCAVENGE_ENERGY_STEPS; ++step)
    {
        need_update(&population);
    }

    TEST_CHECK_F32(need->energy[0], 0.0f, 0.01f);
    TEST_CHECK(need->food[0] < 1.0f);
    TEST_CHECK(need->water[0] < 1.0f);
    TEST_CHECK_F32(population.actor.strength[actor_row], NEED_STRENGTH_MIN, 0.05f);

    // Nobody recovers away from the roof.
    population.nation_rule[nation] = RULE_REST;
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
    population_init(&population);

    TEST_CHECK_S32(ship->row_count, NATION_TYPE_COUNT);
    TEST_CHECK_S32(SHIP_PHASE_STEPS[SHIP_PHASE_ARRIVING], SHIP_PHASE_STEPS[SHIP_PHASE_LEAVING]);

    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        TEST_CHECK_S32(ship->phase[row], SHIP_PHASE_AWAY);
        TEST_CHECK_S32(ship->steps_left[row], SHIP_FIRST_ARRIVAL_STEPS + row * SHIP_ARRIVAL_STAGGER_STEPS);
    }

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

    for (s32 step = 0; step < round_steps + SHIP_FIRST_ARRIVAL_STEPS + NATION_TYPE_COUNT * SHIP_ARRIVAL_STAGGER_STEPS; ++step)
    {
        trade_update_ships(&population);

        ++phase_seen[ship->phase[nation]];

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
            TEST_CHECK_F32(ship->trader_position[AXIS_X][nation], ship->position[AXIS_X][nation], 0.001f);
            TEST_CHECK_F32(ship->trader_position[AXIS_Y][nation], ship->position[AXIS_Y][nation], 0.001f);
            TEST_CHECK_F32(ship->trader_position[AXIS_Z][nation], ship->position[AXIS_Z][nation] + 1.0f + TRADER_CENTER_HEIGHT, 0.001f);
        }

        // It starts each walk still in the hold.
        if (ship->phase[nation] == SHIP_PHASE_UNLOADING && ship->steps_left[nation] > SHIP_TRADER_WALK_STEPS - 10)
        {
            TEST_CHECK_F32(ship->trader_position[AXIS_X][nation], ship->position[AXIS_X][nation], 0.001f);
            TEST_CHECK_F32(ship->trader_position[AXIS_Y][nation], ship->position[AXIS_Y][nation], 0.001f);
        }

        if (ship->phase[nation] == SHIP_PHASE_OPEN)
        {
            const f32 x = ship->trader_position[AXIS_X][nation];
            const f32 y = ship->trader_position[AXIS_Y][nation];

            TEST_CHECK_S32(trade_steps_until_open(&population, nation), 0);
            TEST_CHECK(x >= (f32)platform.min.x && x < (f32)platform.max.x);
            TEST_CHECK(y >= (f32)platform.min.y && y < (f32)platform.max.y);
            TEST_CHECK_F32(ship->trader_position[AXIS_Z][nation], (f32)(ROOF_Z + 1) + TRADER_CENTER_HEIGHT, 0.001f);
            TEST_CHECK_S32(ship->ration_stock[nation], SHIP_RATION_STOCK);
            TEST_CHECK_S32(ship->water_stock[nation], SHIP_WATER_STOCK);
        }
        else
        {
            TEST_CHECK(trade_steps_until_open(&population, nation) > 0);
        }
    }

    for (s32 phase = 0; phase < SHIP_PHASE_COUNT; ++phase)
    {
        TEST_CHECK(phase_seen[phase] > 0);
    }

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

    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        const NationType nation = (NationType)row;
        const IVec3 storage = nation_get_storage_cell(nation);
        const IBounds2 temple = nation_get_temple_bounds(nation);
        s32 open_side_count = 0;

        TEST_CHECK_S32(world_get_block_type(world, storage.x, storage.y, storage.z), BLOCK_TYPE_STORAGE);
        // The temple is holy ground, so the store stands out in the yard behind it.
        TEST_CHECK(storage.x < temple.min.x || storage.x >= temple.max.x || storage.y < temple.min.y || storage.y >= temple.max.y);

        for (s32 direction = 0; direction < DIRECTION_UP; ++direction)
        {
            open_side_count += world_is_standable(world, storage.x + DIRECTION_NORMAL[direction][AXIS_X], storage.y + DIRECTION_NORMAL[direction][AXIS_Y], ROOF_FLOOR_NUMBER);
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
}

// ----------------------------------------------------------------------------
// Function: test_ruling_trade
// Purpose:  Runs the player's nation under Trade through one visit of its ship, with
//           one pile: its agents carry blocks out, the trader credits their components
//           and sells provisions, and nothing is created or lost along the way. Rest
//           then has the agents consume from the store.
// Params:   none
// Returns:  nothing
// Reads:    RULE_TABLE, WORK_TABLE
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
    population_init(&population);
    action_init(&action);

    memset(population.nation_judge_is_ai, 0, sizeof(population.nation_judge_is_ai));

    const NationType nation = rule_get_judge_nation(&population);
    const ShipTable *ship = &population.ship;

    // All of them work the trade, since anyone resting would eat from the store.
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

    TEST_CHECK_S32(pile_value, STASH_HEIGHT_MAX * block_get_components(BLOCK_TYPE_SERVER7) + TEST_RULING_PLATFORM_VALUE);

    rule_set_judge_rule(&world, &population, RULE_TRADE);

    s32 was_open = false;
    s32 step = 0;

    // One whole visit, ending as the ship flies off.
    for (step = 0; step < TEST_RULING_GAME_STEPS && ship->phase[nation] != SHIP_PHASE_LEAVING; ++step)
    {
        action_update(&action, &world, &population);

        was_open = was_open || ship->phase[nation] == SHIP_PHASE_OPEN;
    }

    TEST_CHECK(was_open);
    TEST_CHECK_S32(ship->phase[nation], SHIP_PHASE_LEAVING);

    // Nothing is created or lost along the way. Nobody is resting, so nobody eats and every
    // provision the ship sold is in the store or being carried there. Every component
    // that left the piles is in hand, in credit or paid for those provisions.
    const s32 sold_rations = SHIP_RATION_STOCK - ship->ration_stock[nation];
    const s32 sold_water = SHIP_WATER_STOCK - ship->water_stock[nation];
    s32 carried_rations = 0;
    s32 carried_water = 0;
    s32 held_value = 0;

    for (s32 row = 0; row < population.inventory.row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(&population.actor, population.inventory.actor_id[row]);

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
    TEST_CHECK_S32(population.nation_rations[nation] + carried_rations, rations_before + sold_rations);
    TEST_CHECK_S32(population.nation_water[nation] + carried_water, water_before + sold_water);
    TEST_CHECK(trade_get_pile_value(&world, nation) < pile_value);
    TEST_CHECK_S32(
        trade_get_pile_value(&world, nation) + held_value + population.nation_components[nation] +
        sold_rations * TRADE_PRICE_RATION + sold_water * TRADE_PRICE_WATER,
        pile_value
    );

    // Hungry agents at rest eat from the store, and nothing else moves it.
    rule_set_judge_rule(&world, &population, RULE_REST);

    for (s32 row = 0; row < need->row_count; ++row)
    {
        need->food[row] = 0.1f;
        need->water[row] = 0.1f;
    }

    const s32 rations_stored = population.nation_rations[nation] + carried_rations;
    const s32 water_stored = population.nation_water[nation] + carried_water;

    TEST_CHECK(rations_stored > 0 && water_stored > 0);

    // Long enough for weak agents to walk back and put away what they hold.
    for (step = 0; step < 3600; ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(population.nation_rations[nation] < rations_stored);
    TEST_CHECK(population.nation_water[nation] < water_stored);

    for (s32 row = 0; row < need->row_count; ++row)
    {
        if (population.actor.nation_type[actor_table_find_row(&population.actor, need->actor_id[row])] == nation)
        {
            TEST_CHECK(need->food[row] > 0.2f);
            TEST_CHECK(need->water[row] > 0.2f);
        }
    }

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
// Reads:    RULE_TABLE, WORK_TABLE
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
    population_init(&population);
    action_init(&action);

    memset(population.nation_judge_is_ai, 0, sizeof(population.nation_judge_is_ai));

    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        for (s32 place = 0; place <= TRADE_LINE_PLACE_MAX; ++place)
        {
            const IVec2 spot = trade_get_line_spot((NationType)row, place);

            TEST_CHECK(world_is_standable(&world, spot.x, spot.y, ROOF_FLOOR_NUMBER));
            TEST_CHECK(world_find_area(&world, spot.x, spot.y, ROOF_FLOOR_NUMBER) != TABLE_ROW_NONE);
        }

        TEST_CHECK_S32(trade_get_line_spot((NationType)row, TRADE_LINE_PLACE_MAX + 5).x, trade_get_line_spot((NationType)row, TRADE_LINE_PLACE_MAX).x);
    }

    const NationType nation = rule_get_judge_nation(&population);
    const ShipTable *ship = &population.ship;

    rule_set_judge_rule(&world, &population, RULE_TRADE);

    s32 deal_count = 0;
    s32 most_dealing = 0;
    s32 most_in_line = 0;
    s32 sold = 0;
    s32 last_sale_step = -1;
    s32 closest_sales = TEST_RULING_GAME_STEPS;

    for (s32 step = 0; step < TEST_RULING_GAME_STEPS && ship->phase[nation] != SHIP_PHASE_LEAVING; ++step)
    {
        action_update(&action, &world, &population);

        s32 dealing = 0;
        s32 in_line = 0;
        s32 seen_places = 0;

        for (s32 row = 0; row < tasks->row_count; ++row)
        {
            const s32 offset = row * TASK_CAPACITY;

            if (population.actor.nation_type[actor_table_find_row(&population.actor, tasks->actor_id[row])] != nation ||
                tasks->task_count[row] == 0 || tasks->type[offset] != TASK_TYPE_OFFER || tasks->phase[offset] == 0)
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

        const s32 sold_now = SHIP_RATION_STOCK + SHIP_WATER_STOCK - ship->ration_stock[nation] - ship->water_stock[nation];

        if (ship->phase[nation] == SHIP_PHASE_OPEN && sold_now != sold)
        {
            ++deal_count;

            if (last_sale_step >= 0)
            {
                closest_sales = s32_min(closest_sales, step - last_sale_step);
            }

            last_sale_step = step;
        }

        sold = ship->phase[nation] == SHIP_PHASE_OPEN || ship->phase[nation] == SHIP_PHASE_LOADING ? sold_now : 0;
    }

    TEST_CHECK(deal_count > 1);
    TEST_CHECK_S32(most_dealing, 1);
    TEST_CHECK(most_in_line > 1);
    TEST_CHECK(closest_sales >= TRADE_DEAL_STEPS);

    population_quit(&population);
    world_quit(&world);

    // Leaving the line, for any reason, moves up everyone behind.
    memset(&population, 0, sizeof(population));
    population_init(&population);

    const s32 first = 0;
    const s32 second = 1;
    const s32 third = 2;
    const NationType same = population.actor.nation_type[actor_table_find_row(&population.actor, tasks->actor_id[first])];

    TEST_CHECK_S32(population.actor.nation_type[actor_table_find_row(&population.actor, tasks->actor_id[third])], same);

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

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        const s32 equipment_row = equipment_table_find_row(&population->equipment, actor->actor_id[row]);
        const Item *worn = equipment_table_get_worn(&population->equipment, equipment_row, EQUIPMENT_SLOT_HEAD);

        if (actor->actor_type[row] == ACTOR_TYPE_JUDGE)
        {
            TEST_CHECK(worn != NULL && worn->type == ITEM_TYPE_JUDGE_CROWN);
        }
        else if (actor->specialization[row] < SPECIALIZATION_COUNT)
        {
            TEST_CHECK(worn != NULL && worn->type == SPECIALIZATION_HAT[actor->specialization[row]]);
        }
        else
        {
            TEST_CHECK(worn == NULL);
            ++bare_count;
        }
    }

    return bare_count;
}

// ----------------------------------------------------------------------------
// Function: test_ruling_specializations
// Purpose:  Checks the split of a nation's agents: it starts as the judge's temperament
//           says, and can be changed one agent at a time, with no agent lost. Under
//           Trade only economic agents go to the trader. The others rest, and recover
//           as they do. Someone removed from the line gives up its place at once.
// Params:   none
// Returns:  nothing
// Reads:    JUDGE_TEMPERAMENT_TABLE, RULE_TABLE, WORK_TABLE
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
    population_init(&population);
    action_init(&action);

    memset(population.nation_judge_is_ai, 0, sizeof(population.nation_judge_is_ai));

    // Every nation starts fully assigned, as its judge's temperament says, and a judge
    // itself has no calling.
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        s32 total = 0;

        for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
        {
            const s32 count = rule_count_specialization(&population, (NationType)nation, (SpecializationType)kind);

            TEST_CHECK_S32(count, JUDGE_TEMPERAMENT_TABLE[nation].specialization_count[kind]);

            total += count;
        }

        TEST_CHECK_S32(total, INITIAL_POPULATION_SIZE);
        TEST_CHECK_S32(rule_count_specialization(&population, (NationType)nation, SPECIALIZATION_NONE), 0);
    }

    TEST_CHECK_S32(actor->specialization[actor_table_find_row(actor, population.judge_id)], SPECIALIZATION_NONE);

    // Each starts in the hat of its class.
    TEST_CHECK_S32(test_ruling_check_hats(&population), 0);

    const NationType nation = rule_get_judge_nation(&population);
    const s32 economic_start = rule_count_specialization(&population, nation, SPECIALIZATION_ECONOMIC);
    const s32 military_start = rule_count_specialization(&population, nation, SPECIALIZATION_MILITARY);

    // A specialization can only be given to someone unassigned.
    TEST_CHECK(!rule_add_specialization(&world, &population, nation, SPECIALIZATION_MILITARY));
    TEST_CHECK_S32(rule_count_specialization(&population, nation, SPECIALIZATION_MILITARY), military_start);

    // A change of class changes the hat: the merchant's cap comes off the agent
    // made unassigned, and a military cap goes on it once it is given that class.
    TEST_CHECK(rule_remove_specialization(&world, &population, nation, SPECIALIZATION_ECONOMIC));
    TEST_CHECK_S32(rule_count_specialization(&population, nation, SPECIALIZATION_ECONOMIC), economic_start - 1);
    TEST_CHECK_S32(rule_count_specialization(&population, nation, SPECIALIZATION_NONE), 1);
    TEST_CHECK_S32(test_ruling_check_hats(&population), 1);

    TEST_CHECK(rule_add_specialization(&world, &population, nation, SPECIALIZATION_MILITARY));
    TEST_CHECK_S32(rule_count_specialization(&population, nation, SPECIALIZATION_MILITARY), military_start + 1);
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

        for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
        {
            population_set_specialization(&population, agent_row, (SpecializationType)kind);
            TEST_CHECK_S32(test_ruling_check_hats(&population), 0);
        }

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
    TEST_CHECK_S32(test_ruling_check_hats(&population), rule_count_specialization(&population, nation, SPECIALIZATION_NONE));

    // Under Trade, only the economic agents ever touch a block or join the line, and the
    // rest stay near home and recover.
    rule_set_judge_rule(&world, &population, RULE_TRADE);

    s32 others_trading = 0;
    s32 others_far_from_home = 0;
    s32 economic_in_line = 0;
    s32 tired_count = 0;
    const IVec3 home = nation_get_home(nation);

    for (s32 row = 0; row < population.need.row_count; ++row)
    {
        population.need.energy[row] = 0.5f;
    }

    for (s32 step = 0; step < SHIP_FIRST_ARRIVAL_STEPS + 2 * SHIP_ARRIVAL_STAGGER_STEPS + 600; ++step)
    {
        action_update(&action, &world, &population);

        for (s32 row = 0; row < tasks->row_count; ++row)
        {
            const s32 actor_row = actor_table_find_row(actor, tasks->actor_id[row]);

            if (actor->nation_type[actor_row] != nation)
            {
                continue;
            }

            const int is_offering = tasks->task_count[row] > 0 && (tasks->type[row * TASK_CAPACITY] == TASK_TYPE_OFFER || tasks->type[row * TASK_CAPACITY] == TASK_TYPE_TAKE_BLOCK);

            if (actor->specialization[actor_row] == SPECIALIZATION_ECONOMIC)
            {
                economic_in_line += is_offering;
            }
            else
            {
                others_trading += is_offering || actor->held_block[actor_row] != BLOCK_TYPE_NONE;
                others_far_from_home += f32_abs(actor->position[AXIS_Y][actor_row] - (f32)home.y) > 40.0f;
            }
        }
    }

    TEST_CHECK(economic_in_line > 0);
    TEST_CHECK_S32(others_trading, 0);
    TEST_CHECK_S32(others_far_from_home, 0);

    for (s32 row = 0; row < population.need.row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, population.need.actor_id[row]);

        if (actor->nation_type[actor_row] == nation && actor->specialization[actor_row] != SPECIALIZATION_ECONOMIC)
        {
            tired_count += population.need.energy[row] < 0.5f;
        }
    }

    TEST_CHECK_S32(tired_count, 0);

    // With nobody economic, nobody is left in line at all.
    while (rule_remove_specialization(&world, &population, nation, SPECIALIZATION_ECONOMIC))
    {
    }

    for (s32 row = 0; row < tasks->row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, tasks->actor_id[row]);

        if (actor->nation_type[actor_row] == nation)
        {
            TEST_CHECK(tasks->task_count[row] == 0 || tasks->type[row * TASK_CAPACITY] != TASK_TYPE_OFFER);
        }
    }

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
    population_init(&population);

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
                TEST_CHECK(strcmp(text, sent == 0 ? "Trading ship 30 seconds away" : sent == 1 ? "Trading ship 10 seconds away" : "Trading ship arriving") == 0);
            }

            ++sent;
        }

        if (docked_step < 0 && ship->phase[nation] == SHIP_PHASE_UNLOADING)
        {
            docked_step = step;
        }
    }

    TEST_CHECK_S32(sent, 3);
    TEST_CHECK_S32(sent_step[2], docked_step);
    TEST_CHECK_S32(sent_step[2] - sent_step[0], 30 * (s32)FRAMES_PER_SECOND);
    TEST_CHECK_S32(sent_step[2] - sent_step[1], 10 * (s32)FRAMES_PER_SECOND);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_ruling_platform_stock
// Purpose:  Checks that a nation with nothing but what its platform starts with can
//           trade straight away: its first ship sells to it, paid for from that stock
//           alone, with no credit, no piles and no scavenging.
// Params:   none
// Returns:  nothing
// Reads:    RULE_TABLE, WORK_TABLE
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
    population_init(&population);
    action_init(&action);

    memset(population.nation_judge_is_ai, 0, sizeof(population.nation_judge_is_ai));

    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        const NationType nation = (NationType)row;

        TEST_CHECK_S32(population.nation_components[nation], 0);
        TEST_CHECK_S32(trade_get_pile_value(&world, nation), TEST_RULING_PLATFORM_VALUE);

        rule_set_nation_rule(&world, &population, nation, RULE_TRADE);
    }

    const NationType nation = rule_get_judge_nation(&population);
    const s32 before = population.nation_rations[nation] + population.nation_water[nation];
    const ShipTable *ship = &population.ship;

    for (s32 step = 0; step < TEST_RULING_GAME_STEPS && ship->phase[nation] != SHIP_PHASE_LEAVING; ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_S32(ship->phase[nation], SHIP_PHASE_LEAVING);
    TEST_CHECK(ship->ration_stock[nation] < SHIP_RATION_STOCK || ship->water_stock[nation] < SHIP_WATER_STOCK);
    TEST_CHECK(population.nation_rations[nation] + population.nation_water[nation] > before);
    TEST_CHECK(trade_get_pile_value(&world, nation) < TEST_RULING_PLATFORM_VALUE);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_ruling_scavenge_floor
// Purpose:  Checks the parameter of the Scavenge rule: it is kept within the tower,
//           floors are chosen down to it and no deeper, and raising it brings up
//           agents working below it.
// Params:   none
// Returns:  nothing
// Reads:    RULE_TABLE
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
    population_init(&population);

    const NationType nation = rule_get_judge_nation(&population);

    rule_set_nation_scavenge_floor(&world, &population, nation, -3);
    TEST_CHECK_S32(population.nation_scavenge_floor[nation], 0);

    rule_set_nation_scavenge_floor(&world, &population, nation, ROOF_FLOOR_NUMBER + 3);
    TEST_CHECK_S32(population.nation_scavenge_floor[nation], ROOF_FLOOR_NUMBER - 1);

    rule_set_nation_scavenge_floor(&world, &population, nation, 1);
    rule_set_nation_rule(&world, &population, nation, RULE_SCAVENGE);

    s32 lowest_seen = ROOF_FLOOR_NUMBER;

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

    TEST_CHECK_S32(lowest_seen, 1);

    // Raising the limit drops plans below it.
    rule_set_nation_scavenge_floor(&world, &population, nation, ROOF_FLOOR_NUMBER - 1);

    for (s32 row = 0; row < tasks->row_count; ++row)
    {
        if (population.actor.nation_type[actor_table_find_row(&population.actor, tasks->actor_id[row])] == nation)
        {
            TEST_CHECK(tasks->floor_number[row * TASK_CAPACITY] >= ROOF_FLOOR_NUMBER - 1);
        }
    }

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_ruling_judge_choice
// Purpose:  Checks what a judge decides in clear cases.
// Params:   none
// Returns:  nothing
// Reads:    JUDGE_TEMPERAMENT_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_judge_choice(void)
{
    static Population population;

    memset(&population, 0, sizeof(population));
    population_init(&population);

    const NationType nation = NATION_TYPE_WOLF;
    const JudgeTemperamentRecord *temperament = &JUDGE_TEMPERAMENT_TABLE[nation];

    JudgeNationView view = judge_view_nation(&population, nation);

    TEST_CHECK_S32(view.agent_count, INITIAL_POPULATION_SIZE);
    TEST_CHECK_F32(view.energy, 1.0f, 0.0f);

    // Well and with a store: to work, and with its stores seen to, to building.
    population.nation_rations[nation] = 1000;
    population.nation_water[nation] = 1000;
    population.nation_rule[nation] = RULE_REST;
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_DEVELOP);

    // Worn out: home.
    population.nation_rule[nation] = RULE_SCAVENGE;
    view.energy = temperament->rest_below - 0.01f;
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_REST);

    // Called home: stays until rested.
    population.nation_rule[nation] = RULE_REST;
    view.energy = temperament->rest_until - 0.01f;
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_REST);

    // Hungry with a store: home.
    population.nation_rule[nation] = RULE_SCAVENGE;
    view.energy = 1.0f;
    view.food = temperament->hunger_below - 0.01f;
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_REST);

    // Hungry with nothing to eat: resting will not help, so keep working.
    population.nation_rations[nation] = 0;
    population.nation_water[nation] = 0;
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_SCAVENGE);

    // A short store, something to pay with and the ship about to open: trade.
    view.food = 1.0f;
    population.nation_components[nation] = 100;
    population.ship.phase[nation] = SHIP_PHASE_ARRIVING;
    population.ship.steps_left[nation] = 10;
    population.ship.ration_stock[nation] = SHIP_RATION_STOCK;
    population.ship.water_stock[nation] = SHIP_WATER_STOCK;
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_TRADE);

    // A sold out ship has nothing to come for.
    population.ship.ration_stock[nation] = 0;
    population.ship.water_stock[nation] = 0;
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_SCAVENGE);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_ruling_judges_rule
// Purpose:  Runs the whole game with nobody at the player's judge. Every other
//           judge must give all three rules, within its temperament, and keep its
//           nation stronger than the unruled one, which it must leave alone.
// Params:   none
// Returns:  nothing
// Reads:    RULE_TABLE, WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_ruling_judges_rule(void)
{
    static World world;
    static Population population;
    static Action action;
    s32 rule_seen[NATION_TYPE_COUNT][RULE_COUNT];
    s32 fed_steps[NATION_TYPE_COUNT];
    s32 agent_steps[NATION_TYPE_COUNT];

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    memset(rule_seen, 0, sizeof(rule_seen));
    memset(fed_steps, 0, sizeof(fed_steps));
    memset(agent_steps, 0, sizeof(agent_steps));

    world_init(&world);
    population_init(&population);
    action_init(&action);

    const NationType player = rule_get_judge_nation(&population);

    TEST_CHECK(!population.nation_judge_is_ai[player]);

    for (s32 step = 0; step < TEST_RULING_JUDGE_GAME_STEPS; ++step)
    {
        action_update(&action, &world, &population);

        for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
        {
            ++rule_seen[nation][population.nation_rule[nation]];
        }

        for (s32 row = 0; row < population.need.row_count; ++row)
        {
            const NationType nation = population.actor.nation_type[actor_table_find_row(&population.actor, population.need.actor_id[row])];

            fed_steps[nation] += need_get_strength(population.need.food[row], population.need.water[row], population.need.energy[row]) >= 1.0f;
            ++agent_steps[nation];
        }
    }

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        if ((NationType)nation == player)
        {
            TEST_CHECK_S32(rule_seen[nation][RULE_REST], TEST_RULING_JUDGE_GAME_STEPS);
            continue;
        }

        TEST_CHECK(rule_seen[nation][RULE_REST] > 0);
        TEST_CHECK(rule_seen[nation][RULE_SCAVENGE] > 0);
        TEST_CHECK(rule_seen[nation][RULE_TRADE] > 0);
        TEST_CHECK(population.nation_scavenge_floor[nation] >= JUDGE_TEMPERAMENT_TABLE[nation].deepest_floor);

        // With needs this generous, a ruled tribe should be well off most of the time, however
        // much else its judge has it doing.
        TEST_CHECK(fed_steps[nation] * 2 > agent_steps[nation]);

        // And ruling must beat doing nothing, as the player's unruled nation does, in a game
        // long enough for that nation's stores to run out.
        TEST_CHECK((s64)fed_steps[nation] * agent_steps[player] > (s64)fed_steps[player] * agent_steps[nation]);

        TEST_CHECK(rule_seen[nation][RULE_DEVELOP] > 0);
    }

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
    test_ruling_judge_choice();
    test_ruling_judges_rule();
}
