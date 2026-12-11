// ============================================================================
// File:    src/app/raider.c
// Layer:   app
// Purpose: Implementation of the raiders declared in app/raider.h.
// ============================================================================

#include "app/raider.h"

#include "app/combat.h"
#include "app/data/direction.h"
#include "app/navigation.h"
#include "app/population.h"
#include "app/scavenge.h"
#include "app/world.h"
#include "core/geometry.h"
#include "core/log.h"

// ----------------------------------------------------------------------------
// Constants: raider placing
// Purpose:   Limits of the search for somewhere to put a raider.
// ----------------------------------------------------------------------------
// Cells tried for a raider before it is left out.
#define RAIDER_PLACE_ATTEMPTS 64

// Documented in src/app/raider.h.
s32
raider_get_floor_quota(const s32 floor_number)
{
    if (floor_number < 0 || floor_number >= ROOF_FLOOR_NUMBER)
    {
        return 0;
    }

    return RAIDER_FLOOR_QUOTA_BASE + (ROOF_FLOOR_NUMBER - 1 - floor_number) / RAIDER_FLOORS_PER_QUOTA;
}

// Documented in src/app/raider.h.
s32
raider_get_floor_level(const s32 floor_number)
{
    return RAIDER_LEVEL_BASE + (ROOF_FLOOR_NUMBER - 1 - floor_number);
}

// Documented in src/app/raider.h.
s32
raider_count_on_floor(const Population *population,
                      const s32 floor_number)
{
    const ActorTable *actor = &population->actor;
    s32 count = 0;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        count += actor->actor_type[row] == ACTOR_TYPE_RAIDER && actor->condition[row] == ACTOR_CONDITION_ALIVE &&
            actor->home_floor[row] == floor_number && !actor->stays_put[row] && actor->stay_steps[row] > 0;
    }

    return count;
}

// Documented in src/app/raider.h.
s32
raider_spawn(Population *population,
             const s32 floor_number,
             const s32 x,
             const s32 y,
             const f32 yaw)
{
    return raider_spawn_at_level(population, floor_number, x, y, yaw, raider_get_floor_level(floor_number));
}

// Documented in src/app/raider.h.
s32
raider_spawn_at_level(Population *population,
                      const s32 floor_number,
                      const s32 x,
                      const s32 y,
                      const f32 yaw,
                      const s32 level)
{
    ActorRecord raider;

    raider.actor_id = sequence_next(&population->actor.id_sequence);
    raider.actor_type = ACTOR_TYPE_RAIDER;
    raider.nation_type = NATION_TYPE_NONE;
    raider.move_speed = ACTOR_DEFAULT_MOVE_SPEED * RAIDER_SPEED_SHARE;
    raider.turn_speed = ACTOR_DEFAULT_TURN_SPEED;
    raider.position = vec3_make((f32)x + 0.5f, (f32)y + 0.5f, (f32)(world_get_height(floor_number) + 1) + 0.90f);
    raider.position_target = raider.position;
    raider.orientation = quaternion_from_euler_degrees(0.0f, 0.0f, yaw);
    raider.rotation_target = vec3_make(0.0f, 0.0f, yaw);
    raider.movement_yaw = yaw;
    raider.velocity = vec3_make(0.0f, 0.0f, 0.0f);
    raider.collision_enabled = true;
    raider.collider_radius = vec3_make(0.40f, 0.40f, 0.90f);
    raider.is_grounded = false;

    const s32 row = actor_table_insert(&population->actor, &raider);

    population->actor.level[row] = level;
    population->actor.home_floor[row] = floor_number;
    population->actor.stay_steps[row] = random_uniform_s32(&population->hostile_random, RAIDER_STAY_STEPS_MIN, RAIDER_STAY_STEPS_MAX);

    task_table_insert(&population->tasks, raider.actor_id);
    path_table_insert(&population->path, raider.actor_id);
    inventory_table_insert(&population->inventory, raider.actor_id);

    const s32 equipment_row = equipment_table_insert(&population->equipment, raider.actor_id);

    equipment_table_wear(&population->equipment, equipment_row, combat_make_firearm(level));
    equipment_table_wear(&population->equipment, equipment_row, combat_make_shield(level));

    return row;
}

