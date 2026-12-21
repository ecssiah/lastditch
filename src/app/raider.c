// ============================================================================
// File:    src/app/raider.c
// Layer:   app
// Purpose: Implementation of the raiders declared in app/raider.h.
// ============================================================================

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

// Limits of the search for somewhere to put a raider.
// Cells tried for a raider before it is left out.
#define RAIDER_PLACE_ATTEMPTS 64

// Tells how far a floor below the roof lies below the near floors: zero for a near floor, 1 for the
// first below them, and so on down.
static s32
raider_get_floors_past_near(const s32 floor_number)
{
    return s32_max(0, ROOF_FLOOR_NUMBER - RAIDER_NEAR_FLOOR_COUNT - floor_number);
}

// Tells how many raiders a floor holds when it is full: RAIDER_FLOOR_QUOTA_BASE on each of the
// RAIDER_NEAR_FLOOR_COUNT near floors just below the roof, and below them one more for every
// RAIDER_FLOORS_PER_QUOTA floors further down. It is zero for the roof and above.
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

// Tells the level of the raiders of a floor below the roof, and of their firearms and shields:
// RAIDER_LEVEL_BASE, well below the tribes', on the near floors; the tribes' own on the first floor
// below them, and RAIDER_LEVELS_PER_DEEP_FLOOR more on each floor further down.
s32
raider_get_floor_level(const s32 floor_number)
{
    const s32 past = raider_get_floors_past_near(floor_number);

    return past == 0
        ? RAIDER_LEVEL_BASE
        : RAIDER_DEEP_LEVEL_BASE + (past - 1) * RAIDER_LEVELS_PER_DEEP_FLOOR;
}

// Counts the living raiders that keep to a floor and are staying on it. Those on their way out are
// left out, so that a newcomer is sent for as soon as one decides to leave, and so are those
// holding their ground, as debug spawns do.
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

// Puts a new raider of a floor's level on that floor, standing in a cell, a man or a woman by a
// draw of its own, armed with a firearm and wearing a shield of its level. Returns the new raider.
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

// Puts a new raider of a given level, from 1, on a floor, as raider_spawn does, armed and shielded
// at that level whatever the floor. Returns the new raider.
Agent *
raider_spawn_at_level(Population *population,
                      const s32 floor_number,
                      const s32 x,
                      const s32 y,
                      const f32 yaw,
                      const s32 level)
{
    AgentRecord raider;

    raider.role = AGENT_ROLE_RAIDER;
    raider.nation_type = NATION_TYPE_NONE;
    raider.move_speed = ACTOR_DEFAULT_MOVE_SPEED * RAIDER_SPEED_SHARE;
    raider.turn_speed = ACTOR_DEFAULT_TURN_SPEED;
    raider.position = vec3_make(
        (f32)x + 0.5f,
        (f32)y + 0.5f,
        (f32)(world_get_height(floor_number) + 1) + RAIDER_CENTER_HEIGHT);
    raider.position_target = raider.position;
    raider.rotation_target = vec3_make(0.0f, 0.0f, yaw);
    raider.movement_yaw = yaw;
    raider.velocity = vec3_make(0.0f, 0.0f, 0.0f);
    raider.collision_enabled = true;
    raider.collider_radius = vec3_make(0.40f, 0.40f, 0.90f);
    raider.is_grounded = false;

    Agent *agent = agent_list_add(&population->agents, &raider);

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

// Finds a random cell of a floor a raider could stand in: in one of its rooms or halls, not the
// elevator's. It draws from the hostile random stream and returns true when one was found within
// RAIDER_PLACE_ATTEMPTS tries.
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

// Gives every tower floor its full number of raiders, standing about it facing every way, each some
// way into its stay already.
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

                // The first have been here a while already: any of them may be near
                // the end of its stay, so that they come and go from the start.
                agent->stay_steps = random_uniform_s32(
                    &population->hostile_random,
                    1,
                    RAIDER_STAY_STEPS_MAX);
            }
        }
    }

    LOG_INFO("RAIDERS PLACED: %i actors", (int)population->agents.count);
}

// The way a hoverbike flies to and from a breach, along the street in front of it, never turning:
// it faces down the street all the way, the hatch in its left side towards the tower. It comes from
// far up the street, down its middle and above the breach, to HOVERBIKE_APPROACH_LENGTH short of
// the breach, and from there drifts in on a straight diagonal to hang at it. It leaves the same
// way, going on: out on the diagonal ahead, then down the middle of the street to its far end,
// rising. It flies with the deck of its cabin level with the floor of the breach.
typedef struct HoverbikeRoute
{
    // Where the hoverbike hangs at the breach, its bottom center.
    Vec3 hover;

    // Where the diagonal in to the breach begins, in the middle of the street.
    Vec3 approach;

    // Far up the street, where it comes from, out in the haze.
    Vec3 start;

    // Where the diagonal out from the breach ends, in the middle of the street.
    Vec3 departure;

    // Far down the street, where it goes to.
    Vec3 end;

    // Heading of the hoverbike all the way, in degrees.
    f32 yaw;
} HoverbikeRoute;

