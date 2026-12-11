// ============================================================================
// File:    src/app/scavenger.c
// Layer:   app
// Purpose: Implementation of the scavengers declared in app/scavenger.h.
// ============================================================================

#include "app/scavenger.h"

#include "app/combat.h"
#include "app/data/direction.h"
#include "app/population.h"
#include "app/scavenge.h"
#include "app/world.h"
#include "core/geometry.h"
#include "core/log.h"

// ----------------------------------------------------------------------------
// Constants: scavenger placing
// Purpose:   Limits of the search for somewhere to put a scavenger.
// ----------------------------------------------------------------------------
// Cells tried for a scavenger before it is left out.
#define SCAVENGER_PLACE_ATTEMPTS 64

// Documented in src/app/scavenger.h.
s32
scavenger_get_floor_quota(const s32 floor_number)
{
    if (floor_number < 0 || floor_number >= ROOF_FLOOR_NUMBER)
    {
        return 0;
    }

    return SCAVENGER_FLOOR_QUOTA_BASE + (ROOF_FLOOR_NUMBER - 1 - floor_number) / SCAVENGER_FLOORS_PER_QUOTA;
}

// Documented in src/app/scavenger.h.
s32
scavenger_get_floor_level(const s32 floor_number)
{
    return SCAVENGER_LEVEL_BASE + (ROOF_FLOOR_NUMBER - 1 - floor_number);
}

// Documented in src/app/scavenger.h.
s32
scavenger_count_on_floor(const Population *population,
                         const s32 floor_number)
{
    const ActorTable *actor = &population->actor;
    s32 count = 0;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        count += actor->actor_type[row] == ACTOR_TYPE_SCAVENGER && actor->condition[row] == ACTOR_CONDITION_ALIVE &&
            actor->home_floor[row] == floor_number;
    }

    return count;
}

// Documented in src/app/scavenger.h.
s32
scavenger_spawn(Population *population,
                const s32 floor_number,
                const s32 x,
                const s32 y,
                const f32 yaw)
{
    return scavenger_spawn_at_level(population, floor_number, x, y, yaw, scavenger_get_floor_level(floor_number));
}

// Documented in src/app/scavenger.h.
s32
scavenger_spawn_at_level(Population *population,
                         const s32 floor_number,
                         const s32 x,
                         const s32 y,
                         const f32 yaw,
                         const s32 level)
{
    ActorRecord scavenger;

    scavenger.actor_id = sequence_next(&population->actor.id_sequence);
    scavenger.actor_type = ACTOR_TYPE_SCAVENGER;
    scavenger.nation_type = NATION_TYPE_NONE;
    scavenger.move_speed = ACTOR_DEFAULT_MOVE_SPEED * SCAVENGER_SPEED_SHARE;
    scavenger.turn_speed = ACTOR_DEFAULT_TURN_SPEED;
    scavenger.position = vec3_make((f32)x + 0.5f, (f32)y + 0.5f, (f32)(world_get_height(floor_number) + 1) + 0.90f);
    scavenger.position_target = scavenger.position;
    scavenger.orientation = quaternion_from_euler_degrees(0.0f, 0.0f, yaw);
    scavenger.rotation_target = vec3_make(0.0f, 0.0f, yaw);
    scavenger.movement_yaw = yaw;
    scavenger.velocity = vec3_make(0.0f, 0.0f, 0.0f);
    scavenger.collision_enabled = true;
    scavenger.collider_radius = vec3_make(0.40f, 0.40f, 0.90f);
    scavenger.is_grounded = false;

    const s32 row = actor_table_insert(&population->actor, &scavenger);

    population->actor.level[row] = level;
    population->actor.home_floor[row] = floor_number;

    task_table_insert(&population->tasks, scavenger.actor_id);
    path_table_insert(&population->path, scavenger.actor_id);
    inventory_table_insert(&population->inventory, scavenger.actor_id);

    const s32 equipment_row = equipment_table_insert(&population->equipment, scavenger.actor_id);

    equipment_table_wear(&population->equipment, equipment_row, combat_make_firearm(level));
    equipment_table_wear(&population->equipment, equipment_row, combat_make_shield(level));

    return row;
}