// ----------------------------------------------------------------------------
// Function: raider_find_place
// Purpose:  Finds a random cell of a floor a raider could stand in: in one of its
//           rooms or halls, not the elevator's.
// Params:   world        - the world to read
//           population   - population database, for its random stream
//           floor_number - the floor
//           x            - receives the cell along X
//           y            - receives the cell along Y
// Returns:  true when one was found within RAIDER_PLACE_ATTEMPTS tries.
// Reads:    world.area, world.cell.block_type
// Writes:   x, y, population.hostile_random
// ----------------------------------------------------------------------------
static int
raider_find_place(const World *world,
                  Population *population,
                  const s32 floor_number,
                  s32 *x,
                  s32 *y)
{
    const AreaTable *area = &world->area;
    Random *random = &population->hostile_random;
    s32 count = 0;

    for (s32 row = 0; row < area->row_count; ++row)
    {
        count += area->floor_number[row] == floor_number &&
            (area->area_type[row] == AREA_TYPE_FREE || area->area_type[row] == AREA_TYPE_ROOM);
    }

    for (s32 attempt = 0; attempt < RAIDER_PLACE_ATTEMPTS && count > 0; ++attempt)
    {
        s32 chosen = random_uniform_s32(random, 0, count - 1);
        s32 row = 0;

        for (; row < area->row_count; ++row)
        {
            if (area->floor_number[row] == floor_number &&
                (area->area_type[row] == AREA_TYPE_FREE || area->area_type[row] == AREA_TYPE_ROOM) && chosen-- == 0)
            {
                break;
            }
        }

        const s32 cell_x = random_uniform_s32(random, area->bounds_min[AXIS_X][row], area->bounds_max[AXIS_X][row] - 1);
        const s32 cell_y = random_uniform_s32(random, area->bounds_min[AXIS_Y][row], area->bounds_max[AXIS_Y][row] - 1);

        if (world_is_standable(world, cell_x, cell_y, floor_number) && world_find_area(world, cell_x, cell_y, floor_number) == row)
        {
            *x = cell_x;
            *y = cell_y;

            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: raider_place_all
// Purpose:  Gives every tower floor its full number of raiders, standing about
//           it facing every way, each some way into its stay already.
// Params:   world      - the world to read
//           population - population database
// Returns:  nothing
// Reads:    world.area, world.cell.block_type
// Writes:   population.hostile_random; see raider_spawn
// ----------------------------------------------------------------------------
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

            if (population_has_room_for_actor(population) && raider_find_place(world, population, floor_number, &x, &y))
            {
                const s32 row = raider_spawn(population, floor_number, x, y, random_uniform_f32(&population->hostile_random, 0.0f, 360.0f));

                // The first have been here a while already: any of them may be near
                // the end of its stay, so that they come and go from the start.
                population->actor.stay_steps[row] = random_uniform_s32(&population->hostile_random, 1, RAIDER_STAY_STEPS_MAX);
            }
        }
    }

    LOG_INFO("RAIDERS PLACED: %i actors", (int)population->actor.row_count);
}

// ----------------------------------------------------------------------------
// Record:  HoverbikeRoute
// Purpose: The way a hoverbike flies between a breach and the far end of the street
//          in front of it: straight out from the wall to near the middle of the
//          street, round a turn, and straight down the street, rising.
// ----------------------------------------------------------------------------
typedef struct HoverbikeRoute
{
    // Where the hoverbike hangs at the breach, its bottom center.
    Vec3 hover;
    // Where the straight run out from the wall ends and the turn begins.
    Vec3 turn_start;
    // Corner of the turn, in the middle of the street in front of the breach.
    Vec3 corner;
    // Where the turn ends and the straight run down the street begins.
    Vec3 turn_end;
    // Far end of the street, out in the haze and above the breach.
    Vec3 far;
    // [derived] Length of the run out from the wall, in cells.
    f32 out_length;
    // [derived] Length of the turn, in cells.
    f32 turn_length;
    // [derived] Length of the run down the street, in cells.
    f32 street_length;
} HoverbikeRoute;

