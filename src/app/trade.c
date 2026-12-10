// ============================================================================
// File:    src/app/trade.c
// Layer:   app
// Purpose: Implementation of trading declared in app/trade.h.
// ============================================================================

#include "app/trade.h"

#include "app/construction.h"

#include "app/data/direction.h"
#include "app/held_block.h"
#include "app/navigation.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/world.h"
#include "core/geometry.h"

// ----------------------------------------------------------------------------
// Constants: trading layout
// Purpose:   Where agents wait on the platform, in the layout of
//            nation_get_layout_bounds.
// ----------------------------------------------------------------------------
// Nearest row agents wait on, out from the tower edge.
#define TRADE_WAIT_DEPTH_MIN 1
// Farthest row agents wait on: one short of the trader.
#define TRADE_WAIT_DEPTH_MAX 4
// Farthest to either side of the trader that agents wait.
#define TRADE_WAIT_ALONG_MAX 5

// ----------------------------------------------------------------------------
// Constants: ship warnings
// Purpose:   Row count of SHIP_WARNING_TABLE.
// ----------------------------------------------------------------------------
// Rows of SHIP_WARNING_TABLE.
#define SHIP_WARNING_COUNT 3

// ----------------------------------------------------------------------------
// Record:  ShipWarningRecord
// Purpose: Row type of SHIP_WARNING_TABLE.
// ----------------------------------------------------------------------------
typedef struct ShipWarningRecord
{
    // Simulation steps before the ship docks at which the warning is given.
    s32 steps_before;
    // What the player is told.
    const char *text;
} ShipWarningRecord;

// ----------------------------------------------------------------------------
// Reference: SHIP_WARNING_TABLE
// Purpose:   What the player is told as its nation's ship draws near. Adding a
//            warning is adding a row.
// Key:       steps_before
// Order:     soonest given first
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const ShipWarningRecord SHIP_WARNING_TABLE[SHIP_WARNING_COUNT] =
{
    { 30 * (s32)FRAMES_PER_SECOND, "Trading ship 30 seconds away" },
    { 10 * (s32)FRAMES_PER_SECOND, "Trading ship 10 seconds away" },
    { 0,                           "Trading ship arriving" }
};

// ----------------------------------------------------------------------------
// Function: trade_warn_player
// Purpose:  Tells the player when the ship of its own nation is a warning's distance
//           from docking. Coming in is the phases before docking; the moment it docks
//           is the first step of unloading.
// Params:   population - population database
// Returns:  nothing
// Reads:    population.ship, population.judge_id, SHIP_WARNING_TABLE
// Writes:   population.message
// ----------------------------------------------------------------------------
static void
trade_warn_player(Population *population)
{
    const ShipTable *ship = &population->ship;
    const NationType nation = rule_get_judge_nation(population);
    s32 steps_before = -1;

    switch ((ShipPhase)ship->phase[nation])
    {
        case SHIP_PHASE_AWAY:
            steps_before = ship->steps_left[nation] + SHIP_PHASE_STEPS[SHIP_PHASE_ARRIVING];
            break;

        case SHIP_PHASE_ARRIVING:
            steps_before = ship->steps_left[nation];
            break;

        case SHIP_PHASE_UNLOADING:
            steps_before = ship->steps_left[nation] == SHIP_PHASE_STEPS[SHIP_PHASE_UNLOADING] ? 0 : -1;
            break;

        default:
            break;
    }

    for (s32 row = 0; row < SHIP_WARNING_COUNT; ++row)
    {
        // A ship is never 0 steps from docking while it is still flying.
        if (steps_before == SHIP_WARNING_TABLE[row].steps_before)
        {
            message_table_send(&population->message, SHIP_WARNING_TABLE[row].text);
        }
    }
}

