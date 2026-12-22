#include "app/trade.h"

#include <string.h>

#include "app/agent.h"
#include "app/combat.h"
#include "app/constants.h"
#include "app/construction.h"
#include "app/direction.h"
#include "app/held_block.h"
#include "app/navigation.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/world.h"

#include "core/geometry.h"
#include "core/log.h"

const s32 SHIP_PHASE_STEPS[SHIP_PHASE_COUNT] =
{
    SHIP_AWAY_STEPS,
    SHIP_FLIGHT_STEPS,
    SHIP_TRADER_WALK_STEPS,
    SHIP_OPEN_STEPS,
    SHIP_TRADER_WALK_STEPS,
    SHIP_FLIGHT_STEPS
};

const char *const SHIP_PHASE_NAME[SHIP_PHASE_COUNT] =
{
    "away",
    "arriving",
    "docked",
    "open for trade",
    "closing",
    "leaving"
};

static int
trade_has_ships(const Population *population)
{
    return population->ship[0].steps_left > 0;
}

#define TRADE_WAIT_DEPTH_MIN 1
#define TRADE_WAIT_DEPTH_MAX 4
#define TRADE_WAIT_ALONG_MAX 5

#define SHIP_WARNING_COUNT 3

typedef struct ShipWarningRecord
{
    s32 steps_before;
    const char *text;
} ShipWarningRecord;

static const ShipWarningRecord SHIP_WARNING_RECORD[SHIP_WARNING_COUNT] =
{
    { 30 * (s32)FRAMES_PER_SECOND, "Trading ship 30 seconds away" },
    { 10 * (s32)FRAMES_PER_SECOND, "Trading ship 10 seconds away" },
    { 0,                           "Trading ship arriving" }
};

static void
trade_warn_player(Population *population)
{
    if (population->judge_id == AGENT_ID_NONE)
    {
        return;
    }

    const NationType nation = rule_get_judge_nation(population);
    const Ship *ship = &population->ship[nation];
    s32 steps_before = -1;

    switch ((ShipPhase)ship->phase)
    {
        case SHIP_PHASE_AWAY:
            steps_before = ship->steps_left + SHIP_PHASE_STEPS[SHIP_PHASE_ARRIVING];
            break;

        case SHIP_PHASE_ARRIVING:
            steps_before = ship->steps_left;
            break;

        case SHIP_PHASE_UNLOADING:
            steps_before = (
                ship->steps_left == SHIP_PHASE_STEPS[SHIP_PHASE_UNLOADING] ? 0 : -1
            );
            break;

        default:
            break;
    }

    for (s32 index = 0; index < SHIP_WARNING_COUNT; ++index)
    {
        if (steps_before == SHIP_WARNING_RECORD[index].steps_before)
        {
            message_log_send(&population->message, SHIP_WARNING_RECORD[index].text);
        }
    }
}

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