// ----------------------------------------------------------------------------
// Function: raider_get_route
// Purpose:  Lays out the route of a hoverbike between a breach and one end of the
//           street in front of it.
// Params:   world  - the world, for its breaches
//           breach - row of the breach
//           side   - which way down the street: 1 or -1
// Returns:  The route.
// Reads:    world.breach, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
static HoverbikeRoute
raider_get_route(const World *world,
                 const s32 breach,
                 const s32 side)
{
    const BreachTable *table = &world->breach;
    const s32 *normal = DIRECTION_NORMAL[table->direction[breach]];
    const Vec3 out = vec3_make((f32)normal[AXIS_X], (f32)normal[AXIS_Y], 0.0f);
    // Down the street, along the face of the tower.
    const Vec3 along = vec3_make(-out.y * (f32)side, out.x * (f32)side, 0.0f);
    const Vec3 inside = vec3_make(
        (f32)table->x[breach] + 0.5f,
        (f32)table->y[breach] + 0.5f,
        (f32)(world_get_height(table->floor_number[breach]) + 1)
    );
    // The middle of the street, which runs SKYLINE_STREET_WIDTH wide beside the
    // tower's face, one cell out from the cell inside the breach.
    const f32 middle = 1.0f + (f32)SKYLINE_STREET_WIDTH * 0.5f;
    const f32 standoff = 1.0f + HOVERBIKE_STANDOFF;
    HoverbikeRoute route;

    route.hover = vec3_add(inside, vec3_scale(standoff, out));
    route.corner = vec3_add(inside, vec3_scale(middle, out));
    route.turn_start = vec3_add(route.corner, vec3_scale(-HOVERBIKE_TURN_RADIUS, out));
    route.turn_end = vec3_add(route.corner, vec3_scale(HOVERBIKE_TURN_RADIUS, along));
    route.far = vec3_add(route.corner, vec3_scale(HOVERBIKE_STREET_DISTANCE, along));
    route.far.z += HOVERBIKE_FLIGHT_RISE;
    route.out_length = middle - HOVERBIKE_TURN_RADIUS - standoff;
    // A quarter turn's length, as a quadratic curve through the corner gives it.
    route.turn_length = HOVERBIKE_TURN_RADIUS * 1.61f;
    route.street_length = HOVERBIKE_STREET_DISTANCE - HOVERBIKE_TURN_RADIUS;

    return route;
}

// ----------------------------------------------------------------------------
// Function: raider_get_route_length
// Purpose:  Gives the whole length of a hoverbike's route.
// Params:   route - the route
// Returns:  Its length, in cells.
// Reads:    route
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
raider_get_route_length(const HoverbikeRoute *route)
{
    return route->out_length + route->turn_length + route->street_length;
}

// ----------------------------------------------------------------------------
// Function: raider_get_route_point
// Purpose:  Finds the point some way along a hoverbike's route from its breach.
// Params:   route    - the route
//           distance - how far from the breach, in cells; held to the route
// Returns:  The bottom center of a hoverbike there, in world space.
// Reads:    route
// Writes:   nothing
// ----------------------------------------------------------------------------
static Vec3
raider_get_route_point(const HoverbikeRoute *route,
                       const f32 distance)
{
    const f32 d = f32_clamp(distance, 0.0f, raider_get_route_length(route));

    if (d <= route->out_length)
    {
        return vec3_lerp(route->hover, route->turn_start, route->out_length > 0.0f ? d / route->out_length : 1.0f);
    }

    if (d <= route->out_length + route->turn_length)
    {
        const f32 t = (d - route->out_length) / route->turn_length;
        const Vec3 first = vec3_lerp(route->turn_start, route->corner, t);
        const Vec3 second = vec3_lerp(route->corner, route->turn_end, t);

        return vec3_lerp(first, second, t);
    }

    return vec3_lerp(route->turn_end, route->far, (d - route->out_length - route->turn_length) / route->street_length);
}