// ----------------------------------------------------------------------------
// Function: trade_get_platform_point
// Purpose:  Finds a point out from the middle of a nation's stretch of tower edge.
// Params:   nation - nation served
//           depth  - distance out from the tower edge
//           z      - height of the point
// Returns:  The point.
// Reads:    NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
static Vec3
trade_get_platform_point(const NationType nation,
                         const s32 depth,
                         const f32 z)
{
    const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation]];
    const f32 distance = (f32)(TOWER_SIZE / 2 + depth);

    return vec3_make(
        (f32)WORLD_CENTER_S32 + (f32)normal[AXIS_X] * distance,
        (f32)WORLD_CENTER_S32 + (f32)normal[AXIS_Y] * distance,
        z
    );
}

// ----------------------------------------------------------------------------
// Function: trade_place_ship
// Purpose:  Sets where a ship and its trader are, from the ship's phase and how
//           far along it is. A ship flies parallel to the tower edge: it comes down
//           from one side to the dock beside the platform and carries on to the
//           other side when it leaves, slowing as it docks and picking up speed as
//           it goes. Its trader rides standing in the middle of its hold, and once it
//           docks walks out through the door to its post.
// Params:   ship - table to edit
//           row  - row of the ship, which is the nation served
// Returns:  nothing
// Reads:    ship.phase, ship.steps_left, SHIP_PHASE_STEPS
// Writes:   ship.position, ship.trader_position
// ----------------------------------------------------------------------------
static void
trade_place_ship(ShipTable *ship,
                 const s32 row)
{
    const NationType nation = (NationType)row;
    const ShipPhase phase = (ShipPhase)ship->phase[row];
    const Vec3 dock = trade_get_platform_point(nation, SHIP_DOCK_DEPTH, (f32)ROOF_Z);
    const IBounds2 post = nation_get_layout_bounds(nation, TOWER_SIZE / 2 + TRADER_STAND_DEPTH, TOWER_SIZE / 2 + TRADER_STAND_DEPTH + 1, 0, 1);
    const Vec3 stand = vec3_make((f32)post.min.x + 0.5f, (f32)post.min.y + 0.5f, (f32)(ROOF_Z + 1) + TRADER_CENTER_HEIGHT);
    const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation]];
    const f32 along_x = (f32)-normal[AXIS_Y];
    const f32 along_y = (f32)normal[AXIS_X];
    const f32 done = 1.0f - (f32)ship->steps_left[row] / (f32)SHIP_PHASE_STEPS[phase];

    // How far along its flight the ship is, from -1.0 where it comes into sight,
    // through 0.0 at the dock, to 1.0 where it goes out of sight.
    f32 flight = 0.0f;
    // How far from the hold the trader is, from 0.0 aboard to 1.0 at its post.
    f32 out = 0.0f;

    switch (phase)
    {
        case SHIP_PHASE_AWAY:
            flight = -1.0f;
            break;

        case SHIP_PHASE_ARRIVING:
            flight = -(1.0f - done) * (1.0f - done);
            break;

        case SHIP_PHASE_UNLOADING:
            out = (done - TRADER_HOLD_SHARE) / (1.0f - TRADER_HOLD_SHARE);
            break;

        case SHIP_PHASE_OPEN:
            out = 1.0f;
            break;

        case SHIP_PHASE_LOADING:
            out = 1.0f - done / (1.0f - TRADER_HOLD_SHARE);
            break;

        case SHIP_PHASE_LEAVING:
            flight = done * done;
            break;

        default:
            break;
    }

    out = out < 0.0f ? 0.0f : out;

    const f32 height = flight < 0.0f ? -flight : flight;

    ship->position[AXIS_X][row] = dock.x + along_x * SHIP_FLIGHT_DISTANCE * flight;
    ship->position[AXIS_Y][row] = dock.y + along_y * SHIP_FLIGHT_DISTANCE * flight;
    ship->position[AXIS_Z][row] = dock.z + SHIP_FLIGHT_HEIGHT * height;

    ship->trader_position[AXIS_X][row] = ship->position[AXIS_X][row] + (stand.x - ship->position[AXIS_X][row]) * out;
    ship->trader_position[AXIS_Y][row] = ship->position[AXIS_Y][row] + (stand.y - ship->position[AXIS_Y][row]) * out;
    ship->trader_position[AXIS_Z][row] = ship->position[AXIS_Z][row] + 1.0f + TRADER_CENTER_HEIGHT;
}