static void
trade_place_ship(Population *population,
                 const NationType nation)
{
    Ship *ship = &population->ship[nation];
    const ShipPhase phase = (ShipPhase)ship->phase;
    const Vec3 dock = trade_get_platform_point(nation, SHIP_DOCK_DEPTH, (f32)ROOF_Z);
    const IBounds2 post = nation_get_layout_bounds(
        nation,
        TOWER_SIZE / 2 + TRADER_STAND_DEPTH,
        TOWER_SIZE / 2 + TRADER_STAND_DEPTH + 1,
        0,
        1
    );
    const Vec3 stand = vec3_make(
        (f32)post.min.x + 0.5f,
        (f32)post.min.y + 0.5f,
        (f32)(ROOF_Z + 1) + TRADER_CENTER_HEIGHT
    );
    const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation]];
    const f32 along_x = (f32)-normal[AXIS_Y];
    const f32 along_y = (f32)normal[AXIS_X];
    const f32 done = 1.0f - (f32)ship->steps_left / (f32)SHIP_PHASE_STEPS[phase];

    f32 flight = 0.0f;
    f32 out = 0.0f;
    f32 turn = 0.0f;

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
            turn = f32_min(done / TRADER_TURN_SHARE, 1.0f);
            out = f32_min(
                1.0f,
                1.0f - (done - TRADER_TURN_SHARE) / (1.0f - TRADER_HOLD_SHARE - TRADER_TURN_SHARE)
            );
            break;

        case SHIP_PHASE_LEAVING:
            flight = done * done;
            turn = 1.0f;
            break;

        default:
            break;
    }

    out = out < 0.0f ? 0.0f : out;

    const f32 height = flight < 0.0f ? -flight : flight;

    ship->position.x = dock.x + along_x * SHIP_FLIGHT_DISTANCE * flight;
    ship->position.y = dock.y + along_y * SHIP_FLIGHT_DISTANCE * flight;
    ship->position.z = dock.z + SHIP_FLIGHT_HEIGHT * height;

    Agent *trader = agent_list_find(&population->agents, ship->trader_id);

    if (trader == NULL)
    {
        return;
    }

    trader->position.x = ship->position.x + (stand.x - ship->position.x) * out;
    trader->position.y = ship->position.y + (stand.y - ship->position.y) * out;
    trader->position.z = ship->position.z + 1.0f + TRADER_CENTER_HEIGHT;

    const f32 trader_yaw = ship->yaw + 180.0f + 180.0f * turn;

    trader->movement_yaw = trader_yaw >= 360.0f ? trader_yaw - 360.0f : trader_yaw;
    trader->rotation_target.z = trader->movement_yaw;
}

static s32
trade_add_trader(Population *population,
                 const NationType nation,
                 const f32 yaw)
{
    Agent *agent = agent_list_add(
        &population->agents,
        AGENT_ROLE_TRADER,
        nation,
        vec3_make(0.0f, 0.0f, 0.0f),
        yaw
    );

    agent->move_speed = 0.0f;
    agent->turn_speed = 0.0f;
    agent->collision_enabled = 0;
    agent->collider_radius = vec3_make(0.30f, 0.30f, TRADER_CENTER_HEIGHT);
    agent->is_grounded = 1;
    agent->is_kinematic = 1;
    population_assign_gender(population, agent);
    population_name_actor(population, agent);

    equipment_wear(agent, combat_make_shield(COMBAT_TRIBAL_LEVEL));
    population_set_specialization(population, agent, SPECIALIZATION_ECONOMIC);

    LOG_INFO("Generated %s trader, ID: %i", NATION_TYPE_NAME[nation], (int)agent->id);

    return agent->id;
}

void
trade_init_ships(Population *population)
{
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation]];
        f32 yaw = f32_to_degrees(f32_atan2((f32)normal[AXIS_Y], (f32)normal[AXIS_X]));

        yaw = yaw < 0.0f ? yaw + 360.0f : yaw;

        Ship *ship = &population->ship[nation];

        memset(ship, 0, sizeof(*ship));

        ship->phase = (u8)SHIP_PHASE_AWAY;
        ship->steps_left = SHIP_FIRST_ARRIVAL_STEPS + nation * SHIP_ARRIVAL_STAGGER_STEPS;
        ship->yaw = yaw;
        ship->trader_id = trade_add_trader(population, (NationType)nation, yaw);

        trade_place_ship(population, (NationType)nation);

        Agent *trader = agent_list_find(&population->agents, ship->trader_id);

        ship->previous_position = ship->position;

        trader->previous_position = trader->position;
        trader->previous_yaw = trader->movement_yaw;
    }
}

void
trade_update_ships(Population *population)
{
    if (!trade_has_ships(population))
    {
        return;
    }

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        Ship *ship = &population->ship[nation];

        if (--ship->steps_left <= 0)
        {
            const ShipPhase next = (ShipPhase)((ship->phase + 1) % SHIP_PHASE_COUNT);

            ship->phase = (u8)next;
            ship->steps_left = SHIP_PHASE_STEPS[next];

            if (next == SHIP_PHASE_ARRIVING)
            {
                ship->ration_stock = SHIP_RATION_STOCK;
                ship->water_stock = SHIP_WATER_STOCK;
            }
        }

        trade_place_ship(population, (NationType)nation);
    }

    trade_warn_player(population);
}