// ----------------------------------------------------------------------------
// Function: raider_get_yaw_towards
// Purpose:  Gives the heading from one point to another, seen from above.
// Params:   from - where it looks from
//           to   - where it looks to
// Returns:  The heading in degrees, from 0 up to 360.
// Reads:    nothing
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
raider_get_yaw_towards(const Vec3 from,
                       const Vec3 to)
{
    const f32 yaw = f32_to_degrees(f32_atan2(to.y - from.y, to.x - from.x));

    return yaw < 0.0f ? yaw + 360.0f : yaw;
}

// ----------------------------------------------------------------------------
// Function: raider_get_hoverbike_distance
// Purpose:  Finds how far along its route from the breach a hoverbike is, easing in
//           and out at the breach.
// Params:   population - population database
//           slot       - slot of the hoverbike
//           route      - its route
// Returns:  The distance from the breach, in cells.
// Reads:    population.hoverbike phase and steps_left
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
raider_get_hoverbike_distance(const Population *population,
                              const s32 slot,
                              const HoverbikeRoute *route)
{
    const HoverbikeTable *hoverbike = &population->hoverbike;
    const HoverbikePhase phase = (HoverbikePhase)hoverbike->phase[slot];
    const f32 left = (f32)hoverbike->steps_left[slot] / (f32)HOVERBIKE_FLIGHT_STEPS;
    // How far out the hoverbike is, from 0 at the breach to 1 at the far end.
    const f32 out = phase == HOVERBIKE_PHASE_UNLOADING ? 0.0f : phase == HOVERBIKE_PHASE_ARRIVING ? left : 1.0f - left;

    return raider_get_route_length(route) * out * out;
}

// ----------------------------------------------------------------------------
// Function: raider_get_hoverbike_heading
// Purpose:  Finds the way a hoverbike wants to face where it is: towards the tower
//           while it comes in and hangs at the breach and while it backs out from
//           the wall, and the way it flies everywhere else.
// Params:   population - population database
//           slot       - slot of the hoverbike
//           route      - its route
//           distance   - how far along its route it is, in cells
// Returns:  The heading in degrees, from 0 up to 360.
// Reads:    population.hoverbike.phase, route
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
raider_get_hoverbike_heading(const Population *population,
                             const s32 slot,
                             const HoverbikeRoute *route,
                             const f32 distance)
{
    const HoverbikePhase phase = (HoverbikePhase)population->hoverbike.phase[slot];

    if (phase == HOVERBIKE_PHASE_UNLOADING || (phase == HOVERBIKE_PHASE_LEAVING && distance < route->out_length))
    {
        return raider_get_yaw_towards(route->corner, route->hover);
    }

    // Arriving it flies back along the route, towards the breach.
    const f32 ahead = phase == HOVERBIKE_PHASE_ARRIVING ? -HOVERBIKE_LOOKAHEAD : HOVERBIKE_LOOKAHEAD;
    const Vec3 here = raider_get_route_point(route, distance);
    const Vec3 there = raider_get_route_point(route, distance + ahead);

    if (vec3_length_squared(vec3_make(there.x - here.x, there.y - here.y, 0.0f)) < 1e-6f)
    {
        return raider_get_yaw_towards(route->corner, route->hover);
    }

    return raider_get_yaw_towards(here, there);
}

