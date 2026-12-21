// ============================================================================
// File:    src/app/action.c
// Layer:   app
// Purpose: Implementation of the simulation driver, the work schedule and
//          the work functions declared in app/action.h.
// ============================================================================

#include "app/action.h"

#include <assert.h>
#include <string.h>

#include "app/combat.h"
#include "app/judge.h"
#include "app/life.h"
#include "app/navigation.h"
#include "app/need.h"
#include "app/physics.h"
#include "app/raider.h"
#include "app/task.h"
#include "app/trade.h"
#include "core/geometry.h"

// ----------------------------------------------------------------------------
// Constants: facing
// Purpose:   When an actor's heading counts as on its target.
// ----------------------------------------------------------------------------
// Nearest the heading comes to its target, in degrees, before it is put on it: the
// smoothing alone stalls a few float steps short of most headings.
#define ACTION_FACING_DEGREES 0.01f

// The judges look over their nations on the first step, before any agent decides what
// to do from what they find, and every JUDGE_DECISION_STEPS after.
const WorkRecord WORK_TABLE[WORK_COUNT] =
{
    // frequency, phase, system
    { 1, 0, work_remember },
    { JUDGE_DECISION_STEPS, JUDGE_DECISION_STEPS - 1, work_judges },
    { LIFE_STEPS, 0, work_life },
    { 1, 0, work_clock },
    { 1, 0, work_messages },
    { 1, 0, work_ships },
    { 1, 0, work_raiders },
    { DECISION_STEPS, 0, work_raider_stays },
    { 1, 0, work_needs },
    { 1, 0, work_tasks },
    { 1, 0, work_navigate },
    { 1, 0, work_follow },
    { 1, 0, work_orient },
    { 1, 0, work_move },
    { 1, 0, work_combat }
};

// Documented in src/app/action.h.
void
work_judges(World *world,
            Population *population)
{
    judge_update(world, population, JUDGE_DECISION_STEPS);
}

// Documented in src/app/action.h.
void
work_life(World *world,
          Population *population)
{
    const s64 seconds = (s64)LIFE_STEPS * (s64)CALENDAR_SECONDS_PER_DAY / (s64)DAY_STEPS;

    life_update(population, (s64)clock_get_world_seconds(&world->clock), seconds);
}

// Documented in src/app/action.h.
void
work_clock(World *world,
           Population *population)
{
    (void)population;

    clock_advance(&world->clock);
}

// Documented in src/app/action.h.
void
work_messages(World *world,
              Population *population)
{
    (void)world;

    message_table_update(&population->message);
}

// Documented in src/app/action.h.
void
work_ships(World *world,
           Population *population)
{
    (void)world;

    trade_update_ships(population);
}

// Documented in src/app/action.h.
void
work_raiders(World *world,
             Population *population)
{
    raider_update(world, population);
}

// Documented in src/app/action.h.
void
work_needs(World *world,
           Population *population)
{
    (void)world;

    need_update(population);
}

// Documented in src/app/action.h.
void
work_tasks(World *world,
           Population *population)
{
    actor_grid_build(&population->actor_grid, &population->actor);
    task_update(world, population);
}

// Documented in src/app/action.h.
void
work_navigate(World *world,
              Population *population)
{
    navigation_update(world, population, NAVIGATION_EXPANSION_BUDGET);
}

// Documented in src/app/action.h.
void
work_follow(World *world,
            Population *population)
{
    (void)world;

    navigation_follow(population);
}

// Documented in src/app/action.h.
void
work_remember(World *world,
              Population *population)
{
    ActorTable *actor = &population->actor;
    ShipTable *ship = &population->ship;
    HoverbikeTable *hoverbike = &population->hoverbike;

    (void)world;

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        memcpy(
            actor->previous_position[axis],
            actor->position[axis],
            sizeof(f32) * (size_t)actor->row_count
        );
        memcpy(
            ship->previous_position[axis],
            ship->position[axis],
            sizeof(f32) * (size_t)ship->row_count
        );
        memcpy(
            hoverbike->previous_position[axis],
            hoverbike->position[axis],
            sizeof(hoverbike->position[axis])
        );
        memcpy(
            hoverbike->previous_rider_position[axis],
            hoverbike->rider_position[axis],
            sizeof(hoverbike->rider_position[axis])
        );
    }

    memcpy(actor->previous_yaw, actor->movement_yaw, sizeof(f32) * (size_t)actor->row_count);
    memcpy(hoverbike->previous_yaw, hoverbike->yaw, sizeof(hoverbike->yaw));
}

// Documented in src/app/action.h.
void
work_raider_stays(World *world,
                  Population *population)
{
    (void)world;

    raider_update_stays(population);
}

// Documented in src/app/action.h.
void
work_orient(World *world,
            Population *population)
{
    ActorTable *actor = &population->actor;

    (void)world;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        const f32 target_yaw = actor->rotation_target[AXIS_Z][row];

        // One facing its target has nothing to turn.
        if (actor->movement_yaw[row] == target_yaw)
        {
            continue;
        }

        actor->movement_yaw[row] = angle_interpolate_to(
            actor->movement_yaw[row],
            target_yaw,
            actor->turn_speed[row],
            FIXED_FRAME_TIME_32
        );

        if (
            f32_abs(angle_get_shortest_delta(actor->movement_yaw[row], target_yaw)) <=
            ACTION_FACING_DEGREES
        )
        {
            actor->movement_yaw[row] = target_yaw;
        }

        // Turning the short way can pass through north; the heading stays in
        // its domain, 0 to 360 degrees.
        if (actor->movement_yaw[row] < 0.0f)
        {
            actor->movement_yaw[row] += 360.0f;
        }
        else if (actor->movement_yaw[row] > 360.0f)
        {
            actor->movement_yaw[row] -= 360.0f;
        }
    }
}

// Documented in src/app/action.h.
void
work_move(World *world,
          Population *population)
{
    ActorTable *actor = &population->actor;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (!actor->is_kinematic[row])
        {
            physics_update_actor(world, actor, row);
        }
    }
}

// Documented in src/app/action.h.
void
work_combat(World *world,
            Population *population)
{
    actor_grid_build(&population->actor_grid, &population->actor);
    combat_update(world, population);
}

// Documented in src/app/action.h.
void
action_init(Action *action)
{
    random_seed(&action->random, WORK_SEED);

    action->tick_count = 0;
}

// Documented in src/app/action.h.
void
action_update(Action *action,
              World *world,
              Population *population)
{
    ++action->tick_count;

    for (s32 work_row = 0; work_row < WORK_COUNT; ++work_row)
    {
        const WorkRecord *work = &WORK_TABLE[work_row];

        if (action_is_due(action, work))
        {
            work->work_function(world, population);
        }
    }
}

// Documented in src/app/action.h.
int
action_is_due(const Action *action,
              const WorkRecord *work)
{
    return (action->tick_count + (u64)work->phase) % (u64)work->frequency == 0;
}
