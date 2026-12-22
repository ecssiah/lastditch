#include "app/immigration.h"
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

#define ACTION_FACING_DEGREES 0.01f

const WorkRecord WORK_RECORD[WORK_COUNT] =
{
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

void
work_judges(World *world,
            Population *population)
{
    judge_update(world, population, JUDGE_DECISION_STEPS);
}

void
work_life(World *world,
          Population *population)
{
    const s64 seconds = (s64)LIFE_STEPS * (s64)CALENDAR_SECONDS_PER_DAY / (s64)DAY_STEPS;

    life_update(population, (s64)clock_get_world_seconds(&world->clock), seconds);
}

void
work_clock(World *world,
           Population *population)
{
    (void)population;

    clock_advance(&world->clock);
}

void
work_messages(World *world,
              Population *population)
{
    (void)world;

    message_log_update(&population->message);
}

void
work_ships(World *world,
           Population *population)
{
    trade_update_ships(population);
    immigration_update(world, population);
}

void
work_raiders(World *world,
             Population *population)
{
    raider_update(world, population);
}

void
work_needs(World *world,
           Population *population)
{
    (void)world;

    need_update(population);
}

void
work_tasks(World *world,
           Population *population)
{
    actor_grid_build(&population->actor_grid, &population->agents);
    task_update(world, population);
}

void
work_navigate(World *world,
              Population *population)
{
    navigation_update(world, population, NAVIGATION_EXPANSION_BUDGET);
}

void
work_follow(World *world,
            Population *population)
{
    (void)world;

    navigation_follow(population);
}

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

        ImmigrantShip *immigrant_ship = &population->immigrant_ship[nation];

        immigrant_ship->previous_position = immigrant_ship->position;
    }

    for (s32 slot = 0; slot < HOVERBIKE_CAPACITY; ++slot)
    {
        Hoverbike *hoverbike = &population->hoverbike[slot];

        hoverbike->previous_position = hoverbike->position;
        hoverbike->previous_rider_position = hoverbike->rider_position;
        hoverbike->previous_yaw = hoverbike->yaw;
    }
}

void
work_raider_stays(World *world,
                  Population *population)
{
    (void)world;

    raider_update_stays(population);
}

void
work_orient(World *world,
            Population *population)
{
    (void)world;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];
        const f32 target_yaw = agent->rotation_target.z;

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

void
work_combat(World *world,
            Population *population)
{
    actor_grid_build(&population->actor_grid, &population->agents);
    combat_update(world, population);
}

void
action_init(Action *action)
{
    random_seed(&action->random, WORK_SEED);

    action->tick_count = 0;
}

void
action_update(Action *action,
              World *world,
              Population *population)
{
    ++action->tick_count;

    for (s32 work_index = 0; work_index < WORK_COUNT; ++work_index)
    {
        const WorkRecord *work = &WORK_RECORD[work_index];

        if (action_is_due(action, work))
        {
            work->work_function(world, population);
        }
    }
}

int
action_is_due(const Action *action,
              const WorkRecord *work)
{
    return (action->tick_count + (u64)work->phase) % (u64)work->frequency == 0;
}