// ----------------------------------------------------------------------------
// Function: raider_place_hoverbike
// Purpose:  Moves a hoverbike to where it is along its route, and turns it towards
//           the way it wants to face, by no more than HOVERBIKE_TURN_DEGREES a step.
// Params:   world      - the world, for its breaches
//           population - population database
//           slot       - slot of the hoverbike
// Returns:  nothing
// Reads:    population.hoverbike phase, steps_left, breach and street_side
// Writes:   population.hoverbike position and yaw
// ----------------------------------------------------------------------------
static void
raider_place_hoverbike(const World *world,
                       Population *population,
                       const s32 slot)
{
    HoverbikeTable *hoverbike = &population->hoverbike;
    const HoverbikeRoute route = raider_get_route(world, hoverbike->breach[slot], hoverbike->street_side[slot]);
    const f32 distance = raider_get_hoverbike_distance(population, slot, &route);
    const Vec3 position = raider_get_route_point(&route, distance);
    const f32 heading = raider_get_hoverbike_heading(population, slot, &route, distance);
    f32 turn = heading - hoverbike->yaw[slot];

    turn = turn > 180.0f ? turn - 360.0f : turn < -180.0f ? turn + 360.0f : turn;
    turn = f32_clamp(turn, -HOVERBIKE_TURN_DEGREES, HOVERBIKE_TURN_DEGREES);

    f32 yaw = hoverbike->yaw[slot] + turn;

    hoverbike->yaw[slot] = yaw < 0.0f ? yaw + 360.0f : yaw >= 360.0f ? yaw - 360.0f : yaw;
    hoverbike->position[AXIS_X][slot] = position.x;
    hoverbike->position[AXIS_Y][slot] = position.y;
    hoverbike->position[AXIS_Z][slot] = position.z;
}

// ----------------------------------------------------------------------------
// Function: raider_pick_street_side
// Purpose:  Picks at random which way down the street a hoverbike comes from or goes.
// Params:   population - population database
// Returns:  1 or -1.
// Reads:    population.hostile_random
// Writes:   population.hostile_random
// ----------------------------------------------------------------------------
static s8
raider_pick_street_side(Population *population)
{
    return random_uniform_s32(&population->hostile_random, 0, 1) ? 1 : -1;
}

// ----------------------------------------------------------------------------
// Function: raider_launch_hoverbike
// Purpose:  Sends a hoverbike to a breach: to put a new raider in, or to take one
//           waiting there away.
// Params:   world        - the world, for its breaches
//           population   - population database
//           breach       - row of the breach
//           passenger_id - actor_id of the raider to take away, or TABLE_KEY_NONE
//                          to bring a new one
// Returns:  false, sending none, when every hoverbike is out.
// Reads:    world.breach, population.hoverbike, population.hostile_random
// Writes:   population.hoverbike, population.hostile_random
// ----------------------------------------------------------------------------
static int
raider_launch_hoverbike(const World *world,
                        Population *population,
                        const s32 breach,
                        const s32 passenger_id)
{
    HoverbikeTable *hoverbike = &population->hoverbike;
    s32 slot = TABLE_ROW_NONE;

    for (s32 index = 0; index < HOVERBIKE_CAPACITY && slot == TABLE_ROW_NONE; ++index)
    {
        slot = hoverbike->is_active[index] ? TABLE_ROW_NONE : index;
    }

    if (slot == TABLE_ROW_NONE)
    {
        return false;
    }

    hoverbike->is_active[slot] = 1;
    hoverbike->phase[slot] = (u8)HOVERBIKE_PHASE_ARRIVING;
    hoverbike->steps_left[slot] = HOVERBIKE_FLIGHT_STEPS;
    hoverbike->breach[slot] = breach;
    hoverbike->passenger_id[slot] = passenger_id;
    hoverbike->has_rider[slot] = (u8)(passenger_id == TABLE_KEY_NONE);
    hoverbike->street_side[slot] = raider_pick_street_side(population);

    // It starts out facing back up the street, towards the tower.
    const HoverbikeRoute route = raider_get_route(world, breach, hoverbike->street_side[slot]);

    hoverbike->yaw[slot] = raider_get_yaw_towards(route.far, route.turn_end);

    raider_place_hoverbike(world, population, slot);

    return true;
}