s32
trade_steps_until_open(const Population *population,
                       const NationType nation)
{
    const Ship *ship = &population->ship[nation];
    const ShipPhase phase = (ShipPhase)ship->phase;

    if (phase == SHIP_PHASE_OPEN)
    {
        return 0;
    }

    s32 steps = ship->steps_left;

    for (
        s32 next = (phase + 1) % SHIP_PHASE_COUNT;
        next != SHIP_PHASE_OPEN;
        next = (next + 1) % SHIP_PHASE_COUNT
    )
    {
        steps += SHIP_PHASE_STEPS[next];
    }

    return steps;
}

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

    const IBounds2 platform = nation_get_platform_bounds(nation);

    for (s32 y = platform.min.y; y < platform.max.y; ++y)
    {
        for (s32 x = platform.min.x; x < platform.max.x; ++x)
        {
            for (s32 level = 0; level < STASH_HEIGHT_MAX; ++level)
            {
                value += block_get_components(
                    world_get_block_type(world, x, y, ROOF_Z + 1 + level)
                );
            }
        }
    }

    return value;
}

static int
trade_item_is_provision(const Item *item)
{
    return item->type == ITEM_TYPE_RATION || item->type == ITEM_TYPE_WATER;
}

int
trade_agent_carries_provisions(const Population *population,
                               const Agent *agent)
{
    (void)population;

    for (s32 index = 0; index < agent->item_count; ++index)
    {
        if (trade_item_is_provision(&agent->item[index]))
        {
            return true;
        }
    }

    return false;
}

void
trade_append_store_tasks(const World *world,
                         Population *population,
                         Agent *agent)
{
    const IVec3 storage = nation_get_storage_cell(agent->nation_type);

    (void)population;

    s32 beside_x;
    s32 beside_y;
    if (
        scavenge_find_beside(
            world,
            agent,
            storage.x,
            storage.y,
            ROOF_FLOOR_NUMBER,
            &beside_x,
            &beside_y
        )
    )
    {
        task_append(
            agent,
            TASK_TYPE_WALK,
            beside_x,
            beside_y,
            ROOF_FLOOR_NUMBER,
            0
        );
        task_append(
            agent,
            TASK_TYPE_STORE_PROVISIONS,
            storage.x,
            storage.y,
            ROOF_FLOOR_NUMBER,
            0
        );
    }
}

static void
trade_append_walk_to_platform(Population *population,
                              Agent *agent,
                              const NationType nation)
{
    const s32 depth = TOWER_SIZE / 2 + random_uniform_s32(
        &population->random,
        TRADE_WAIT_DEPTH_MIN,
        TRADE_WAIT_DEPTH_MAX
    );
    const s32 along = random_uniform_s32(
        &population->random,
        -TRADE_WAIT_ALONG_MAX,
        TRADE_WAIT_ALONG_MAX
    );
    const IBounds2 cell = nation_get_layout_bounds(nation, depth, depth + 1, along, along + 1);

    task_append(
        agent,
        TASK_TYPE_WALK,
        cell.min.x,
        cell.min.y,
        ROOF_FLOOR_NUMBER,
        0
    );
}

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

