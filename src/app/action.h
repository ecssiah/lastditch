// ============================================================================
// File:    src/app/action.h
// Layer:   app
// Purpose: The fixed-step simulation driver. It owns the step counter and runs the
//          work schedule: a reference table that lists every simulation system
//          together with how often it runs.
// ============================================================================

#ifndef APP_ACTION_H
#define APP_ACTION_H

#include "app/constants.h"
#include "app/population.h"
#include "app/world.h"

#include "core/random.h"
#include "core/types.h"

struct World;
struct Population;

// Signature of a simulation system that can be scheduled. A system is a transform over tables: it
// receives the world and population databases and updates rows in place.
typedef void (*WorkFunction)(struct World *world,
                             struct Population *population);

// Row type of WORK_TABLE. The work runs on every simulation step for which (step + phase) is a
// multiple of frequency.
typedef struct WorkRecord
{
    // Run once every this many simulation steps; at least 1.
    s32 frequency;
    // Offset added to the step number before testing the frequency.
    s32 phase;
    // System to run.
    WorkFunction work_function;
} WorkRecord;

// Rows of WORK_TABLE.
#define WORK_COUNT 15

// State of the simulation driver.
typedef struct Action
{
    // Random stream reserved for scheduled work, seeded with WORK_SEED.
    Random random;
    // Number of simulation steps started so far.
    u64 tick_count;
} Action;

extern const WorkRecord WORK_TABLE[WORK_COUNT];

void action_init(Action *action);

void action_update(Action *action,
                   World *world,
                   Population *population);

int action_is_due(const Action *action,
                  const WorkRecord *work);

void work_judges(World *world,
                 Population *population);

void work_life(World *world,
               Population *population);

void work_remember(World *world,
                   Population *population);

void work_messages(World *world,
                   Population *population);

void work_clock(World *world,
                Population *population);

void work_ships(World *world,
                Population *population);

void work_raiders(World *world,
                  Population *population);

void work_needs(World *world,
                Population *population);

void work_tasks(World *world,
                Population *population);

void work_navigate(World *world,
                   Population *population);

void work_follow(World *world,
                 Population *population);

void work_raider_stays(World *world,
                       Population *population);

void work_orient(World *world,
                 Population *population);

void work_move(World *world,
               Population *population);

void work_combat(World *world,
                 Population *population);

#endif
