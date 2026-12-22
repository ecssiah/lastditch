#include "app/raider.h"

#include "app/agent.h"
#include "app/combat.h"
#include "app/direction.h"
#include "app/navigation.h"
#include "app/population.h"
#include "app/scavenge.h"
#include "app/world.h"
#include "core/geometry.h"
#include "core/log.h"

#define RAIDER_PLACE_ATTEMPTS 64

static s32
raider_get_floors_past_near(const s32 floor_number)
{
    return s32_max(0, ROOF_FLOOR_NUMBER - RAIDER_NEAR_FLOOR_COUNT - floor_number);
}

s32
raider_get_floor_quota(const s32 floor_number)
{
    if (floor_number < 0 || floor_number >= ROOF_FLOOR_NUMBER)
    {
        return 0;
    }

    const s32 past = raider_get_floors_past_near(floor_number);

    return RAIDER_FLOOR_QUOTA_BASE + (past + 1) / RAIDER_FLOORS_PER_QUOTA;
}

s32
raider_get_floor_level(const s32 floor_number)
{
    const s32 past = raider_get_floors_past_near(floor_number);

    return past == 0
        ? RAIDER_LEVEL_BASE
        : RAIDER_DEEP_LEVEL_BASE + (past - 1) * RAIDER_LEVELS_PER_DEEP_FLOOR;
}

s32
raider_count_on_floor(const Population *population,
                      const s32 floor_number)
{
    s32 count = 0;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        count += (
            agent->role == AGENT_ROLE_RAIDER &&
            agent->condition == AGENT_CONDITION_ALIVE &&
            agent->home_floor == floor_number &&
            !agent->stays_put &&
            agent->stay_steps > 0
        );
    }

    return count;
}

Agent *
raider_spawn(Population *population,
             const s32 floor_number,
             const s32 x,
             const s32 y,
             const f32 yaw)
{
    return raider_spawn_at_level(
        population,
        floor_number,
        x,
        y,
        yaw,
        raider_get_floor_level(floor_number));
}

Agent *
raider_spawn_at_level(Population *population,
                      const s32 floor_number,
                      const s32 x,
                      const s32 y,
                      const f32 yaw,
                      const s32 level)
{
    const Vec3 position = vec3_make(
        (f32)x + 0.5f,
        (f32)y + 0.5f,
        (f32)(world_get_height(floor_number) + 1) + RAIDER_CENTER_HEIGHT);

    Agent *agent = agent_list_add(
        &population->agents,
        AGENT_ROLE_RAIDER,
        NATION_TYPE_NONE,
        position,
        yaw
    );

    agent->move_speed = ACTOR_DEFAULT_MOVE_SPEED * RAIDER_SPEED_SHARE;
    agent->collider_radius = vec3_make(0.40f, 0.40f, 0.90f);

    population_assign_gender(population, agent);

    agent->level = level;
    agent->home_floor = floor_number;
    agent->stay_steps = random_uniform_s32(
        &population->hostile_random,
        RAIDER_STAY_STEPS_MIN,
        RAIDER_STAY_STEPS_MAX);

    equipment_wear(agent, combat_make_firearm(level));
    equipment_wear(agent, combat_make_shield(level));

    return agent;
}

static int
raider_find_place(const World *world,
                  Population *population,
                  const s32 floor_number,
                  s32 *x,
                  s32 *y)
{
    const AreaList *area = &world->area;
    Random *random = &population->hostile_random;
    s32 floor_count = 0;
    const s32 *floor_indices = area_floor_index_get_indices(
        &world->area_floor_index,
        area,
        floor_number,
        &floor_count);
    s32 count = 0;

    for (s32 index = 0; index < floor_count; ++index)
    {
        count += (
            area->area[floor_indices[index]].area_type == AREA_TYPE_FREE ||
            area->area[floor_indices[index]].area_type == AREA_TYPE_ROOM
        );
    }

    for (s32 attempt = 0; attempt < RAIDER_PLACE_ATTEMPTS && count > 0; ++attempt)
    {
        s32 chosen = random_uniform_s32(random, 0, count - 1);
        const Area *chosen_area = NULL;

        for (s32 index = 0; index < floor_count && chosen_area == NULL; ++index)
        {
            const Area *candidate = &area->area[floor_indices[index]];

            if ((candidate->area_type == AREA_TYPE_FREE ||
                 candidate->area_type == AREA_TYPE_ROOM) &&
                chosen-- == 0)
            {
                chosen_area = candidate;
            }
        }

        const s32 cell_x = random_uniform_s32(
            random,
            chosen_area->bounds.min.x,
            chosen_area->bounds.max.x - 1);
        const s32 cell_y = random_uniform_s32(
            random,
            chosen_area->bounds.min.y,
            chosen_area->bounds.max.y - 1);

        if (world_is_standable(world, cell_x, cell_y, floor_number) &&
            world_find_area(world, cell_x, cell_y, floor_number) == chosen_area)
        {
            *x = cell_x;
            *y = cell_y;

            return true;
        }
    }

    return false;
}