// ----------------------------------------------------------------------------
// Function: raider_send_wave
// Purpose:  Sends hoverbikes with new raiders to random breaches of every floor
//           that has fewer raiders, counting those already on their way, than it
//           holds: one for each missing, up to RAIDER_ARRIVALS_PER_WAVE a floor, so
//           that a floor emptied by a fight fills back up over a few waves. What
//           cannot be sent, every hoverbike being out or no room being left for another
//           actor, waits for the next wave.
// Params:   world      - the world, for its breaches
//           population - population database
// Returns:  nothing
// Reads:    world.breach, population.hoverbike; see raider_count_on_floor
// Writes:   population.hoverbike, population.hostile_random
// ----------------------------------------------------------------------------
static void
raider_send_wave(const World *world,
                 Population *population)
{
    const HoverbikeTable *hoverbike = &population->hoverbike;
    s32 arriving = 0;

    if (world->breach.row_count == 0)
    {
        return;
    }

    for (s32 index = 0; index < HOVERBIKE_CAPACITY; ++index)
    {
        arriving += hoverbike->is_active[index] && hoverbike->passenger_id[index] == TABLE_KEY_NONE;
    }

    for (s32 floor_number = 0; floor_number < TOWER_FLOOR_COUNT; ++floor_number)
    {
        s32 coming = 0;

        for (s32 index = 0; index < HOVERBIKE_CAPACITY; ++index)
        {
            coming += hoverbike->is_active[index] && hoverbike->passenger_id[index] == TABLE_KEY_NONE &&
                world->breach.floor_number[hoverbike->breach[index]] == floor_number;
        }

        const s32 missing = raider_get_floor_quota(floor_number) - raider_count_on_floor(population, floor_number) - coming;

        for (s32 arrival = 0; arrival < missing && arrival < RAIDER_ARRIVALS_PER_WAVE; ++arrival)
        {
            // Every raider on its way needs a row of its own when it steps in.
            if (population->actor.row_count + arriving >= population->actor.row_capacity)
            {
                return;
            }

            const s32 breach = floor_number * BREACHES_PER_FLOOR + random_uniform_s32(&population->hostile_random, 0, BREACHES_PER_FLOOR - 1);

            if (!raider_launch_hoverbike(world, population, breach, TABLE_KEY_NONE))
            {
                return;
            }

            ++arriving;
        }
    }
}

// ----------------------------------------------------------------------------
// Function: raider_update_stays
// Purpose:  Counts down how long each free raider has left on its floor, and
//           sends away the surplus of a floor that holds more than its number: one
//           raider of such a floor, not fighting and not leaving already, is told
//           its time is up.
// Params:   population - population database
// Returns:  nothing
// Reads:    actor.actor_type, actor.condition, actor.stays_put, actor.home_floor,
//           actor.target_id
// Writes:   actor.stay_steps
// ----------------------------------------------------------------------------
static void
raider_update_stays(Population *population)
{
    ActorTable *actor = &population->actor;
    s32 surplus[TOWER_FLOOR_COUNT];

    for (s32 floor_number = 0; floor_number < TOWER_FLOOR_COUNT; ++floor_number)
    {
        surplus[floor_number] = raider_count_on_floor(population, floor_number) - raider_get_floor_quota(floor_number);
    }

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (actor->actor_type[row] != ACTOR_TYPE_RAIDER || actor->condition[row] != ACTOR_CONDITION_ALIVE || actor->stays_put[row])
        {
            continue;
        }

        const s32 floor_number = actor->home_floor[row];

        // Those already leaving are no longer counted.
        if (actor->stay_steps[row] <= 0)
        {
            continue;
        }

        --actor->stay_steps[row];

        if (actor->stay_steps[row] <= 0)
        {
            surplus[floor_number] -= 1;
            continue;
        }

        if (surplus[floor_number] > 0 && actor->target_id[row] == TABLE_KEY_NONE)
        {
            actor->stay_steps[row] = 0;
            surplus[floor_number] -= 1;
        }
    }
}

// ----------------------------------------------------------------------------
// Function: raider_is_at_breach
// Purpose:  Tests whether a raider stands at a breach, near enough to board.
// Params:   world      - the world, for its breaches
//           population - population database
//           row        - row of the raider
//           breach     - row of the breach
// Returns:  true when it is alive, on the breach's floor and within
//           RAIDER_BOARD_REACH of the cell just inside it.
// Reads:    world.breach, actor.position, actor.condition
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
raider_is_at_breach(const World *world,
                    const Population *population,
                    const s32 row,
                    const s32 breach)
{
    const ActorTable *actor = &population->actor;
    const f32 dx = actor->position[AXIS_X][row] - ((f32)world->breach.x[breach] + 0.5f);
    const f32 dy = actor->position[AXIS_Y][row] - ((f32)world->breach.y[breach] + 0.5f);

    return actor->condition[row] == ACTOR_CONDITION_ALIVE &&
        world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row])) == world->breach.floor_number[breach] &&
        dx * dx + dy * dy <= RAIDER_BOARD_REACH * RAIDER_BOARD_REACH;
}

