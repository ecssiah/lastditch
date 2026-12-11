// ============================================================================
// File:    src/app/action.c
// Layer:   app
// Purpose: Implementation of the simulation driver, the work schedule and
//          the work functions declared in app/action.h.
// ============================================================================

#include "app/action.h"

#include <assert.h>

#include "app/combat.h"
#include "app/judge.h"
#include "app/navigation.h"
#include "app/need.h"
#include "app/physics.h"
#include "app/scavenger.h"
#include "app/task.h"
#include "app/trade.h"
#include "core/geometry.h"

const WorkRecord WORK_TABLE[WORK_COUNT] =
{
    // frequency, phase, system
    { JUDGE_DECISION_STEPS, 0, work_judges },
    { 1, 0, work_clock },
    { 1, 0, work_messages },
    { 1, 0, work_ships },
    { 1, 0, work_scavengers },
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
work_scavengers(World *world,
                Population *population)
{
    scavenger_update(world, population);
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
work_orient(World *world,
            Population *population)
{
    ActorTable *actor = &population->actor;

    (void)world;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        const f32 alpha = 1.0f - f32_exp(-actor->turn_speed[row] * FIXED_FRAME_TIME_32);

        actor->movement_yaw[row] = angle_interpolate_to(
            actor->movement_yaw[row],
            actor->rotation_target[AXIS_Z][row],
            actor->turn_speed[row],
            FIXED_FRAME_TIME_32
        );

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

        actor->orientation[row] = quaternion_spherical_interpolation_to(
            actor->orientation[row],
            quaternion_from_euler_degrees(
                actor->rotation_target[AXIS_X][row],
                actor->rotation_target[AXIS_Y][row],
                actor->rotation_target[AXIS_Z][row]
            ),
            alpha
        );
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