static void
raider_place_all(const World *world,
                 Population *population)
{
    for (s32 floor_number = 0; floor_number < ROOF_FLOOR_NUMBER; ++floor_number)
    {
        for (s32 index = 0; index < raider_get_floor_quota(floor_number); ++index)
        {
            s32 x;
            s32 y;

            if (population_has_room_for_actor(population) &&
                raider_find_place(world, population, floor_number, &x, &y))
            {
                Agent *agent = raider_spawn(
                    population,
                    floor_number,
                    x,
                    y,
                    random_uniform_f32(&population->hostile_random, 0.0f, 360.0f));

                agent->stay_steps = random_uniform_s32(
                    &population->hostile_random,
                    1,
                    RAIDER_STAY_STEPS_MAX);
            }
        }
    }

    LOG_INFO("RAIDERS PLACED: %i actors", (int)population->agents.count);
}

typedef struct HoverbikeRoute
{
    Vec3 hover;
    Vec3 approach;
    Vec3 start;
    Vec3 departure;
    Vec3 end;
    f32 yaw;
} HoverbikeRoute;

static HoverbikeRoute
raider_get_route(const World *world,
                 const s32 breach)
{
    const Breach *gap = &world->breach[breach];
    const s32 *normal = DIRECTION_NORMAL[gap->direction];
    const Vec3 out = vec3_make((f32)normal[AXIS_X], (f32)normal[AXIS_Y], 0.0f);
    const Vec3 along = vec3_make(-out.y, out.x, 0.0f);
    const Vec3 inside = vec3_make(
        (f32)gap->x + 0.5f,
        (f32)gap->y + 0.5f,
        (f32)(world_get_height(gap->floor_number) + 1) - HOVERBIKE_DECK_HEIGHT
    );
    const f32 middle = 1.0f + (f32)SKYLINE_STREET_WIDTH * 0.5f;
    const Vec3 rise = vec3_make(0.0f, 0.0f, HOVERBIKE_FLIGHT_RISE);
    HoverbikeRoute route;

    route.hover = vec3_add(inside, vec3_scale(1.0f + HOVERBIKE_STANDOFF, out));
    route.approach = vec3_add(
        vec3_add(inside, vec3_scale(middle, out)),
        vec3_scale(-HOVERBIKE_APPROACH_LENGTH, along));
    route.departure = vec3_add(
        vec3_add(inside, vec3_scale(middle, out)),
        vec3_scale(HOVERBIKE_APPROACH_LENGTH, along));
    route.start = vec3_add(
        vec3_add(route.approach, vec3_scale(-HOVERBIKE_STREET_DISTANCE, along)),
        rise);
    route.end = vec3_add(
        vec3_add(route.departure, vec3_scale(HOVERBIKE_STREET_DISTANCE, along)),
        rise);
    route.yaw = f32_to_degrees(f32_atan2(along.y, along.x));
    route.yaw = route.yaw < 0.0f ? route.yaw + 360.0f : route.yaw;

    return route;
}

static Vec3
raider_get_flight_point(const Vec3 hover,
                        const Vec3 turn,
                        const Vec3 far,
                        const f32 distance)
{
    const f32 diagonal = vec3_length(vec3_subtract(turn, hover));
    const f32 street = vec3_length(vec3_subtract(far, turn));

    if (distance <= diagonal)
    {
        return vec3_lerp(hover, turn, f32_max(distance, 0.0f) / diagonal);
    }

    return vec3_lerp(turn, far, f32_min((distance - diagonal) / street, 1.0f));
}

