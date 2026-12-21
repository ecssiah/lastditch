// ============================================================================
// File:    src/app/raider.c
// Layer:   app
// Purpose: Implementation of the raiders declared in app/raider.h.
// ============================================================================

#include "app/raider.h"

#include "app/combat.h"
#include "app/direction.h"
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

// ----------------------------------------------------------------------------
// Function: raider_get_floors_past_near
// Purpose:  Tells how far a floor lies below the near floors.
// Params:   floor_number - the floor, below the roof
// Returns:  Zero for a near floor; 1 for the first below them, and so on down.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
raider_get_floors_past_near(const s32 floor_number)
{
    return s32_max(0, ROOF_FLOOR_NUMBER - RAIDER_NEAR_FLOOR_COUNT - floor_number);
}

// Documented in src/app/raider.h.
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

// Documented in src/app/raider.h.
s32
raider_get_floor_level(const s32 floor_number)
{
    const s32 past = raider_get_floors_past_near(floor_number);

    return past == 0
        ? RAIDER_LEVEL_BASE
        : RAIDER_DEEP_LEVEL_BASE + (past - 1) * RAIDER_LEVELS_PER_DEEP_FLOOR;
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
        count += (
            actor->actor_type[row] == ACTOR_TYPE_RAIDER &&
            actor->condition[row] == ACTOR_CONDITION_ALIVE &&
            actor->home_floor[row] == floor_number &&
            !actor->stays_put[row] &&
            actor->stay_steps[row] > 0
        );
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
    return raider_spawn_at_level(
        population,
        floor_number,
        x,
        y,
        yaw,
        raider_get_floor_level(floor_number));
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

    const s32 row = actor_table_insert(&population->actor, &raider);

    population_assign_gender(population, row);

    population->actor.level[row] = level;
    population->actor.home_floor[row] = floor_number;
    population->actor.stay_steps[row] = random_uniform_s32(
        &population->hostile_random,
        RAIDER_STAY_STEPS_MIN,
        RAIDER_STAY_STEPS_MAX);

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
// Reads:    world.area, world.area_floor_index, world.cell.block_type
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
    s32 floor_count = 0;
    const s32 *floor_rows = area_floor_index_get_rows(
        &world->area_floor_index,
        area,
        floor_number,
        &floor_count);
    s32 count = 0;

    for (s32 index = 0; index < floor_count; ++index)
    {
        count += (
            area->area_type[floor_rows[index]] == AREA_TYPE_FREE ||
            area->area_type[floor_rows[index]] == AREA_TYPE_ROOM
        );
    }

    for (s32 attempt = 0; attempt < RAIDER_PLACE_ATTEMPTS && count > 0; ++attempt)
    {
        s32 chosen = random_uniform_s32(random, 0, count - 1);
        s32 row = TABLE_ROW_NONE;

        for (s32 index = 0; index < floor_count && row == TABLE_ROW_NONE; ++index)
        {
            const s32 candidate = floor_rows[index];

            if ((area->area_type[candidate] == AREA_TYPE_FREE ||
                 area->area_type[candidate] == AREA_TYPE_ROOM) &&
                chosen-- == 0)
            {
                row = candidate;
            }
        }

        const s32 cell_x = random_uniform_s32(
            random,
            area->bounds_min[AXIS_X][row],
            area->bounds_max[AXIS_X][row] - 1);
        const s32 cell_y = random_uniform_s32(
            random,
            area->bounds_min[AXIS_Y][row],
            area->bounds_max[AXIS_Y][row] - 1);

        if (world_is_standable(world, cell_x, cell_y, floor_number) &&
            world_find_area(world, cell_x, cell_y, floor_number) == row)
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

            if (population_has_room_for_actor(population) &&
                raider_find_place(world, population, floor_number, &x, &y))
            {
                const s32 row = raider_spawn(
                    population,
                    floor_number,
                    x,
                    y,
                    random_uniform_f32(&population->hostile_random, 0.0f, 360.0f));

                // The first have been here a while already: any of them may be near
                // the end of its stay, so that they come and go from the start.
                population->actor.stay_steps[row] = random_uniform_s32(
                    &population->hostile_random,
                    1,
                    RAIDER_STAY_STEPS_MAX);
            }
        }
    }

    LOG_INFO("RAIDERS PLACED: %i actors", (int)population->actor.row_count);
}