// ----------------------------------------------------------------------------
// Function: scavenger_find_place
// Purpose:  Finds a random cell of a floor a scavenger could stand in: in one of its
//           rooms or halls, not the elevator's.
// Params:   world        - the world to read
//           population   - population database, for its random stream
//           floor_number - the floor
//           x            - receives the cell along X
//           y            - receives the cell along Y
// Returns:  true when one was found within SCAVENGER_PLACE_ATTEMPTS tries.
// Reads:    world.area, world.cell.block_type
// Writes:   x, y, population.hostile_random
// ----------------------------------------------------------------------------
static int
scavenger_find_place(const World *world,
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

    for (s32 attempt = 0; attempt < SCAVENGER_PLACE_ATTEMPTS && count > 0; ++attempt)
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
// Function: scavenger_place_all
// Purpose:  Gives every tower floor its full number of scavengers, standing about
//           it facing every way.
// Params:   world      - the world to read
//           population - population database
// Returns:  nothing
// Reads:    world.area, world.cell.block_type
// Writes:   population.hostile_random; see scavenger_spawn
// ----------------------------------------------------------------------------
static void
scavenger_place_all(const World *world,
                    Population *population)
{
    for (s32 floor_number = 0; floor_number < ROOF_FLOOR_NUMBER; ++floor_number)
    {
        for (s32 index = 0; index < scavenger_get_floor_quota(floor_number); ++index)
        {
            s32 x;
            s32 y;

            if (scavenger_find_place(world, population, floor_number, &x, &y))
            {
                scavenger_spawn(population, floor_number, x, y, random_uniform_f32(&population->hostile_random, 0.0f, 360.0f));
            }
        }
    }

    LOG_INFO("SCAVENGERS PLACED: %i actors", (int)population->actor.row_count);
}

// ----------------------------------------------------------------------------
// Function: scavenger_get_hover
// Purpose:  Finds where a drop ship hangs to put its scavenger in through a breach,
//           and where it flies in from and away to.
// Params:   world  - the world, for its breaches
//           breach - row of the breach
//           far    - non-zero for the far end of the flight, out over the city
// Returns:  The bottom center of the ship, in world space.
// Reads:    world.breach, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
static Vec3
scavenger_get_hover(const World *world,
                    const s32 breach,
                    const int far)
{
    const BreachTable *table = &world->breach;
    const s32 *normal = DIRECTION_NORMAL[table->direction[breach]];
    const f32 out = 1.0f + DROP_SHIP_STANDOFF + (far ? DROP_SHIP_FLIGHT_DISTANCE : 0.0f);

    return vec3_make(
        (f32)table->x[breach] + 0.5f + (f32)normal[AXIS_X] * out,
        (f32)table->y[breach] + 0.5f + (f32)normal[AXIS_Y] * out,
        (f32)(world_get_height(table->floor_number[breach]) + 1) + (far ? DROP_SHIP_FLIGHT_RISE : 0.0f)
    );
}

// ----------------------------------------------------------------------------
// Function: scavenger_place_ship
// Purpose:  Moves a drop ship to where it is along its trip, easing in and out at
//           the breach.
// Params:   world      - the world, for its breaches
//           population - population database
//           slot       - slot of the ship
// Returns:  nothing
// Reads:    population.drop_ship phase, steps_left and breach
// Writes:   population.drop_ship.position
// ----------------------------------------------------------------------------
static void
scavenger_place_ship(const World *world,
                     Population *population,
                     const s32 slot)
{
    DropShipTable *ship = &population->drop_ship;
    const DropShipPhase phase = (DropShipPhase)ship->phase[slot];
    const f32 left = (f32)ship->steps_left[slot] / (f32)DROP_SHIP_FLIGHT_STEPS;
    // How far out the ship is, from 0 at the breach to 1 out over the city.
    const f32 out = phase == DROP_SHIP_PHASE_UNLOADING ? 0.0f : phase == DROP_SHIP_PHASE_ARRIVING ? left : 1.0f - left;
    const f32 eased = out * out;
    const Vec3 near = scavenger_get_hover(world, ship->breach[slot], false);
    const Vec3 far = scavenger_get_hover(world, ship->breach[slot], true);

    ship->position[AXIS_X][slot] = near.x + (far.x - near.x) * eased;
    ship->position[AXIS_Y][slot] = near.y + (far.y - near.y) * eased;
    ship->position[AXIS_Z][slot] = near.z + (far.z - near.z) * eased;
}

// ----------------------------------------------------------------------------
// Function: scavenger_send_ship
// Purpose:  Sends a drop ship to a random breach of a random floor that has fewer
//           scavengers, counting those already on their way, than it holds. With
//           every floor full, or every ship out, none is sent.
// Params:   world      - the world, for its breaches
//           population - population database
// Returns:  nothing
// Reads:    world.breach, population.drop_ship; see scavenger_count_on_floor
// Writes:   population.drop_ship, population.hostile_random
// ----------------------------------------------------------------------------
static void
scavenger_send_ship(const World *world,
                    Population *population)
{
    DropShipTable *ship = &population->drop_ship;
    Random *random = &population->hostile_random;
    s32 wanting[TOWER_FLOOR_COUNT];
    s32 wanting_count = 0;
    s32 slot = TABLE_ROW_NONE;

    for (s32 index = 0; index < DROP_SHIP_CAPACITY && slot == TABLE_ROW_NONE; ++index)
    {
        slot = ship->is_active[index] ? TABLE_ROW_NONE : index;
    }

    if (slot == TABLE_ROW_NONE || world->breach.row_count == 0)
    {
        return;
    }

    for (s32 floor_number = 0; floor_number < TOWER_FLOOR_COUNT; ++floor_number)
    {
        s32 coming = 0;

        for (s32 index = 0; index < DROP_SHIP_CAPACITY; ++index)
        {
            coming += ship->is_active[index] && world->breach.floor_number[ship->breach[index]] == floor_number;
        }

        if (scavenger_count_on_floor(population, floor_number) + coming < scavenger_get_floor_quota(floor_number))
        {
            wanting[wanting_count++] = floor_number;
        }
    }

    if (wanting_count == 0)
    {
        return;
    }

    const s32 floor_number = wanting[random_uniform_s32(random, 0, wanting_count - 1)];
    const s32 breach = floor_number * BREACHES_PER_FLOOR + random_uniform_s32(random, 0, BREACHES_PER_FLOOR - 1);
    const s32 *normal = DIRECTION_NORMAL[world->breach.direction[breach]];
    const f32 yaw = f32_to_degrees(f32_atan2((f32)normal[AXIS_Y], (f32)normal[AXIS_X]));

    ship->is_active[slot] = 1;
    ship->phase[slot] = (u8)DROP_SHIP_PHASE_ARRIVING;
    ship->steps_left[slot] = DROP_SHIP_FLIGHT_STEPS;
    ship->breach[slot] = breach;
    ship->yaw[slot] = yaw < 0.0f ? yaw + 360.0f : yaw;

    scavenger_place_ship(world, population, slot);
}

// ----------------------------------------------------------------------------
// Function: scavenger_update_ships
// Purpose:  Moves every drop ship on by a step. At the end of its unloading its
//           scavenger steps in through the breach, facing into the tower; a ship
//           that has flown away frees its slot.
// Params:   world      - the world, for its breaches
//           population - population database
// Returns:  nothing
// Reads:    world.breach
// Writes:   population.drop_ship; see scavenger_spawn
// ----------------------------------------------------------------------------
static void
scavenger_update_ships(const World *world,
                       Population *population)
{
    DropShipTable *ship = &population->drop_ship;
    const BreachTable *breach = &world->breach;

    for (s32 slot = 0; slot < DROP_SHIP_CAPACITY; ++slot)
    {
        if (!ship->is_active[slot])
        {
            continue;
        }

        if (--ship->steps_left[slot] <= 0)
        {
            const DropShipPhase phase = (DropShipPhase)ship->phase[slot];

            if (phase == DROP_SHIP_PHASE_ARRIVING)
            {
                ship->phase[slot] = (u8)DROP_SHIP_PHASE_UNLOADING;
                ship->steps_left[slot] = DROP_SHIP_UNLOAD_STEPS;
            }
            else if (phase == DROP_SHIP_PHASE_UNLOADING)
            {
                const s32 row = ship->breach[slot];

                scavenger_spawn(population, breach->floor_number[row], breach->x[row], breach->y[row], ship->yaw[slot] + 180.0f);

                ship->phase[slot] = (u8)DROP_SHIP_PHASE_LEAVING;
                ship->steps_left[slot] = DROP_SHIP_FLIGHT_STEPS;
            }
            else
            {
                ship->is_active[slot] = 0;

                continue;
            }
        }

        scavenger_place_ship(world, population, slot);
    }
}

// Documented in src/app/scavenger.h.
void
scavenger_update(const World *world,
                 Population *population)
{
    if (!population->scavengers_are_enabled)
    {
        return;
    }

    if (!population->scavengers_are_placed)
    {
        scavenger_place_all(world, population);

        population->scavengers_are_placed = 1;
        population->scavenger_arrival_wait = SCAVENGER_ARRIVAL_STEPS;
    }

    scavenger_update_ships(world, population);

    if (--population->scavenger_arrival_wait <= 0)
    {
        population->scavenger_arrival_wait = SCAVENGER_ARRIVAL_STEPS;

        scavenger_send_ship(world, population);
    }
}

// Documented in src/app/scavenger.h.
void
scavenger_plan(World *world,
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

    // One that stays put stands where it is, ready.
    if (actor->stays_put[actor_row])
    {
        task_table_append(tasks, row, TASK_TYPE_PAUSE, 0, 0, floor_number, SCAVENGER_PAUSE_STEPS_MIN);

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
        random_uniform_s32(&population->hostile_random, SCAVENGER_PAUSE_STEPS_MIN, SCAVENGER_PAUSE_STEPS_MAX)
    );
}