static void
raider_place_rider(const World *world,
                   Population *population,
                   const s32 slot)
{
    Hoverbike *hoverbike = &population->hoverbike[slot];
    const Breach *breach = world->breach;
    const s32 breach_index = hoverbike->breach;
    const f32 yaw = f32_to_radians(hoverbike->yaw);
    const Vec3 cabin = vec3_make(
        hoverbike->position.x + f32_cos(yaw) * HOVERBIKE_CABIN_OFFSET,
        hoverbike->position.y + f32_sin(yaw) * HOVERBIKE_CABIN_OFFSET,
        hoverbike->position.z + HOVERBIKE_DECK_HEIGHT + RAIDER_CENTER_HEIGHT
    );
    const Vec3 inside = vec3_make(
        (f32)breach[breach_index].x + 0.5f,
        (f32)breach[breach_index].y + 0.5f,
        (f32)(world_get_height(breach[breach_index].floor_number) + 1) + RAIDER_CENTER_HEIGHT
    );
    f32 out = 0.0f;

    if (hoverbike->phase == HOVERBIKE_PHASE_UNLOADING)
    {
        const f32 done = 1.0f - (f32)hoverbike->steps_left / (f32)HOVERBIKE_UNLOAD_STEPS;
        const f32 walk = 1.0f - HOVERBIKE_HOLD_SHARE;

        out = hoverbike->passenger_id == AGENT_ID_NONE
            ? (done - HOVERBIKE_HOLD_SHARE) / walk
            : 1.0f - done / walk;
        out = f32_clamp(out, 0.0f, 1.0f);
    }

    const Vec3 position = vec3_lerp(cabin, inside, out);

    hoverbike->rider_position = position;
}

static void
raider_place_hoverbike(const World *world,
                       Population *population,
                       const s32 slot)
{
    Hoverbike *hoverbike = &population->hoverbike[slot];
    const HoverbikeRoute route = raider_get_route(world, hoverbike->breach);
    const HoverbikePhase phase = (HoverbikePhase)hoverbike->phase;
    const f32 left = (f32)hoverbike->steps_left / (f32)HOVERBIKE_FLIGHT_STEPS;
    const f32 share = phase == HOVERBIKE_PHASE_ARRIVING
        ? left
        : phase == HOVERBIKE_PHASE_LEAVING
            ? 1.0f - left
            : 0.0f;
    const Vec3 turn = phase == HOVERBIKE_PHASE_LEAVING ? route.departure : route.approach;
    const Vec3 far = phase == HOVERBIKE_PHASE_LEAVING ? route.end : route.start;
    const f32 length =
        vec3_length(vec3_subtract(turn, route.hover)) +
        vec3_length(vec3_subtract(far, turn));
    const Vec3 position = raider_get_flight_point(route.hover, turn, far, length * share * share);

    hoverbike->yaw = route.yaw;
    hoverbike->position = position;

    raider_place_rider(world, population, slot);
}

static int
raider_launch_hoverbike(const World *world,
                        Population *population,
                        const s32 breach,
                        const s32 passenger_id)
{
    s32 slot = INDEX_NONE;

    for (s32 index = 0; index < HOVERBIKE_CAPACITY && slot == INDEX_NONE; ++index)
    {
        slot = population->hoverbike[index].is_active ? INDEX_NONE : index;
    }

    if (slot == INDEX_NONE)
    {
        return false;
    }

    Hoverbike *hoverbike = &population->hoverbike[slot];

    hoverbike->is_active = 1;
    hoverbike->phase = (u8)HOVERBIKE_PHASE_ARRIVING;
    hoverbike->steps_left = HOVERBIKE_FLIGHT_STEPS;
    hoverbike->breach = breach;
    hoverbike->passenger_id = passenger_id;
    hoverbike->has_rider = (u8)(passenger_id == AGENT_ID_NONE);
    raider_place_hoverbike(world, population, slot);

    hoverbike->previous_yaw = hoverbike->yaw;
    hoverbike->previous_position = hoverbike->position;
    hoverbike->previous_rider_position = hoverbike->rider_position;

    return true;
}

static void
raider_send_wave(const World *world,
                 Population *population)
{
    s32 arriving = 0;

    if (world->breach_count == 0)
    {
        return;
    }

    for (s32 index = 0; index < HOVERBIKE_CAPACITY; ++index)
    {
        const Hoverbike *hoverbike = &population->hoverbike[index];

        arriving += hoverbike->is_active && hoverbike->passenger_id == AGENT_ID_NONE;
    }

    for (s32 floor_number = 0; floor_number < TOWER_FLOOR_COUNT; ++floor_number)
    {
        s32 coming = 0;

        for (s32 index = 0; index < HOVERBIKE_CAPACITY; ++index)
        {
            const Hoverbike *hoverbike = &population->hoverbike[index];

            coming += (
                hoverbike->is_active &&
                hoverbike->passenger_id == AGENT_ID_NONE &&
                world->breach[hoverbike->breach].floor_number == floor_number
            );
        }

        const s32 missing =
            raider_get_floor_quota(floor_number) -
            raider_count_on_floor(population, floor_number) -
            coming;

        for (s32 arrival = 0; arrival < missing && arrival < RAIDER_ARRIVALS_PER_WAVE; ++arrival)
        {
            if (population->agents.count + arriving >= population->agents.capacity)
            {
                return;
            }

            const s32 breach =
                floor_number * BREACHES_PER_FLOOR +
                random_uniform_s32(&population->hostile_random, 0, BREACHES_PER_FLOOR - 1);

            if (!raider_launch_hoverbike(world, population, breach, AGENT_ID_NONE))
            {
                return;
            }

            ++arriving;
        }
    }
}