// Documented in src/app/trade.h.
void
trade_init_ships(Population *population)
{
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation]];
        f32 yaw = f32_to_degrees(f32_atan2((f32)normal[AXIS_Y], (f32)normal[AXIS_X]));

        yaw = yaw < 0.0f ? yaw + 360.0f : yaw;

        const s32 row = ship_table_insert(&population->ship, SHIP_FIRST_ARRIVAL_STEPS + nation * SHIP_ARRIVAL_STAGGER_STEPS, yaw);

        trade_place_ship(&population->ship, row);
    }
}

// Documented in src/app/trade.h.
void
trade_update_ships(Population *population)
{
    ShipTable *ship = &population->ship;

    for (s32 row = 0; row < ship->row_count; ++row)
    {
        if (--ship->steps_left[row] <= 0)
        {
            const ShipPhase next = (ShipPhase)((ship->phase[row] + 1) % SHIP_PHASE_COUNT);

            ship->phase[row] = (u8)next;
            ship->steps_left[row] = SHIP_PHASE_STEPS[next];

            if (next == SHIP_PHASE_ARRIVING)
            {
                ship->ration_stock[row] = SHIP_RATION_STOCK;
                ship->water_stock[row] = SHIP_WATER_STOCK;
            }
        }

        trade_place_ship(ship, row);
    }

    if (ship->row_count > 0)
    {
        trade_warn_player(population);
    }
}

// Documented in src/app/trade.h.
s32
trade_steps_until_open(const Population *population,
                       const NationType nation)
{
    const ShipTable *ship = &population->ship;
    const ShipPhase phase = (ShipPhase)ship->phase[nation];

    if (phase == SHIP_PHASE_OPEN)
    {
        return 0;
    }

    s32 steps = ship->steps_left[nation];

    for (s32 next = (phase + 1) % SHIP_PHASE_COUNT; next != SHIP_PHASE_OPEN; next = (next + 1) % SHIP_PHASE_COUNT)
    {
        steps += SHIP_PHASE_STEPS[next];
    }

    return steps;
}

// Documented in src/app/trade.h.
s32
trade_get_pile_value(const World *world,
                     const NationType nation)
{
    s32 value = 0;

    for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
    {
        s32 x;
        s32 y;
        if (!scavenge_get_stash_spot(nation, spot, &x, &y))
        {
            continue;
        }

        for (s32 level = 0; level < STASH_HEIGHT_MAX; ++level)
        {
            value += block_get_components(world_get_block_type(world, x, y, ROOF_Z + 1 + level));
        }
    }

    // What stands on the platform is the nation's too.
    const IBounds2 platform = nation_get_platform_bounds(nation);

    for (s32 y = platform.min.y; y < platform.max.y; ++y)
    {
        for (s32 x = platform.min.x; x < platform.max.x; ++x)
        {
            for (s32 level = 0; level < STASH_HEIGHT_MAX; ++level)
            {
                value += block_get_components(world_get_block_type(world, x, y, ROOF_Z + 1 + level));
            }
        }
    }

    return value;
}

// ----------------------------------------------------------------------------
// Function: trade_item_is_provision
// Purpose:  Tests whether an item belongs in the storage block.
// Params:   item - the item
// Returns:  true for a ration or water.
// Reads:    item.type
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
trade_item_is_provision(const Item *item)
{
    return item->type == ITEM_TYPE_RATION || item->type == ITEM_TYPE_WATER;
}

