#include "app/immigration.h"

#include <SDL3/SDL_stdinc.h>

#include "app/agent.h"
#include "app/clock.h"
#include "app/constants.h"
#include "app/direction.h"
#include "app/item.h"
#include "app/life.h"
#include "app/population.h"
#include "app/trade.h"
#include "app/world.h"

static s32
immigration_count_members(const Population *population,
                          const NationType nation)
{
    s32 count = 0;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        count += (
            agent->role == AGENT_ROLE_MEMBER &&
            agent->condition == AGENT_CONDITION_ALIVE &&
            agent->nation_type == nation
        );
    }

    return count;
}

static int
immigration_is_players(const Population *population,
                       const NationType nation)
{
    const Agent *judge = agent_list_find(&population->agents, population->judge_id);

    return judge != NULL && judge->nation_type == nation;
}

static void
immigration_place_ship(ImmigrantShip *ship,
                       const NationType nation)
{
    const Vec3 dock = trade_get_platform_point(nation, SHIP_DOCK_DEPTH, (f32)ROOF_Z);
    const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation]];
    const ShipPhase phase = (ShipPhase)ship->phase;
    f32 flight = phase == SHIP_PHASE_AWAY ? -1.0f : 0.0f;

    if (phase == SHIP_PHASE_ARRIVING || phase == SHIP_PHASE_LEAVING)
    {
        const f32 done = 1.0f - (f32)ship->steps_left / (f32)SHIP_FLIGHT_STEPS;

        flight = phase == SHIP_PHASE_LEAVING ? done * done : -(1.0f - done) * (1.0f - done);
    }

    ship->position.x = dock.x - (f32)normal[AXIS_Y] * SHIP_FLIGHT_DISTANCE * flight;
    ship->position.y = dock.y + (f32)normal[AXIS_X] * SHIP_FLIGHT_DISTANCE * flight;
    ship->position.z = dock.z + SHIP_FLIGHT_HEIGHT * (flight < 0.0f ? -flight : flight);
}

void
immigration_init_ships(Population *population)
{
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        ImmigrantShip *ship = &population->immigrant_ship[nation];

        SDL_memset(ship, 0, sizeof(*ship));

        ship->phase = (u8)SHIP_PHASE_AWAY;
        ship->steps_left = random_uniform_s32(
            &population->immigrant_random,
            IMMIGRANT_FIRST_STEPS_MIN,
            IMMIGRANT_FIRST_STEPS_MAX);
        ship->yaw = population->ship[nation].yaw;

        immigration_place_ship(ship, (NationType)nation);

        ship->previous_position = ship->position;
    }
}

static IVec3
immigration_find_landing(const World *world,
                         const NationType nation,
                         const s32 passenger)
{
    for (s32 step = passenger; step < PLATFORM_SIZE_X / 2; ++step)
    {
        const IBounds2 cell = nation_get_layout_bounds(
            nation,
            TOWER_SIZE / 2 + TRADER_STAND_DEPTH,
            TOWER_SIZE / 2 + TRADER_STAND_DEPTH + 1,
            2 + step,
            3 + step);

        if (world_is_standable(world, cell.min.x, cell.min.y, ROOF_FLOOR_NUMBER))
        {
            return ivec3_make(cell.min.x, cell.min.y, nation_get_home(nation).z);
        }
    }

    return nation_get_home(nation);
}

static void
immigration_land(const World *world,
                 Population *population,
                 const NationType nation,
                 const s32 passenger)
{
    if (
        !population_has_room_for_actor(population, nation) ||
        immigration_count_members(population, nation) >= IMMIGRATION_MEMBER_MAX
    )
    {
        return;
    }

    const IVec3 cell = immigration_find_landing(world, nation, passenger);
    const s64 now = (s64)clock_get_world_seconds(&world->clock);
    Agent *agent = population_spawn_agent(
        population,
        nation,
        vec3_make((f32)cell.x + 0.5f, (f32)cell.y + 0.5f, (f32)cell.z),
        0.0f);

    life_init_age(population, agent, now);
    inventory_add(agent, item_make(ITEM_TYPE_RATION, ITEM_AMOUNT_START, ITEM_QUALITY_START));
    inventory_add(agent, item_make(ITEM_TYPE_WATER, ITEM_AMOUNT_START, ITEM_QUALITY_START));
    ++population->nation_joined_count[nation];

    if (immigration_is_players(population, nation))
    {
        char text[MESSAGE_TEXT_CAPACITY];
        char name[MESSAGE_TEXT_CAPACITY];

        population_write_name(population, agent, name, sizeof(name));

        SDL_snprintf(
            text,
            sizeof(text),
            "%s, %d, has come to join your people.",
            name[0] != '\0' ? name : "A newcomer",
            (int)life_get_age(population, agent, now));
        message_log_send(&population->message, text);
    }
}

static int
immigration_can_arrive(const Population *population,
                       const NationType nation)
{
    const Ship *trader = &population->ship[nation];

    return (
        population->immigration_is_enabled &&
        trader->phase == SHIP_PHASE_AWAY &&
        trader->steps_left > 2 * SHIP_FLIGHT_STEPS + IMMIGRANT_DOCK_STEPS &&
        immigration_count_members(population, nation) < IMMIGRATION_MEMBER_MAX
    );
}

void
immigration_update(World *world,
                   Population *population)
{
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        ImmigrantShip *ship = &population->immigrant_ship[nation];

        if (--ship->steps_left <= 0)
        {
            switch ((ShipPhase)ship->phase)
            {
                case SHIP_PHASE_AWAY:
                    if (!immigration_can_arrive(population, (NationType)nation))
                    {
                        ship->steps_left = IMMIGRANT_RETRY_STEPS;
                        break;
                    }

                    ship->phase = (u8)SHIP_PHASE_ARRIVING;
                    ship->steps_left = SHIP_FLIGHT_STEPS;
                    ship->passenger_count = random_uniform_s32(
                        &population->immigrant_random,
                        1,
                        IMMIGRANT_GROUP_MAX);

                    if (immigration_is_players(population, (NationType)nation))
                    {
                        message_log_send(
                            &population->message,
                            "A ship carrying newcomers is arriving");
                    }
                    break;

                case SHIP_PHASE_ARRIVING:
                    ship->phase = (u8)SHIP_PHASE_OPEN;
                    ship->steps_left = IMMIGRANT_DOCK_STEPS;

                    for (s32 i = 0; i < ship->passenger_count; ++i)
                    {
                        immigration_land(world, population, (NationType)nation, i);
                    }

                    ship->passenger_count = 0;
                    break;

                case SHIP_PHASE_OPEN:
                    ship->phase = (u8)SHIP_PHASE_LEAVING;
                    ship->steps_left = SHIP_FLIGHT_STEPS;
                    break;

                default:
                    ship->phase = (u8)SHIP_PHASE_AWAY;
                    ship->steps_left = random_uniform_s32(
                        &population->immigrant_random,
                        IMMIGRANT_AWAY_STEPS_MIN,
                        IMMIGRANT_AWAY_STEPS_MAX);
                    break;
            }
        }

        immigration_place_ship(ship, (NationType)nation);
    }
}