// ----------------------------------------------------------------------------
// Function: raider_update_hoverbikes
// Purpose:  Moves every hoverbike on by a step. At the end of its unloading its
//           new raider steps in through the breach, facing into the tower, or the
//           one it came for, if it is still alive and waiting there, boards and is
//           removed from the population; then it backs out and flies away down
//           the street, either way. A hoverbike that has flown away frees its slot.
// Params:   world      - the world, for its breaches
//           population - population database
// Returns:  nothing
// Reads:    world.breach
// Writes:   population.hoverbike, population.hostile_random; see raider_spawn and
//           population_remove_actor
// ----------------------------------------------------------------------------
static void
raider_update_hoverbikes(const World *world,
                         Population *population)
{
    HoverbikeTable *hoverbike = &population->hoverbike;
    const BreachTable *breach = &world->breach;

    for (s32 slot = 0; slot < HOVERBIKE_CAPACITY; ++slot)
    {
        if (!hoverbike->is_active[slot])
        {
            continue;
        }

        if (--hoverbike->steps_left[slot] <= 0)
        {
            const HoverbikePhase phase = (HoverbikePhase)hoverbike->phase[slot];

            if (phase == HOVERBIKE_PHASE_ARRIVING)
            {
                hoverbike->phase[slot] = (u8)HOVERBIKE_PHASE_UNLOADING;
                hoverbike->steps_left[slot] = HOVERBIKE_UNLOAD_STEPS;
            }
            else if (phase == HOVERBIKE_PHASE_UNLOADING)
            {
                const s32 row = hoverbike->breach[slot];
                const s32 passenger = hoverbike->passenger_id[slot] == TABLE_KEY_NONE ? TABLE_ROW_NONE : actor_table_find_row(&population->actor, hoverbike->passenger_id[slot]);

                if (hoverbike->passenger_id[slot] == TABLE_KEY_NONE)
                {
                    // Its rider gets out into the tower, facing in. One sent when
                    // there was room may find none left, and rides away again.
                    if (population_has_room_for_actor(population))
                    {
                        raider_spawn(population, breach->floor_number[row], breach->x[row], breach->y[row], hoverbike->yaw[slot]);

                        hoverbike->has_rider[slot] = 0;
                    }
                }
                else if (passenger != TABLE_ROW_NONE && raider_is_at_breach(world, population, passenger, row))
                {
                    // It gets on, and is gone from the tower.
                    population_remove_actor(population, hoverbike->passenger_id[slot]);

                    hoverbike->has_rider[slot] = 1;
                }

                // It backs out into the street and flies away down it, either way.
                hoverbike->phase[slot] = (u8)HOVERBIKE_PHASE_LEAVING;
                hoverbike->steps_left[slot] = HOVERBIKE_FLIGHT_STEPS;
                hoverbike->street_side[slot] = raider_pick_street_side(population);
            }
            else
            {
                hoverbike->is_active[slot] = 0;

                continue;
            }
        }

        raider_place_hoverbike(world, population, slot);
    }
}

// Documented in src/app/raider.h.
int
raider_send_hoverbike(const World *world,
                      Population *population,
                      const s32 breach)
{
    return population_has_room_for_actor(population) && raider_launch_hoverbike(world, population, breach, TABLE_KEY_NONE);
}

// Documented in src/app/raider.h.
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

    raider_update_stays(population);
    raider_update_hoverbikes(world, population);

    if (--population->raider_arrival_wait <= 0)
    {
        population->raider_arrival_wait = RAIDER_ARRIVAL_STEPS;

        raider_send_wave(world, population);
    }
}