// ----------------------------------------------------------------------------
// Record:  HoverbikeRoute
// Purpose: The way a hoverbike flies to and from a breach, along the street in front
//          of it, never turning: it faces down the street all the way, the hatch in
//          its left side towards the tower. It comes from far up the street, down its
//          middle and above the breach, to HOVERBIKE_APPROACH_LENGTH short of the
//          breach, and from there drifts in on a straight diagonal to hang at it.
//          It leaves the same way, going on: out on the diagonal ahead, then down the
//          middle of the street to its far end, rising. It flies with the deck of its
//          cabin level with the floor of the breach.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: raider_get_route
// Purpose:  Lays out the route of a hoverbike to and from a breach.
// Params:   world  - the world, for its breaches
//           breach - row of the breach
// Returns:  The route.
// Reads:    world.breach, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
static HoverbikeRoute
raider_get_route(const World *world,
                 const s32 breach)
{
    const BreachTable *table = &world->breach;
    const s32 *normal = DIRECTION_NORMAL[table->direction[breach]];
    const Vec3 out = vec3_make((f32)normal[AXIS_X], (f32)normal[AXIS_Y], 0.0f);
    // Down the street, along the face of the tower: the way that has the tower on
    // the left.
    const Vec3 along = vec3_make(-out.y, out.x, 0.0f);
    // The cell inside the breach, at the height of the hoverbike's bottom when its
    // deck is level with that cell's floor.
    const Vec3 inside = vec3_make(
        (f32)table->x[breach] + 0.5f,
        (f32)table->y[breach] + 0.5f,
        (f32)(world_get_height(table->floor_number[breach]) + 1) - HOVERBIKE_DECK_HEIGHT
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

// ----------------------------------------------------------------------------
// Function: raider_get_flight_point
// Purpose:  Finds the point some way along one half of a hoverbike's route, from the
//           breach out: the diagonal, then the run down the street.
// Params:   hover    - where it hangs at the breach
//           turn     - where the diagonal meets the middle of the street
//           far      - far end of the street
//           distance - how far from the breach, in cells; held to the route
// Returns:  The bottom center of a hoverbike there, in world space.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: raider_place_rider
// Purpose:  Sets where a hoverbike's rider is. It rides standing in the cabin,
//           HOVERBIKE_CABIN_OFFSET ahead of the hoverbike's center, facing the
//           nose. While the hoverbike hangs at its breach, its left side to it, a new
//           raider stands in the cabin for HOVERBIKE_HOLD_SHARE of the hang and then
//           walks out sideways through the hatch to the cell inside the breach, where it
//           is put in the tower at the end of the hang; one being taken away walks in
//           from that cell first and stands in the cabin for the rest.
// Params:   world      - the world, for its breaches
//           population - population database
//           slot       - slot of the hoverbike
// Returns:  nothing
// Reads:    world.breach, population.hoverbike phase, steps_left, breach,
//           passenger_id, yaw and position
// Writes:   population.hoverbike.rider_position
// ----------------------------------------------------------------------------
static void
raider_place_rider(const World *world,
                   Population *population,
                   const s32 slot)
{
    HoverbikeTable *hoverbike = &population->hoverbike;
    const BreachTable *breach = &world->breach;
    const s32 row = hoverbike->breach[slot];
    const f32 yaw = f32_to_radians(hoverbike->yaw[slot]);
    const Vec3 cabin = vec3_make(
        hoverbike->position[AXIS_X][slot] + f32_cos(yaw) * HOVERBIKE_CABIN_OFFSET,
        hoverbike->position[AXIS_Y][slot] + f32_sin(yaw) * HOVERBIKE_CABIN_OFFSET,
        hoverbike->position[AXIS_Z][slot] + HOVERBIKE_DECK_HEIGHT + RAIDER_CENTER_HEIGHT
    );
    const Vec3 inside = vec3_make(
        (f32)breach->x[row] + 0.5f,
        (f32)breach->y[row] + 0.5f,
        (f32)(world_get_height(breach->floor_number[row]) + 1) + RAIDER_CENTER_HEIGHT
    );
    // How far from the cabin the rider is, from 0.0 aboard to 1.0 inside the breach.
    f32 out = 0.0f;

    if (hoverbike->phase[slot] == HOVERBIKE_PHASE_UNLOADING)
    {
        const f32 done = 1.0f - (f32)hoverbike->steps_left[slot] / (f32)HOVERBIKE_UNLOAD_STEPS;
        const f32 walk = 1.0f - HOVERBIKE_HOLD_SHARE;

        out = hoverbike->passenger_id[slot] == TABLE_KEY_NONE
            ? (done - HOVERBIKE_HOLD_SHARE) / walk
            : 1.0f - done / walk;
        out = f32_clamp(out, 0.0f, 1.0f);
    }

    const Vec3 position = vec3_lerp(cabin, inside, out);

    hoverbike->rider_position[AXIS_X][slot] = position.x;
    hoverbike->rider_position[AXIS_Y][slot] = position.y;
    hoverbike->rider_position[AXIS_Z][slot] = position.z;
}

// ----------------------------------------------------------------------------
// Function: raider_place_hoverbike
// Purpose:  Moves a hoverbike to where it is along its route: arriving, it slows all
//           the way in to the breach, and leaving it picks up speed all the way out,
//           facing down the street throughout; then places its rider.
// Params:   world      - the world, for its breaches
//           population - population database
//           slot       - slot of the hoverbike
// Returns:  nothing
// Reads:    population.hoverbike phase, steps_left and breach
// Writes:   population.hoverbike position and yaw; see raider_place_rider
// ----------------------------------------------------------------------------
static void
raider_place_hoverbike(const World *world,
                       Population *population,
                       const s32 slot)
{
    HoverbikeTable *hoverbike = &population->hoverbike;
    const HoverbikeRoute route = raider_get_route(world, hoverbike->breach[slot]);
    const HoverbikePhase phase = (HoverbikePhase)hoverbike->phase[slot];
    const f32 left = (f32)hoverbike->steps_left[slot] / (f32)HOVERBIKE_FLIGHT_STEPS;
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

    hoverbike->yaw[slot] = route.yaw;
    hoverbike->position[AXIS_X][slot] = position.x;
    hoverbike->position[AXIS_Y][slot] = position.y;
    hoverbike->position[AXIS_Z][slot] = position.z;

    raider_place_rider(world, population, slot);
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
// Reads:    world.breach, population.hoverbike
// Writes:   population.hoverbike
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
    raider_place_hoverbike(world, population, slot);

    // It is drawn where it starts until the next step moves it.
    hoverbike->previous_yaw[slot] = hoverbike->yaw[slot];

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        hoverbike->previous_position[axis][slot] = hoverbike->position[axis][slot];
        hoverbike->previous_rider_position[axis][slot] = hoverbike->rider_position[axis][slot];
    }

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
            coming += (
                hoverbike->is_active[index] &&
                hoverbike->passenger_id[index] == TABLE_KEY_NONE &&
                world->breach.floor_number[hoverbike->breach[index]] == floor_number
            );
        }

        const s32 missing =
            raider_get_floor_quota(floor_number) -
            raider_count_on_floor(population, floor_number) -
            coming;

        for (s32 arrival = 0; arrival < missing && arrival < RAIDER_ARRIVALS_PER_WAVE; ++arrival)
        {
            // Every raider on its way needs a row of its own when it steps in.
            if (population->actor.row_count + arriving >= population->actor.row_capacity)
            {
                return;
            }

            const s32 breach =
                floor_number * BREACHES_PER_FLOOR +
                random_uniform_s32(&population->hostile_random, 0, BREACHES_PER_FLOOR - 1);

            if (!raider_launch_hoverbike(world, population, breach, TABLE_KEY_NONE))
            {
                return;
            }

            ++arriving;
        }
    }
}