void
trade_plan(World *world,
           Population *population,
           Agent *agent)
{
    const NationType nation = agent->nation_type;
    const int has_room = inventory_count_quantity(agent) < INVENTORY_CAPACITY;

    construction_return_load(population, agent);

    if (trade_agent_carries_provisions(population, agent))
    {
        trade_append_store_tasks(world, population, agent);
        return;
    }

    if (
        agent->held_block != BLOCK_TYPE_NONE &&
        block_get_components(agent->held_block) == 0
    )
    {
        if (!scavenge_append_stash_tasks(world, population, agent))
        {
            task_append(
                agent,
                TASK_TYPE_PAUSE,
                0,
                0,
                ROOF_FLOOR_NUMBER,
                STASH_WAIT_STEPS
            );
        }

        return;
    }

    if (
        has_room &&
        (
            agent->held_block != BLOCK_TYPE_NONE ||
            population->nation_components[nation] >= TRADE_PRICE_WATER
        )
    )
    {
        task_append(agent, TASK_TYPE_OFFER, 0, 0, ROOF_FLOOR_NUMBER, 0);
        return;
    }

    s32 x;
    s32 y;
    s32 beside_x;
    s32 beside_y;
    if (
        has_room &&
        (
            trade_find_platform_stock(world, nation, &x, &y) ||
            trade_find_pile(world, nation, &x, &y)
        ) &&
        scavenge_find_beside(
            world,
            agent,
            x,
            y,
            ROOF_FLOOR_NUMBER,
            &beside_x,
            &beside_y
        )
    )
    {
        task_append(
            agent,
            TASK_TYPE_WALK,
            beside_x,
            beside_y,
            ROOF_FLOOR_NUMBER,
            0
        );
        task_append(
            agent,
            TASK_TYPE_TAKE_BLOCK,
            x,
            y,
            ROOF_FLOOR_NUMBER,
            0
        );
        return;
    }

    trade_append_walk_to_platform(population, agent, nation);
    task_append(
        agent, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER,
        random_uniform_s32(&population->random, WANDER_PAUSE_STEPS_MIN, WANDER_PAUSE_STEPS_MAX)
    );
}

TaskStatus
trade_update_take_block(World *world,
                        Population *population,
                        Agent *agent)
{
    const s32 x = agent->task[0].x;
    const s32 y = agent->task[0].y;
    const s32 z = scavenge_find_top_resource(world, x, y, ROOF_FLOOR_NUMBER);

    (void)population;

    if (z >= 0)
    {
        held_block_pick_up(world, agent, x, y, z);
    }

    return TASK_STATUS_DONE;
}

static int
trade_buy_one(Population *population,
              const NationType nation,
              Agent *agent,
              const ItemType type)
{
    Ship *ship = &population->ship[nation];
    s32 *stock = type == ITEM_TYPE_RATION ? &ship->ration_stock : &ship->water_stock;
    const s32 price = type == ITEM_TYPE_RATION ? TRADE_PRICE_RATION : TRADE_PRICE_WATER;

    if (*stock <= 0 || population->nation_components[nation] < price)
    {
        return false;
    }

    const Item item = item_make(type, ITEM_AMOUNT_START, ITEM_QUALITY_START);

    if (!inventory_add(agent, item))
    {
        return false;
    }

    --*stock;
    population->nation_components[nation] -= price;

    return true;
}

s32
trade_get_line_place(const Population *population,
                     const Agent *agent,
                     const NationType nation)
{
    const s32 ticket = agent->task[0].x;
    s32 place = 0;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *other = &population->agents.agent[index];

        if (
            other->task_count > 0 &&
            other->task[0].type == TASK_TYPE_OFFER &&
            other->task[0].phase != 0 &&
            other->task[0].x < ticket &&
            other->nation_type == nation
        )
        {
            ++place;
        }
    }

    return place;
}

IVec2
trade_get_line_spot(const NationType nation,
                    const s32 place)
{
    const s32 spot = s32_min(place, TRADE_LINE_PLACE_MAX);
    const s32 depth = TOWER_SIZE / 2 + TRADER_STAND_DEPTH - (spot + 1) * TRADE_LINE_SPACING;
    const IBounds2 cell = nation_get_layout_bounds(nation, depth, depth + 1, 0, 1);

    return cell.min;
}