void
raider_update_stays(Population *population)
{
    AgentList *agents = &population->agents;
    s32 surplus[TOWER_FLOOR_COUNT];

    if (!population->raiders_are_enabled)
    {
        return;
    }

    for (s32 floor_number = 0; floor_number < TOWER_FLOOR_COUNT; ++floor_number)
    {
        surplus[floor_number] = -raider_get_floor_quota(floor_number);
    }

    for (s32 index = 0; index < agents->count; ++index)
    {
        const Agent *agent = &agents->agent[index];
        const s32 floor_number = agent->home_floor;

        if (agent->role == AGENT_ROLE_RAIDER &&
            agent->condition == AGENT_CONDITION_ALIVE &&
            !agent->stays_put &&
            agent->stay_steps > 0 &&
            floor_number >= 0 &&
            floor_number < TOWER_FLOOR_COUNT)
        {
            ++surplus[floor_number];
        }
    }

    for (s32 index = 0; index < agents->count; ++index)
    {
        Agent *agent = &agents->agent[index];

        if (agent->role != AGENT_ROLE_RAIDER ||
            agent->condition != AGENT_CONDITION_ALIVE ||
            agent->stays_put)
        {
            continue;
        }

        const s32 floor_number = agent->home_floor;

        if (agent->stay_steps <= 0)
        {
            continue;
        }

        agent->stay_steps = s32_max(0, agent->stay_steps - DECISION_STEPS);

        if (agent->stay_steps <= 0)
        {
            surplus[floor_number] -= 1;
            continue;
        }

        if (surplus[floor_number] > 0 && agent->target_id == AGENT_ID_NONE)
        {
            agent->stay_steps = 0;
            surplus[floor_number] -= 1;
        }
    }
}

static int
raider_is_at_breach(const World *world,
                    const Agent *agent,
                    const s32 breach)
{
    const f32 dx = agent->position.x - ((f32)world->breach[breach].x + 0.5f);
    const f32 dy = agent->position.y - ((f32)world->breach[breach].y + 0.5f);

    return agent->condition == AGENT_CONDITION_ALIVE &&
        world_get_floor((s32)f32_floor(agent->position.z)) ==
            world->breach[breach].floor_number &&
        dx * dx + dy * dy <= RAIDER_BOARD_REACH * RAIDER_BOARD_REACH;
}

static void
raider_update_hoverbikes(const World *world,
                         Population *population)
{
    const Breach *breach = world->breach;

    for (s32 slot = 0; slot < HOVERBIKE_CAPACITY; ++slot)
    {
        Hoverbike *hoverbike = &population->hoverbike[slot];

        if (!hoverbike->is_active)
        {
            continue;
        }

        int is_boarding = false;

        if (--hoverbike->steps_left <= 0)
        {
            const HoverbikePhase phase = (HoverbikePhase)hoverbike->phase;
            const s32 breach_index = hoverbike->breach;
            const int is_bringing = hoverbike->passenger_id == AGENT_ID_NONE;

            if (phase == HOVERBIKE_PHASE_LEAVING)
            {
                hoverbike->is_active = 0;

                continue;
            }

            const int is_leaving =
                phase == HOVERBIKE_PHASE_UNLOADING ||
                (is_bringing && !population_has_room_for_actor(population));

            if (phase == HOVERBIKE_PHASE_ARRIVING && !is_bringing)
            {
                const Agent *passenger = agent_list_find(
                    &population->agents,
                    hoverbike->passenger_id);

                if (passenger != NULL &&
                    raider_is_at_breach(world, passenger, breach_index))
                {
                    population_remove_actor(population, hoverbike->passenger_id);

                    hoverbike->has_rider = 1;
                    is_boarding = true;
                }
            }

            if (phase == HOVERBIKE_PHASE_UNLOADING &&
                is_bringing &&
                population_has_room_for_actor(population))
            {
                const f32 inward = hoverbike->yaw + 90.0f;

                raider_spawn(
                    population,
                    breach[breach_index].floor_number,
                    breach[breach_index].x,
                    breach[breach_index].y,
                    inward >= 360.0f ? inward - 360.0f : inward);

                hoverbike->has_rider = 0;
            }

            if (is_leaving)
            {
                hoverbike->phase = (u8)HOVERBIKE_PHASE_LEAVING;
                hoverbike->steps_left = HOVERBIKE_FLIGHT_STEPS;
            }
            else
            {
                hoverbike->phase = (u8)HOVERBIKE_PHASE_UNLOADING;
                hoverbike->steps_left = HOVERBIKE_UNLOAD_STEPS;
            }
        }

        raider_place_hoverbike(world, population, slot);

        if (is_boarding)
        {
            hoverbike->previous_rider_position = hoverbike->rider_position;
        }
    }
}