// Lays out the route of a hoverbike to and from a breach.
static HoverbikeRoute
raider_get_route(const World *world,
                 const s32 breach)
{
    const Breach *table = &world->breach[breach];
    const s32 *normal = DIRECTION_NORMAL[table->direction];
    const Vec3 out = vec3_make((f32)normal[AXIS_X], (f32)normal[AXIS_Y], 0.0f);
    // Down the street, along the face of the tower: the way that has the tower on
    // the left.
    const Vec3 along = vec3_make(-out.y, out.x, 0.0f);
    // The cell inside the breach, at the height of the hoverbike's bottom when its
    // deck is level with that cell's floor.
    const Vec3 inside = vec3_make(
        (f32)table->x + 0.5f,
        (f32)table->y + 0.5f,
        (f32)(world_get_height(table->floor_number) + 1) - HOVERBIKE_DECK_HEIGHT
    );
    // The middle of the street, which runs SKYLINE_STREET_WIDTH wide beside the
    // tower's face, one cell out from the cell inside the breach.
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

// Finds the point some way along one half of a hoverbike's route, from the breach out: the
// diagonal, then the run down the street. The distance, in cells, is held to the route. Returns the
// bottom center of a hoverbike there, in world space.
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

// Sets where a hoverbike's rider is. It rides standing in the cabin, HOVERBIKE_CABIN_OFFSET ahead
// of the hoverbike's center, facing the nose. While the hoverbike hangs at its breach, its left
// side to it, a new raider stands in the cabin for HOVERBIKE_HOLD_SHARE of the hang and then walks
// out sideways through the hatch to the cell inside the breach, where it is put in the tower at the
// end of the hang; one being taken away walks in from that cell first and stands in the cabin for
// the rest.
static void
raider_place_rider(const World *world,
                   Population *population,
                   const s32 slot)
{
    Hoverbike *hoverbike = &population->hoverbike[slot];
    const Breach *breach = world->breach;
    const s32 row = hoverbike->breach;
    const f32 yaw = f32_to_radians(hoverbike->yaw);
    const Vec3 cabin = vec3_make(
        hoverbike->position.x + f32_cos(yaw) * HOVERBIKE_CABIN_OFFSET,
        hoverbike->position.y + f32_sin(yaw) * HOVERBIKE_CABIN_OFFSET,
        hoverbike->position.z + HOVERBIKE_DECK_HEIGHT + RAIDER_CENTER_HEIGHT
    );
    const Vec3 inside = vec3_make(
        (f32)breach[row].x + 0.5f,
        (f32)breach[row].y + 0.5f,
        (f32)(world_get_height(breach[row].floor_number) + 1) + RAIDER_CENTER_HEIGHT
    );
    // How far from the cabin the rider is, from 0.0 aboard to 1.0 inside the breach.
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

// Moves a hoverbike to where it is along its route: arriving, it slows all the way in to the
// breach, and leaving it picks up speed all the way out, facing down the street throughout. Then it
// places the rider.
static void
raider_place_hoverbike(const World *world,
                       Population *population,
                       const s32 slot)
{
    Hoverbike *hoverbike = &population->hoverbike[slot];
    const HoverbikeRoute route = raider_get_route(world, hoverbike->breach);
    const HoverbikePhase phase = (HoverbikePhase)hoverbike->phase;
    const f32 left = (f32)hoverbike->steps_left / (f32)HOVERBIKE_FLIGHT_STEPS;
    // How far out it is, from 0 at the breach to 1 at the far end, easing in and out
    // at the breach.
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

// Sends a hoverbike to a breach, to put a new raider in or, given the actor key of one waiting
// there, to take that raider away. Returns false, sending none, when every hoverbike is out.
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

    // It is drawn where it starts until the next step moves it.
    hoverbike->previous_yaw = hoverbike->yaw;
    hoverbike->previous_position = hoverbike->position;
    hoverbike->previous_rider_position = hoverbike->rider_position;

    return true;
}

// Sends hoverbikes with new raiders to random breaches of every floor that has fewer raiders,
// counting those already on their way, than it holds: one for each missing, up to
// RAIDER_ARRIVALS_PER_WAVE a floor, so that a floor emptied by a fight fills back up over a few
// waves. What cannot be sent, every hoverbike being out or no room being left for another actor,
// waits for the next wave.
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
            // Every raider on its way needs a place in the list of its own when it steps in.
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

// Makes the decision of the raiders' coming and going, every DECISION_STEPS: counts down by that
// many steps how long each free raider has left on its floor, and sends away the surplus of a floor
// that holds more than its number. One raider of such a floor, not fighting and not leaving
// already, is told its time is up. Nothing happens while population.raiders_are_enabled is clear.
void
raider_update_stays(Population *population)
{
    AgentList *agents = &population->agents;
    s32 surplus[TOWER_FLOOR_COUNT];

    if (!population->raiders_are_enabled)
    {
        return;
    }

    // One pass counts every floor's staying raiders.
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

        // Those already leaving are no longer counted.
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

// Tests whether a raider stands at a breach, near enough to board: it is alive, on the breach's
// floor and within RAIDER_BOARD_REACH of the cell just inside it.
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

// Moves every hoverbike on by a step. When it has drifted in to its breach, the one it came for, if
// it is still alive and waiting there, is removed from the population and walks aboard; a new
// raider is kept aboard, and it leaves at once, when there is no room left for another actor. At
// the end of the hang a new raider that has walked out is put in the tower, just inside the breach,
// facing in; then it drifts out ahead and flies on down the street, either way. A hoverbike that
// has flown away frees its slot.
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

        // Whether a raider has just walked aboard, appearing where it stood.
        int is_boarding = false;

        if (--hoverbike->steps_left <= 0)
        {
            const HoverbikePhase phase = (HoverbikePhase)hoverbike->phase;
            const s32 row = hoverbike->breach;
            const int is_bringing = hoverbike->passenger_id == AGENT_ID_NONE;

            if (phase == HOVERBIKE_PHASE_LEAVING)
            {
                hoverbike->is_active = 0;

                continue;
            }

            // It hangs at the breach while its rider walks out, or in; but one sent
            // when there was room may find none left, and its rider stays aboard.
            const int is_leaving =
                phase == HOVERBIKE_PHASE_UNLOADING ||
                (is_bringing && !population_has_room_for_actor(population));

            if (phase == HOVERBIKE_PHASE_ARRIVING && !is_bringing)
            {
                const Agent *passenger = agent_list_find(
                    &population->agents,
                    hoverbike->passenger_id);

                // The one it came for is gone from the tower, and walks aboard.
                if (passenger != NULL &&
                    raider_is_at_breach(world, passenger, row))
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
                // Its rider has walked out of the hatch in its left side, and is in the
                // tower, facing in.
                const f32 inward = hoverbike->yaw + 90.0f;

                raider_spawn(
                    population,
                    breach[row].floor_number,
                    breach[row].x,
                    breach[row].y,
                    inward >= 360.0f ? inward - 360.0f : inward);

                hoverbike->has_rider = 0;
            }

            if (is_leaving)
            {
                // It drifts out into the street and flies on down it.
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

        // A rider who has just walked aboard is drawn from where it stood, not from
        // the cabin it was not yet in.
        if (is_boarding)
        {
            hoverbike->previous_rider_position = hoverbike->rider_position;
        }
    }
}

// Sends a hoverbike with a new raider of a breach's floor aboard to that breach, whether or not the
// floor is short of its number; a floor that then holds too many sends the surplus away. Returns
// false, sending none, when every hoverbike is out or there is no room left for another actor.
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

// Runs one simulation step of the raiders' coming and going, which keeps every floor close to its
// number of them. The first time, every tower floor is given its full number, standing about it.
// After that, every RAIDER_ARRIVAL_STEPS a wave of hoverbikes brings new raiders to every floor
// short of its number. Each hoverbike flies in down the street in front of its breach, never
// turning, drifts in to hang with the hatch in its side against it, its rider walking out of it
// into the tower or the one leaving walking in, and drifts out to fly on down the street. Nothing
// happens while population.raiders_are_enabled is clear.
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

// Plans for a raider with no tasks. It goes after its enemy if it has one; or else, its stay over,
// makes for the nearest breach of its floor to leave; or else loots a body in view; or else roams
// its floor and stands a while, looking out for the tribes' agents. One that stays put only stands
// and fights, and never leaves.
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

    // Its time up, it makes for the nearest breach of its floor to be taken away.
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

    // One that stays put stands where it is, ready.
    if (agent->stays_put)
    {
        task_append(agent, TASK_TYPE_PAUSE, 0, 0, floor_number, RAIDER_PAUSE_STEPS_MIN);

        return;
    }

    if (combat_append_loot_tasks(world, population, agent))
    {
        return;
    }

    // It roams wherever it can see to go on its floor, and stands a while between.
    task_append(agent, TASK_TYPE_WANDER, 0, 0, floor_number, SCAVENGE_LIMIT_NONE);
    task_append(
        agent, TASK_TYPE_PAUSE, 0, 0, floor_number,
        random_uniform_s32(
            &population->hostile_random,
            RAIDER_PAUSE_STEPS_MIN,
            RAIDER_PAUSE_STEPS_MAX)
    );
}

// Updates TASK_TYPE_DEPART, whose x is a breach of the raider's floor: the raider walks there, then
// waits, sending for a hoverbike to take it away whenever none is on its way. The hoverbike removes
// it when it turns in to the breach, and it walks aboard. Returns TASK_STATUS_FAILED when the
// breach cannot be reached, else RUNNING; the task ends with the raider.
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

    // It waits at the breach, facing out, for the hoverbike that comes for it.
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