// Documented in src/app/raider.h.
void
raider_update_stays(Population *population)
{
    ActorTable *actor = &population->actor;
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

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        const s32 floor_number = actor->home_floor[row];

        if (actor->actor_type[row] == ACTOR_TYPE_RAIDER &&
            actor->condition[row] == ACTOR_CONDITION_ALIVE &&
            !actor->stays_put[row] &&
            actor->stay_steps[row] > 0 &&
            floor_number >= 0 &&
            floor_number < TOWER_FLOOR_COUNT)
        {
            ++surplus[floor_number];
        }
    }

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (actor->actor_type[row] != ACTOR_TYPE_RAIDER ||
            actor->condition[row] != ACTOR_CONDITION_ALIVE ||
            actor->stays_put[row])
        {
            continue;
        }

        const s32 floor_number = actor->home_floor[row];

        // Those already leaving are no longer counted.
        if (actor->stay_steps[row] <= 0)
        {
            continue;
        }

        actor->stay_steps[row] = s32_max(0, actor->stay_steps[row] - DECISION_STEPS);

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
        world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row])) ==
            world->breach.floor_number[breach] &&
        dx * dx + dy * dy <= RAIDER_BOARD_REACH * RAIDER_BOARD_REACH;
}

// ----------------------------------------------------------------------------
// Function: raider_update_hoverbikes
// Purpose:  Moves every hoverbike on by a step. When it has drifted in to its breach,
//           the one it came for, if it is still alive and waiting there, is removed
//           from the population and walks aboard; a new raider is kept aboard, and
//           it leaves at once, when there is no room left for another actor. At the
//           end of the hang a new raider that has walked out is put in the tower,
//           just inside the breach, facing in; then it drifts out ahead and flies on
//           down the street, either way. A hoverbike that has flown away frees its slot.
// Params:   world      - the world, for its breaches
//           population - population database
// Returns:  nothing
// Reads:    world.breach
// Writes:   population.hoverbike; see raider_spawn and population_remove_actor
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

        // Whether a raider has just walked aboard, appearing where it stood.
        int is_boarding = false;

        if (--hoverbike->steps_left[slot] <= 0)
        {
            const HoverbikePhase phase = (HoverbikePhase)hoverbike->phase[slot];
            const s32 row = hoverbike->breach[slot];
            const int is_bringing = hoverbike->passenger_id[slot] == TABLE_KEY_NONE;

            if (phase == HOVERBIKE_PHASE_LEAVING)
            {
                hoverbike->is_active[slot] = 0;

                continue;
            }

            // It hangs at the breach while its rider walks out, or in; but one sent
            // when there was room may find none left, and its rider stays aboard.
            const int is_leaving =
                phase == HOVERBIKE_PHASE_UNLOADING ||
                (is_bringing && !population_has_room_for_actor(population));

            if (phase == HOVERBIKE_PHASE_ARRIVING && !is_bringing)
            {
                const s32 passenger = actor_table_find_row(
                    &population->actor,
                    hoverbike->passenger_id[slot]);

                // The one it came for is gone from the tower, and walks aboard.
                if (passenger != TABLE_ROW_NONE &&
                    raider_is_at_breach(world, population, passenger, row))
                {
                    population_remove_actor(population, hoverbike->passenger_id[slot]);

                    hoverbike->has_rider[slot] = 1;
                    is_boarding = true;
                }
            }

            if (phase == HOVERBIKE_PHASE_UNLOADING &&
                is_bringing &&
                population_has_room_for_actor(population))
            {
                // Its rider has walked out of the hatch in its left side, and is in the
                // tower, facing in.
                const f32 inward = hoverbike->yaw[slot] + 90.0f;

                raider_spawn(
                    population,
                    breach->floor_number[row],
                    breach->x[row],
                    breach->y[row],
                    inward >= 360.0f ? inward - 360.0f : inward);

                hoverbike->has_rider[slot] = 0;
            }

            if (is_leaving)
            {
                // It drifts out into the street and flies on down it.
                hoverbike->phase[slot] = (u8)HOVERBIKE_PHASE_LEAVING;
                hoverbike->steps_left[slot] = HOVERBIKE_FLIGHT_STEPS;
            }
            else
            {
                hoverbike->phase[slot] = (u8)HOVERBIKE_PHASE_UNLOADING;
                hoverbike->steps_left[slot] = HOVERBIKE_UNLOAD_STEPS;
            }
        }

        raider_place_hoverbike(world, population, slot);

        // A rider who has just walked aboard is drawn from where it stood, not from
        // the cabin it was not yet in.
        if (is_boarding)
        {
            for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
            {
                hoverbike->previous_rider_position[axis][slot] =
                    hoverbike->rider_position[axis][slot];
            }
        }
    }
}

// Documented in src/app/raider.h.
int
raider_send_hoverbike(const World *world,
                      Population *population,
                      const s32 breach)
{
    return (
        population_has_room_for_actor(population) &&
        raider_launch_hoverbike(world, population, breach, TABLE_KEY_NONE)
    );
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

        for (
            s32 breach = floor_number * BREACHES_PER_FLOOR;
            breach < (floor_number + 1) * BREACHES_PER_FLOOR;
            ++breach)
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
        random_uniform_s32(
            &population->hostile_random,
            RAIDER_PAUSE_STEPS_MIN,
            RAIDER_PAUSE_STEPS_MAX)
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

        navigation_request(
            population,
            actor_id,
            world->breach.x[breach],
            world->breach.y[breach],
            world->breach.floor_number[breach]);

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
        if (hoverbike->is_active[index] &&
            hoverbike->passenger_id[index] == actor_id &&
            hoverbike->phase[index] != HOVERBIKE_PHASE_LEAVING)
        {
            return TASK_STATUS_RUNNING;
        }
    }

    raider_launch_hoverbike(world, population, breach, actor_id);

    return TASK_STATUS_RUNNING;
}