// Documented in src/app/trade.h.
int
trade_agent_carries_provisions(const Population *population,
                               const s32 actor_id)
{
    const InventoryTable *inventory = &population->inventory;
    const s32 row = inventory_table_find_row(inventory, actor_id);

    if (row == TABLE_ROW_NONE)
    {
        return false;
    }

    for (s32 index = 0; index < inventory->item_count[row]; ++index)
    {
        if (trade_item_is_provision(&inventory->item[row * INVENTORY_CAPACITY + index]))
        {
            return true;
        }
    }

    return false;
}

// Documented in src/app/trade.h.
void
trade_append_store_tasks(const World *world,
                         Population *population,
                         const s32 row,
                         const s32 actor_row)
{
    const IVec3 storage = nation_get_storage_cell(population->actor.nation_type[actor_row]);

    s32 beside_x;
    s32 beside_y;
    if (scavenge_find_beside(world, &population->actor, actor_row, storage.x, storage.y, ROOF_FLOOR_NUMBER, &beside_x, &beside_y))
    {
        task_table_append(&population->tasks, row, TASK_TYPE_WALK, beside_x, beside_y, ROOF_FLOOR_NUMBER, 0);
        task_table_append(&population->tasks, row, TASK_TYPE_STORE_PROVISIONS, storage.x, storage.y, ROOF_FLOOR_NUMBER, 0);
    }
}

// ----------------------------------------------------------------------------
// Function: trade_append_walk_to_platform
// Purpose:  Adds a walk to a random place in front of the trader.
// Params:   population - population database
//           row        - row of the agent in the task table
//           nation     - nation of the agent
// Returns:  nothing
// Reads:    NATION_DIRECTION
// Writes:   population.tasks, population.random
// ----------------------------------------------------------------------------
static void
trade_append_walk_to_platform(Population *population,
                              const s32 row,
                              const NationType nation)
{
    const s32 depth = TOWER_SIZE / 2 + random_uniform_s32(&population->random, TRADE_WAIT_DEPTH_MIN, TRADE_WAIT_DEPTH_MAX);
    const s32 along = random_uniform_s32(&population->random, -TRADE_WAIT_ALONG_MAX, TRADE_WAIT_ALONG_MAX);
    const IBounds2 cell = nation_get_layout_bounds(nation, depth, depth + 1, along, along + 1);

    task_table_append(&population->tasks, row, TASK_TYPE_WALK, cell.min.x, cell.min.y, ROOF_FLOOR_NUMBER, 0);
}

