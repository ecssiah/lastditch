#ifndef APP_ACTION_H
#define APP_ACTION_H

#include "app/constants.h"
#include "app/population.h"
#include "app/world.h"

#include "core/random.h"
#include "core/types.h"

struct World;
struct Population;

typedef void (*WorkFunction)(struct World *world,
                             struct Population *population);

typedef struct WorkRecord
{
    s32 frequency;
    s32 phase;
    WorkFunction work_function;
} WorkRecord;

#define WORK_COUNT 15

typedef struct Action
{
    Random random;
    u64 tick_count;
} Action;

extern const WorkRecord WORK_RECORD[WORK_COUNT];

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
