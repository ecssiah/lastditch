// ============================================================================
// File:    src/app/task.h
// Layer:   app
// Purpose: The task system and the task list, the ordered list of things each agent
//          is doing and means to do next. Every agent works through its list. When
//          the list runs out, the agent decides for itself what to do next
//          (app/survival.h). When an agent is interrupted, each task on the list
//          decides whether it finishes or is dropped, and the agent decides again
//          once the list is empty.
// ============================================================================

#ifndef APP_TASK_H
#define APP_TASK_H

#include "core/types.h"

// How long an agent's list of tasks can be.
// Tasks one agent can have at once.
#define TASK_CAPACITY 8

// Domain of Task.type and key of TASK_TABLE: what a task is.
typedef enum TaskType
{
    // Walk to a cell on a floor.
    TASK_TYPE_WALK,
    // Stand still for a number of simulation steps.
    TASK_TYPE_PAUSE,
    // Wander the floor being scavenged until a resource comes into sight.
    TASK_TYPE_SEARCH_RESOURCE,
    // Work on a resource until its top block can be picked up.
    TASK_TYPE_GATHER_BLOCK,
    // Choose a spot at home and place the held block there.
    TASK_TYPE_STASH_BLOCK,
    // Look ahead and walk somewhere in view, staying near a place.
    TASK_TYPE_WANDER,
    // Stand still: there is nowhere to go and nothing to pick up. Lasts as long as its
    // counter, or until interrupted when that starts at zero.
    TASK_TYPE_IDLE,
    // Consume rations at the storage block.
    TASK_TYPE_CONSUME,
    // Take the top block of a stash pile, to offer to the trader.
    TASK_TYPE_TAKE_BLOCK,
    // Stand in the trader's line and, at the front, hand over any held block and buy
    // provisions. Its x is the agent's ticket, which sets its place in line.
    TASK_TYPE_OFFER,
    // Put the provisions an agent carries into the storage block.
    TASK_TYPE_STORE_PROVISIONS,
    // Work the server block an agent holds into the nation's new plating station.
    TASK_TYPE_RAISE_STATION,
    // Recover metal plating at the plating station from the server block an agent holds.
    TASK_TYPE_RECOVER_PLATING,
    // Form the parts of one vertical slice at the plating station from the nation's metal
    // plating. Its x is the slice.
    TASK_TYPE_FORM_SLICE,
    // Build one vertical slice with the parts an agent carries, from the bottom up. Its x
    // is the slice, its y how long it has waited for its first cell, and its counter how
    // many cells of the slice are done.
    TASK_TYPE_BUILD_SLICE,
    // Go after the actor's enemy, actor.target_id, and stand and fight it once near
    // enough. Its counter is how long until the route after the enemy is asked for
    // again.
    TASK_TYPE_ENGAGE,
    // Take what the agent would from a body beside it. Its x is the body's actor_id.
    TASK_TYPE_LOOT,
    // Run from the raiders to the roof, to a cell at the rim of the elevator.
    TASK_TYPE_FLEE,
    // Leave the tower: a raider walks to a breach of its floor, its x, and waits
    // there for a ship to take it away.
    TASK_TYPE_DEPART,
    // Number of task types.
    TASK_TYPE_COUNT
} TaskType;

// One thing an agent is doing or means to do. An agent keeps up to TASK_CAPACITY of them in order,
// in Agent.task: the first is the one it is doing, the rest are what it means to do afterwards.
// When the list is empty, the agent decides for itself on more.
typedef struct Task
{
    // TaskType of the task.
    u8 type;

    // How far along the task is; 0 means it has not started.
    u8 phase;

    // Column the task is about along X, when it has one.
    s32 x;

    // Column the task is about along Y, when it has one.
    s32 y;

    // Floor the task is about, when it has one.
    s32 floor_number;

    // Work done or simulation steps left on the task.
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

// What a task reports after a step of work.
typedef enum TaskStatus
{
    // Still going.
    TASK_STATUS_RUNNING,
    // Finished; the next task takes over.
    TASK_STATUS_DONE,
    // Cannot go on; the agent's whole list is abandoned.
    TASK_STATUS_FAILED
} TaskStatus;

// One simulation step of work on an agent's current task.
typedef TaskStatus (*TaskUpdateFunction)(struct World *world,
                                         struct Population *population,
                                         struct Agent *agent);

// Row type of TASK_TABLE.
typedef struct TaskRecord
{
    // Name of the task.
    const char *name;
    // One step of work on the task.
    TaskUpdateFunction update;
    // Whether an interruption lets this task, and those before it, finish.
    int finishes_when_interrupted;
} TaskRecord;

extern const TaskRecord TASK_TABLE[TASK_TYPE_COUNT];

void task_update(struct World *world,
                 struct Population *population);

void task_interrupt(struct World *world,
                    struct Population *population,
                    struct Agent *agent);

#endif
