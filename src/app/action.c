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

// Nearest the heading comes to its target, in degrees, before it is put on it: the
// smoothing alone stalls a few float steps short of most headings.
#define ACTION_FACING_DEGREES 0.01f

// The work schedule. On every simulation step the rows that are due run in table order, so the
// order of the rows is the order of the systems within a step.
//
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

// Judge system. Lets every judge look over its nation.
void
work_judges(World *world,
            Population *population)
{
    judge_update(world, population, JUDGE_DECISION_STEPS);
}

// Life system: runs the actors' lives over the LIFE_STEPS of world time since the last look:
// children growing up, births and old age.
void
work_life(World *world,
          Population *population)
{
    const s64 seconds = (s64)LIFE_STEPS * (s64)CALENDAR_SECONDS_PER_DAY / (s64)DAY_STEPS;

    life_update(population, (s64)clock_get_world_seconds(&world->clock), seconds);
}

// Clock system. Moves the time of day on by one step.
void
work_clock(World *world,
           Population *population)
{
    (void)population;

    clock_advance(&world->clock);
}

// Message system. Ages the player's messages.
void
work_messages(World *world,
              Population *population)
{
    (void)world;

    message_log_update(&population->message);
}

// Ship system. Advances every trading ship and trader.
void
work_ships(World *world,
           Population *population)
{
    (void)world;

    trade_update_ships(population);
}

// Raider system. Places the tower's first raiders, and sends and flies the hoverbikes that bring
// more.
void
work_raiders(World *world,
             Population *population)
{
    raider_update(world, population);
}

// Need system. Advances every agent's food, water and rest.
void
work_needs(World *world,
           Population *population)
{
    (void)world;

    need_update(population);
}

// Task system. Advances every agent's list of tasks.
void
work_tasks(World *world,
           Population *population)
{
    actor_grid_build(&population->actor_grid, &population->agents);
    task_update(world, population);
}

// Navigation search system. Runs waiting path searches within the budget of one simulation step.
void
work_navigate(World *world,
              Population *population)
{
    navigation_update(world, population, NAVIGATION_EXPANSION_BUDGET);
}

// Route following system. Steers every actor along its route.
void
work_follow(World *world,
            Population *population)
{
    (void)world;

    navigation_follow(population);
}

// Remembering system, first in every step. Keeps where every actor, ship and hoverbike is and how
// each is turned, as the step begins, so that the renderer can draw each between where it was and
// where the step leaves it. Nothing in the simulation reads what it keeps.
void
work_remember(World *world,
              Population *population)
{
    (void)world;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];

        agent->previous_position = agent->position;
        agent->previous_yaw = agent->movement_yaw;
    }

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        Ship *ship = &population->ship[nation];

        ship->previous_position = ship->position;
    }

    for (s32 slot = 0; slot < HOVERBIKE_CAPACITY; ++slot)
    {
        Hoverbike *hoverbike = &population->hoverbike[slot];

        hoverbike->previous_position = hoverbike->position;
        hoverbike->previous_rider_position = hoverbike->rider_position;
        hoverbike->previous_yaw = hoverbike->yaw;
    }
}

// Raider stay system, a decision made every DECISION_STEPS: counts down the raiders' stays and
// sends away a floor's surplus.
void
work_raider_stays(World *world,
                  Population *population)
{
    (void)world;

    raider_update_stays(population);
}

// Orientation system. Turns every actor's heading smoothly towards its target, by exponential
// smoothing, putting it on the target once within a hundredth of a degree; an actor already facing
// its target is left alone. The heading is all the simulation and the renderer turn an actor by.
void
work_orient(World *world,
            Population *population)
{
    (void)world;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];
        const f32 target_yaw = agent->rotation_target.z;

        // One facing its target has nothing to turn.
        if (agent->movement_yaw == target_yaw)
        {
            continue;
        }

        agent->movement_yaw = angle_interpolate_to(
            agent->movement_yaw,
            target_yaw,
            agent->turn_speed,
            FIXED_FRAME_TIME_32
        );

        if (
            f32_abs(angle_get_shortest_delta(agent->movement_yaw, target_yaw)) <=
            ACTION_FACING_DEGREES
        )
        {
            agent->movement_yaw = target_yaw;
        }

        // Turning the short way can pass through north; the heading stays in
        // its domain, 0 to 360 degrees.
        if (agent->movement_yaw < 0.0f)
        {
            agent->movement_yaw += 360.0f;
        }
        else if (agent->movement_yaw > 360.0f)
        {
            agent->movement_yaw -= 360.0f;
        }
    }
}

// Movement system. Advances every actor by one physics step, except those another system is moving.
void
work_move(World *world,
          Population *population)
{
    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];

        if (!agent->is_kinematic)
        {
            physics_update_actor(world, agent);
        }
    }
}

// Combat system. Fighters look out for their enemies and fire, and projectiles fly and strike, once
// every actor has moved.
void
work_combat(World *world,
            Population *population)
{
    actor_grid_build(&population->actor_grid, &population->agents);
    combat_update(world, population);
}

// Resets the simulation driver.
void
action_init(Action *action)
{
    random_seed(&action->random, WORK_SEED);

    action->tick_count = 0;
}

// Runs one simulation step: advances the step counter and calls every work function that is due on
// the new step.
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

// Tests whether a row of the work schedule runs on the current simulation step.
int
action_is_due(const Action *action,
              const WorkRecord *work)
{
    return (action->tick_count + (u64)work->phase) % (u64)work->frequency == 0;
}