static void
trade_deal(Population *population,
           Agent *agent)
{
    const NationType nation = agent->nation_type;

    population->nation_components[nation] += block_get_components(agent->held_block);
    agent->held_block = BLOCK_TYPE_NONE;

    int bought = true;

    while (
        bought &&
        inventory_count_quantity(agent) < INVENTORY_CAPACITY
    )
    {
        s32 carried_rations = population->nation_rations[nation];
        s32 carried_water = population->nation_water[nation];

        for (s32 index = 0; index < agent->item_count; ++index)
        {
            const Item *item = &agent->item[index];

            carried_rations += item->type == ITEM_TYPE_RATION ? item->quantity : 0;
            carried_water += item->type == ITEM_TYPE_WATER ? item->quantity : 0;
        }

        const ItemType first = (
            carried_water <= carried_rations ? ITEM_TYPE_WATER : ITEM_TYPE_RATION
        );
        const ItemType second = first == ITEM_TYPE_WATER ? ITEM_TYPE_RATION : ITEM_TYPE_WATER;
        bought = (
            trade_buy_one(population, nation, agent, first) ||
            trade_buy_one(population, nation, agent, second)
        );
    }
}

TaskStatus
trade_update_offer(World *world,
                   Population *population,
                   Agent *agent)
{
    Ship *ship = &population->ship[agent->nation_type];
    Task *task = &agent->task[0];
    const NationType nation = agent->nation_type;

    (void)world;

    if (task->phase == 0)
    {
        task->phase = 1;
        task->x = ship->next_ticket++;
    }

    const s32 place = trade_get_line_place(population, agent, nation);
    const IVec2 spot = trade_get_line_spot(nation, place);
    const Path *path = &agent->path;
    const int at_spot = path->status == PATH_STATUS_IDLE &&
        path->goal_x == spot.x &&
        path->goal_y == spot.y &&
        path->goal_floor == ROOF_FLOOR_NUMBER;

    if (!at_spot)
    {
        task->counter = 0;

        if (path->status == PATH_STATUS_UNREACHABLE)
        {
            return TASK_STATUS_FAILED;
        }

        if (
            !agent->is_kinematic &&
            (
                path->goal_x != spot.x ||
                path->goal_y != spot.y ||
                path->goal_floor != ROOF_FLOOR_NUMBER
            )
        )
        {
            navigation_request(population, agent, spot.x, spot.y, ROOF_FLOOR_NUMBER);
        }

        return TASK_STATUS_RUNNING;
    }

    agent->rotation_target.z = ship->yaw;

    if (place > 0 || ship->phase != SHIP_PHASE_OPEN)
    {
        task->counter = 0;
        return TASK_STATUS_RUNNING;
    }

    const int is_sold_out = ship->ration_stock <= 0 && ship->water_stock <= 0;

    if (is_sold_out)
    {
        task->counter = 0;
        return TASK_STATUS_RUNNING;
    }

    const s32 components = (
        population->nation_components[nation] +
        block_get_components(agent->held_block)
    );
    const int can_buy = (ship->ration_stock > 0 && components >= TRADE_PRICE_RATION) ||
        (ship->water_stock > 0 && components >= TRADE_PRICE_WATER);

    if (!can_buy)
    {
        return TASK_STATUS_DONE;
    }

    if (++task->counter < TRADE_DEAL_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    trade_deal(population, agent);

    return TASK_STATUS_DONE;
}

TaskStatus
trade_update_store(World *world,
                   Population *population,
                   Agent *agent)
{
    const NationType nation = agent->nation_type;

    (void)world;

    for (s32 index = agent->item_count - 1; index >= 0; --index)
    {
        const Item *item = &agent->item[index];

        if (trade_item_is_provision(item))
        {
            population->nation_rations[nation] += (
                item->type == ITEM_TYPE_RATION ? item->quantity : 0
            );
            population->nation_water[nation] += item->type == ITEM_TYPE_WATER ? item->quantity : 0;

            inventory_remove(agent, index);
        }
    }

    return TASK_STATUS_DONE;
}