// Documented in src/app/trade.h.
int
trade_find_platform_stock(const World *world,
                          const NationType nation,
                          s32 *found_x,
                          s32 *found_y)
{
    const IBounds2 platform = nation_get_platform_bounds(nation);

    for (s32 y = platform.min.y; y < platform.max.y; ++y)
    {
        for (s32 x = platform.min.x; x < platform.max.x; ++x)
        {
            if (scavenge_find_top_resource(world, x, y, ROOF_FLOOR_NUMBER) >= 0)
            {
                *found_x = x;
                *found_y = y;

                return true;
            }
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: trade_find_pile
// Purpose:  Finds the stash pile of a nation whose top block is worth the most, so
//           that agents bring what buys the most for one trip.
// Params:   world   - the world to read
//           nation  - nation whose yard is meant
//           found_x - receives the spot along X
//           found_y - receives the spot along Y
// Returns:  false when the nation has no server blocks in its piles.
// Reads:    world.cell.block_type
// Writes:   found_x, found_y
// ----------------------------------------------------------------------------
static int
trade_find_pile(const World *world,
                const NationType nation,
                s32 *found_x,
                s32 *found_y)
{
    s32 best = 0;

    for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
    {
        s32 x;
        s32 y;
        if (!scavenge_get_stash_spot(nation, spot, &x, &y))
        {
            continue;
        }

        const s32 z = scavenge_find_top_resource(world, x, y, ROOF_FLOOR_NUMBER);

        if (z >= 0 && block_get_components(world_get_block_type(world, x, y, z)) > best)
        {
            best = block_get_components(world_get_block_type(world, x, y, z));
            *found_x = x;
            *found_y = y;
        }
    }

    return best > 0;
}

// Documented in src/app/trade.h.
void
trade_plan(World *world,
           Population *population,
           const s32 row,
           const s32 actor_row)
{
    ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];
    const InventoryTable *inventory = &population->inventory;
    const s32 inventory_row = inventory_table_find_row(inventory, actor->actor_id[actor_row]);
    const int has_room = inventory_row != TABLE_ROW_NONE && inventory_table_count_quantity(inventory, inventory_row) < INVENTORY_CAPACITY;

    // Plating left over from building goes back to the nation's.
    construction_return_load(population, row, actor_row);

    if (trade_agent_carries_provisions(population, actor->actor_id[actor_row]))
    {
        trade_append_store_tasks(world, population, row, actor_row);
        return;
    }

    // With credit in hand there is no need to fetch another block.
    // A block with no components in it is no use to the trader, so it goes home.
    if (actor->held_block[actor_row] != BLOCK_TYPE_NONE && block_get_components(actor->held_block[actor_row]) == 0)
    {
        if (!scavenge_append_stash_tasks(world, population, row, actor_row))
        {
            task_table_append(&population->tasks, row, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, STASH_WAIT_STEPS);
        }

        return;
    }

    if (has_room && (actor->held_block[actor_row] != BLOCK_TYPE_NONE || population->nation_components[nation] >= TRADE_PRICE_WATER))
    {
        task_table_append(&population->tasks, row, TASK_TYPE_OFFER, 0, 0, ROOF_FLOOR_NUMBER, 0);
        return;
    }

    s32 x;
    s32 y;
    s32 beside_x;
    s32 beside_y;
    if (has_room && (trade_find_platform_stock(world, nation, &x, &y) || trade_find_pile(world, nation, &x, &y)) &&
        scavenge_find_beside(world, actor, actor_row, x, y, ROOF_FLOOR_NUMBER, &beside_x, &beside_y))
    {
        task_table_append(&population->tasks, row, TASK_TYPE_WALK, beside_x, beside_y, ROOF_FLOOR_NUMBER, 0);
        task_table_append(&population->tasks, row, TASK_TYPE_TAKE_BLOCK, x, y, ROOF_FLOOR_NUMBER, 0);
        return;
    }

    trade_append_walk_to_platform(population, row, nation);
    task_table_append(
        &population->tasks, row, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER,
        random_uniform_s32(&population->random, WANDER_PAUSE_STEPS_MIN, WANDER_PAUSE_STEPS_MAX)
    );
}

// Documented in src/app/trade.h.
TaskStatus
trade_update_take_block(World *world,
                        Population *population,
                        const s32 row,
                        const s32 actor_row)
{
    const TaskTable *tasks = &population->tasks;
    const s32 offset = row * TASK_CAPACITY;
    const s32 x = tasks->x[offset];
    const s32 y = tasks->y[offset];
    const s32 z = scavenge_find_top_resource(world, x, y, ROOF_FLOOR_NUMBER);

    if (z >= 0)
    {
        held_block_pick_up(world, &population->actor, actor_row, x, y, z);
    }

    return TASK_STATUS_DONE;
}

// ----------------------------------------------------------------------------
// Function: trade_buy_one
// Purpose:  Buys one provision of a type for an agent's nation, if the trader has
//           it and the nation can pay.
// Params:   population    - population database
//           nation        - nation of the agent; also the row of its ship
//           inventory_row - row of the agent in the inventory table
//           type          - ITEM_TYPE_RATION or ITEM_TYPE_WATER
// Returns:  true when it was bought.
// Reads:    population.ship, population.nation_components
// Writes:   population.ship, population.nation_components, population.inventory
// ----------------------------------------------------------------------------
static int
trade_buy_one(Population *population,
              const NationType nation,
              const s32 inventory_row,
              const ItemType type)
{
    ShipTable *ship = &population->ship;
    s32 *stock = type == ITEM_TYPE_RATION ? &ship->ration_stock[nation] : &ship->water_stock[nation];
    const s32 price = type == ITEM_TYPE_RATION ? TRADE_PRICE_RATION : TRADE_PRICE_WATER;

    if (*stock <= 0 || population->nation_components[nation] < price)
    {
        return false;
    }

    if (!inventory_table_add(&population->inventory, inventory_row, item_make(type, ITEM_AMOUNT_START, ITEM_QUALITY_START)))
    {
        return false;
    }

    --*stock;
    population->nation_components[nation] -= price;

    return true;
}

// Documented in src/app/trade.h.
s32
trade_get_line_place(const Population *population,
                     const s32 row,
                     const NationType nation)
{
    const TaskTable *tasks = &population->tasks;
    const s32 ticket = tasks->x[row * TASK_CAPACITY];
    s32 place = 0;

    for (s32 other = 0; other < tasks->row_count; ++other)
    {
        const s32 offset = other * TASK_CAPACITY;

        if (tasks->task_count[other] > 0 &&
            tasks->type[offset] == TASK_TYPE_OFFER &&
            tasks->phase[offset] != 0 &&
            tasks->x[offset] < ticket &&
            population->actor.nation_type[actor_table_find_row(&population->actor, tasks->actor_id[other])] == nation)
        {
            ++place;
        }
    }

    return place;
}

// Documented in src/app/trade.h.
IVec2
trade_get_line_spot(const NationType nation,
                    const s32 place)
{
    const s32 spot = s32_min(place, TRADE_LINE_PLACE_MAX);
    const s32 depth = TOWER_SIZE / 2 + TRADER_STAND_DEPTH - (spot + 1) * TRADE_LINE_SPACING;
    const IBounds2 cell = nation_get_layout_bounds(nation, depth, depth + 1, 0, 1);

    return cell.min;
}

// ----------------------------------------------------------------------------
// Function: trade_deal
// Purpose:  Completes a deal with the trader: credits an agent's held block to its
//           nation and sells it all it can carry of whichever provision the nation has
//           least of.
// Params:   population    - population database
//           actor_row     - row of the agent in the actor table
//           inventory_row - row of the agent in the inventory table
// Returns:  nothing
// Reads:    population.ship, the nation's store, population.inventory
// Writes:   population.ship, population.nation_components, population.inventory,
//           actor.held_block
// ----------------------------------------------------------------------------
static void
trade_deal(Population *population,
           const s32 actor_row,
           const s32 inventory_row)
{
    ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];

    population->nation_components[nation] += block_get_components(actor->held_block[actor_row]);
    actor->held_block[actor_row] = BLOCK_TYPE_NONE;

    int bought = true;

    while (bought && inventory_table_count_quantity(&population->inventory, inventory_row) < INVENTORY_CAPACITY)
    {
        // Counting what this agent already carries spreads one trip across both.
        s32 carried_rations = population->nation_rations[nation];
        s32 carried_water = population->nation_water[nation];

        for (s32 index = 0; index < population->inventory.item_count[inventory_row]; ++index)
        {
            const Item *item = &population->inventory.item[inventory_row * INVENTORY_CAPACITY + index];

            carried_rations += item->type == ITEM_TYPE_RATION ? item->quantity : 0;
            carried_water += item->type == ITEM_TYPE_WATER ? item->quantity : 0;
        }

        const ItemType first = carried_water <= carried_rations ? ITEM_TYPE_WATER : ITEM_TYPE_RATION;
        const ItemType second = first == ITEM_TYPE_WATER ? ITEM_TYPE_RATION : ITEM_TYPE_WATER;

        bought = trade_buy_one(population, nation, inventory_row, first) || trade_buy_one(population, nation, inventory_row, second);
    }
}

// Documented in src/app/trade.h.
TaskStatus
trade_update_offer(World *world,
                   Population *population,
                   const s32 row,
                   const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    ActorTable *actor = &population->actor;
    ShipTable *ship = &population->ship;
    const s32 offset = row * TASK_CAPACITY;
    const s32 actor_id = tasks->actor_id[row];
    const NationType nation = actor->nation_type[actor_row];
    const s32 inventory_row = inventory_table_find_row(&population->inventory, actor_id);

    (void)world;

    // Joining the line takes the next ticket.
    if (tasks->phase[offset] == 0)
    {
        tasks->phase[offset] = 1;
        tasks->x[offset] = ship->next_ticket[nation]++;
    }

    const s32 place = trade_get_line_place(population, row, nation);
    const IVec2 spot = trade_get_line_spot(nation, place);
    const s32 path_row = path_table_find_row(&population->path, actor_id);
    const PathTable *path = &population->path;
    const int at_spot = path->status[path_row] == PATH_STATUS_IDLE &&
        path->goal_x[path_row] == spot.x &&
        path->goal_y[path_row] == spot.y &&
        path->goal_floor[path_row] == ROOF_FLOOR_NUMBER;

    if (!at_spot)
    {
        tasks->counter[offset] = 0;

        if (path->status[path_row] == PATH_STATUS_UNREACHABLE)
        {
            return TASK_STATUS_FAILED;
        }

        // Moving up means a new route; one on a ladder finishes climbing first.
        if (!actor->is_kinematic[actor_row] && (path->goal_x[path_row] != spot.x || path->goal_y[path_row] != spot.y || path->goal_floor[path_row] != ROOF_FLOOR_NUMBER))
        {
            navigation_request(population, actor_id, spot.x, spot.y, ROOF_FLOOR_NUMBER);
        }

        return TASK_STATUS_RUNNING;
    }

    // Everyone in line faces the trader.
    actor->rotation_target[AXIS_Z][actor_row] = ship->yaw[nation];

    // Only the front of the line deals, and only with the trader at its post.
    if (place > 0 || ship->phase[nation] != SHIP_PHASE_OPEN)
    {
        tasks->counter[offset] = 0;
        return TASK_STATUS_RUNNING;
    }

    const int is_sold_out = ship->ration_stock[nation] <= 0 && ship->water_stock[nation] <= 0;

    // A sold out trader has no use for anything: the line waits for the next ship.
    if (is_sold_out)
    {
        tasks->counter[offset] = 0;
        return TASK_STATUS_RUNNING;
    }

    const s32 components = population->nation_components[nation] + block_get_components(actor->held_block[actor_row]);
    const int can_buy = (ship->ration_stock[nation] > 0 && components >= TRADE_PRICE_RATION) ||
        (ship->water_stock[nation] > 0 && components >= TRADE_PRICE_WATER);

    // Others ahead spent the credit it came with. It steps out rather than hold up the
    // line, and goes to fetch a block.
    if (!can_buy)
    {
        return TASK_STATUS_DONE;
    }

    if (++tasks->counter[offset] < TRADE_DEAL_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    trade_deal(population, actor_row, inventory_row);

    return TASK_STATUS_DONE;
}

// Documented in src/app/trade.h.
TaskStatus
trade_update_store(World *world,
                   Population *population,
                   const s32 row,
                   const s32 actor_row)
{
    InventoryTable *inventory = &population->inventory;
    const NationType nation = population->actor.nation_type[actor_row];
    const s32 inventory_row = inventory_table_find_row(inventory, population->tasks.actor_id[row]);

    (void)world;

    for (s32 index = inventory->item_count[inventory_row] - 1; index >= 0; --index)
    {
        const Item *item = &inventory->item[inventory_row * INVENTORY_CAPACITY + index];

        if (trade_item_is_provision(item))
        {
            population->nation_rations[nation] += item->type == ITEM_TYPE_RATION ? item->quantity : 0;
            population->nation_water[nation] += item->type == ITEM_TYPE_WATER ? item->quantity : 0;

            inventory_table_remove(inventory, inventory_row, index);
        }
    }

    return TASK_STATUS_DONE;
}