int
raider_send_hoverbike(const World *world,
                      Population *population,
                      const s32 breach)
{
    return (
        population_has_room_for_actor(population) &&
        raider_launch_hoverbike(world, population, breach, AGENT_ID_NONE)
    );
}

void
raider_update(const World *world,
              Population *population)
{
    if (!population->raiders_are_enabled)
    {
        return;
    }

    if (!population->raiders_are_placed)
    {
        raider_place_all(world, population);

        population->raiders_are_placed = 1;
        population->raider_arrival_wait = RAIDER_ARRIVAL_STEPS;
    }

    raider_update_hoverbikes(world, population);

    if (--population->raider_arrival_wait <= 0)
    {
        population->raider_arrival_wait = RAIDER_ARRIVAL_STEPS;

        raider_send_wave(world, population);
    }
}

void
raider_plan(World *world,
            Population *population,
            Agent *agent)
{
    const s32 floor_number = agent->home_floor;

    if (agent->target_id != AGENT_ID_NONE)
    {
        task_append(agent, TASK_TYPE_ENGAGE, 0, 0, floor_number, 0);

        return;
    }

    if (!agent->stays_put && agent->stay_steps <= 0)
    {
        s32 nearest = floor_number * BREACHES_PER_FLOOR;
        f32 nearest_distance = f32_infinity();

        for (
            s32 breach = floor_number * BREACHES_PER_FLOOR;
            breach < (floor_number + 1) * BREACHES_PER_FLOOR;
            ++breach)
        {
            const f32 dx = agent->position.x - (f32)world->breach[breach].x;
            const f32 dy = agent->position.y - (f32)world->breach[breach].y;

            if (dx * dx + dy * dy < nearest_distance)
            {
                nearest = breach;
                nearest_distance = dx * dx + dy * dy;
            }
        }

        task_append(agent, TASK_TYPE_DEPART, nearest, 0, floor_number, 0);

        return;
    }

    if (agent->stays_put)
    {
        task_append(agent, TASK_TYPE_PAUSE, 0, 0, floor_number, RAIDER_PAUSE_STEPS_MIN);

        return;
    }

    if (combat_append_loot_tasks(world, population, agent))
    {
        return;
    }

    task_append(agent, TASK_TYPE_WANDER, 0, 0, floor_number, SCAVENGE_LIMIT_NONE);
    task_append(
        agent, TASK_TYPE_PAUSE, 0, 0, floor_number,
        random_uniform_s32(
            &population->hostile_random,
            RAIDER_PAUSE_STEPS_MIN,
            RAIDER_PAUSE_STEPS_MAX)
    );
}

TaskStatus
raider_update_depart(World *world,
                     Population *population,
                     Agent *agent)
{
    Task *task = &agent->task[0];
    const s32 actor_id = agent->id;
    const s32 breach = task->x;
    const u8 status = agent->path.status;

    if (task->phase == 0)
    {
        task->phase = 1;

        navigation_request(
            population,
            agent,
            world->breach[breach].x,
            world->breach[breach].y,
            world->breach[breach].floor_number);

        return TASK_STATUS_RUNNING;
    }

    if (task->phase == 1)
    {
        if (status == PATH_STATUS_UNREACHABLE)
        {
            return TASK_STATUS_FAILED;
        }

        if (status != PATH_STATUS_IDLE)
        {
            return TASK_STATUS_RUNNING;
        }

        if (!raider_is_at_breach(world, agent, breach))
        {
            return TASK_STATUS_FAILED;
        }

        task->phase = 2;
    }

    for (s32 index = 0; index < HOVERBIKE_CAPACITY; ++index)
    {
        const Hoverbike *hoverbike = &population->hoverbike[index];

        if (hoverbike->is_active &&
            hoverbike->passenger_id == actor_id &&
            hoverbike->phase != HOVERBIKE_PHASE_LEAVING)
        {
            return TASK_STATUS_RUNNING;
        }
    }

    raider_launch_hoverbike(world, population, breach, actor_id);

    return TASK_STATUS_RUNNING;
}
