#ifndef APP_TASK_H
#define APP_TASK_H

#include "core/types.h"

#define TASK_CAPACITY 8

typedef enum TaskType
{
    TASK_TYPE_WALK,
    TASK_TYPE_PAUSE,
    TASK_TYPE_SEARCH_RESOURCE,
    TASK_TYPE_GATHER_BLOCK,
    TASK_TYPE_STASH_BLOCK,
    TASK_TYPE_WANDER,
    TASK_TYPE_IDLE,
    TASK_TYPE_CONSUME,
    TASK_TYPE_TAKE_BLOCK,
    TASK_TYPE_OFFER,
    TASK_TYPE_RAISE_STATION,
    TASK_TYPE_SALVAGE,
    TASK_TYPE_FORM_SLICE,
    TASK_TYPE_BUILD_SLICE,
    TASK_TYPE_ENGAGE,
    TASK_TYPE_LOOT,
    TASK_TYPE_FLEE,
    TASK_TYPE_DEPART,
    TASK_TYPE_FEED,
    TASK_TYPE_LOAD_STATION,
    TASK_TYPE_COLLECT_BATCH,
    TASK_TYPE_FURNISH,
    TASK_TYPE_PANTRY,
    TASK_TYPE_SLEEP,
    TASK_TYPE_COUNT
} TaskType;

typedef struct Task
{
    u8 type;
    u8 phase;
    s32 x;
    s32 y;
    s32 floor_number;
    s32 counter;
} Task;

struct Agent;

void task_append(struct Agent *agent,
                 TaskType type,
                 s32 x,
                 s32 y,
                 s32 floor_number,
                 s32 counter);

void task_push_front(struct Agent *agent,
                     TaskType type,
                     s32 x,
                     s32 y,
                     s32 floor_number,
                     s32 counter);

void task_pop_front(struct Agent *agent);

struct World;
struct Population;

typedef enum TaskStatus
{
    TASK_STATUS_RUNNING,
    TASK_STATUS_DONE,
    TASK_STATUS_FAILED
} TaskStatus;

typedef TaskStatus (*TaskUpdateFunction)(struct World *world,
                                         struct Population *population,
                                         struct Agent *agent);

typedef struct TaskRecord
{
    const char *name;
    TaskUpdateFunction update;
    int finishes_when_interrupted;
} TaskRecord;

extern const TaskRecord TASK_RECORD[TASK_TYPE_COUNT];

int task_is_queued_by_other(const struct Population *population,
                            const struct Agent *agent,
                            TaskType type,
                            s32 x);

void task_update(struct World *world,
                 struct Population *population);

void task_interrupt(struct World *world,
                    struct Population *population,
                    struct Agent *agent);

#endif