// Documented in src/app/raider.h.
void
raider_plan(World *world,
            Population *population,
            const s32 row,
            const s32 actor_row)
{
    ActorTable *actor = &population->actor;
    TaskTable *tasks = &population->tasks;
    const s32 floor_number = actor->home_floor[actor_row];

    if (actor->target_id[actor_row] != TABLE_KEY_NONE)
    {
        task_table_append(tasks, row, TASK_TYPE_ENGAGE, 0, 0, floor_number, 0);

        return;
    }

    // Its time up, it makes for the nearest breach of its floor to be taken away.
    if (!actor->stays_put[actor_row] && actor->stay_steps[actor_row] <= 0)
    {
        s32 nearest = floor_number * BREACHES_PER_FLOOR;
        f32 nearest_distance = f32_infinity();

        for (s32 breach = floor_number * BREACHES_PER_FLOOR; breach < (floor_number + 1) * BREACHES_PER_FLOOR; ++breach)
        {
            const f32 dx = actor->position[AXIS_X][actor_row] - (f32)world->breach.x[breach];
            const f32 dy = actor->position[AXIS_Y][actor_row] - (f32)world->breach.y[breach];

            if (dx * dx + dy * dy < nearest_distance)
            {
                nearest = breach;
                nearest_distance = dx * dx + dy * dy;
            }
        }

        task_table_append(tasks, row, TASK_TYPE_DEPART, nearest, 0, floor_number, 0);

        return;
    }

    // One that stays put stands where it is, ready.
    if (actor->stays_put[actor_row])
    {
        task_table_append(tasks, row, TASK_TYPE_PAUSE, 0, 0, floor_number, RAIDER_PAUSE_STEPS_MIN);

        return;
    }

    if (combat_append_loot_tasks(world, population, row, actor_row))
    {
        return;
    }

    // It roams wherever it can see to go on its floor, and stands a while between.
    task_table_append(tasks, row, TASK_TYPE_WANDER, 0, 0, floor_number, SCAVENGE_LIMIT_NONE);
    task_table_append(
        tasks, row, TASK_TYPE_PAUSE, 0, 0, floor_number,
        random_uniform_s32(&population->hostile_random, RAIDER_PAUSE_STEPS_MIN, RAIDER_PAUSE_STEPS_MAX)
    );
}

// Documented in src/app/raider.h.
TaskStatus
raider_update_depart(World *world,
                     Population *population,
                     const s32 row,
                     const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    const HoverbikeTable *hoverbike = &population->hoverbike;
    const s32 offset = row * TASK_CAPACITY;
    const s32 actor_id = tasks->actor_id[row];
    const s32 breach = tasks->x[offset];
    const u8 status = population->path.status[path_table_find_row(&population->path, actor_id)];

    if (tasks->phase[offset] == 0)
    {
        tasks->phase[offset] = 1;

        navigation_request(population, actor_id, world->breach.x[breach], world->breach.y[breach], world->breach.floor_number[breach]);

        return TASK_STATUS_RUNNING;
    }

    if (tasks->phase[offset] == 1)
    {
        if (status == PATH_STATUS_UNREACHABLE)
        {
            return TASK_STATUS_FAILED;
        }

        if (status != PATH_STATUS_IDLE)
        {
            return TASK_STATUS_RUNNING;
        }

        if (!raider_is_at_breach(world, population, actor_row, breach))
        {
            return TASK_STATUS_FAILED;
        }

        tasks->phase[offset] = 2;
    }

    // It waits at the breach, facing out, for the hoverbike that comes for it.
    for (s32 index = 0; index < HOVERBIKE_CAPACITY; ++index)
    {
        if (hoverbike->is_active[index] && hoverbike->passenger_id[index] == actor_id && hoverbike->phase[index] != HOVERBIKE_PHASE_LEAVING)
        {
            return TASK_STATUS_RUNNING;
        }
    }

    raider_launch_hoverbike(world, population, breach, actor_id);

    return TASK_STATUS_RUNNING;
}
