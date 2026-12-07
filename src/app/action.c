// ============================================================================
// File:    src/app/action.c
// Layer:   app
// Purpose: Implementation of the simulation driver, the work schedule and
//          the work functions declared in app/action.h.
// ============================================================================

#include "app/action.h"

#include <assert.h>

#include "app/navigation.h"
#include "app/physics.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "core/geometry.h"

const WorkRecord WORK_TABLE[WORK_COUNT] =
{
    // frequency, phase, system
    { 4, 0, work_decide },
    { 1, 0, work_scavenge },
    { 1, 0, work_navigate },
    { 1, 0, work_follow },
    { 1, 0, work_orient },
    { 1, 0, work_move }
};

// Documented in src/app/action.h.
void
work_decide(World* world, Population* population)
{
    DecisionTable* decision = &population->decision;
    const PathTable* path = &population->path;
    s32 decision_row;

    for (decision_row = 0; decision_row < decision->row_count; ++decision_row)
    {
        const s32 actor_id = decision->actor_id[decision_row];
        s32 path_row;

        if (decision->decision_timer[decision_row] > 0)
        {
            --decision->decision_timer[decision_row];
            continue;
        }

        decision->decision_timer[decision_row] = random_uniform_s32(&population->random, 10, 50);

        path_row = path_table_find_row(path, actor_id);

        if (path_row != TABLE_ROW_NONE &&
            (path->status[path_row] == PATH_STATUS_IDLE || path->status[path_row] == PATH_STATUS_UNREACHABLE))
        {
            rule_apply_behavior(world, population, actor_id);
        }
    }
}

// Documented in src/app/action.h.
void
work_scavenge(World* world, Population* population)
{
    scavenge_update(world, population);
}

// Documented in src/app/action.h.
void
work_navigate(World* world, Population* population)
{
    navigation_update(world, population, NAVIGATION_EXPANSION_BUDGET);
}

// Documented in src/app/action.h.
void
work_follow(World* world, Population* population)
{
    (void)world;

    navigation_follow(population);
}

// Documented in src/app/action.h.
void
work_orient(World* world, Population* population)
{
    ActorTable* actor = &population->actor;
    s32 row;

    (void)world;

    for (row = 0; row < actor->row_count; ++row)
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
work_move(World* world, Population* population)
{
    ActorTable* actor = &population->actor;
    s32 row;

    for (row = 0; row < actor->row_count; ++row)
    {
        if (!actor->is_kinematic[row])
        {
            physics_update_actor(world, actor, row);
        }
    }
}

// Documented in src/app/action.h.
void
action_init(Action* action)
{
    random_seed(&action->random, WORK_SEED);

    action->tick_count = 0;
}

// Documented in src/app/action.h.
void
action_update(Action* action, World* world, Population* population)
{
    s32 work_row;

    ++action->tick_count;

    for (work_row = 0; work_row < WORK_COUNT; ++work_row)
    {
        const WorkRecord* work = &WORK_TABLE[work_row];

        if (action_is_due(action, work))
        {
            work->work_function(world, population);
        }
    }
}

// Documented in src/app/action.h.
int
action_is_due(const Action* action, const WorkRecord* work)
{
    return (action->tick_count + (u64)work->phase) % (u64)work->frequency == 0;
}
