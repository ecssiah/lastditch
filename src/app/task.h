// ============================================================================
// File:    src/app/task.h
// Layer:   app
// Purpose: The task system. Every agent works through its list of tasks. When
//          the list runs out, its nation's rule plans more. When a new rule is
//          given, each task on the list decides whether it finishes or is
//          dropped, and the new rule's tasks follow once the list is empty.
// ============================================================================

#ifndef APP_TASK_H
#define APP_TASK_H

#include "app/data/task.h"

#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Enum:    TaskStatus
// Purpose: What a task reports after a step of work.
// ----------------------------------------------------------------------------
typedef enum TaskStatus
{
    TASK_STATUS_RUNNING,            // Still going.
    TASK_STATUS_DONE,               // Finished; the next task takes over.
    TASK_STATUS_FAILED              // Cannot go on; the agent's whole list is abandoned.
} TaskStatus;

// ----------------------------------------------------------------------------
// Type:    TaskUpdateFunction
// Purpose: One simulation step of work on an agent's current task.
// ----------------------------------------------------------------------------
typedef TaskStatus (*TaskUpdateFunction)(struct World *world,
                                         struct Population *population,
                                         s32 row,
                                         s32 actor_row);

// ----------------------------------------------------------------------------
// Record:  TaskRecord
// Purpose: Row type of TASK_TABLE.
// ----------------------------------------------------------------------------
typedef struct TaskRecord
{
    const char *name;               // Name of the task.
    TaskUpdateFunction update;      // One step of work on the task.
    int finishes_when_interrupted;  // Whether a new rule lets this task, and those before it, finish.
} TaskRecord;

// ----------------------------------------------------------------------------
// Reference: TASK_TABLE
// Purpose:   What each kind of task does, and what happens to it when a new
//            rule is given. Adding a kind of task is adding a row.
// Key:       TaskType
// Order:     rows in TaskType order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const TaskRecord TASK_TABLE[TASK_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Function: task_update
// Purpose:  Advances every agent by one simulation step: asks the rule for tasks
//           if it has none, then works on the current one.
// Params:   world      - the world to act in
//           population - population database
// Returns:  nothing
// Reads:    population.tasks, population.nation_rule, TASK_TABLE, RULE_TABLE
// Writes:   population.tasks, and whatever the tasks and plans write
// ----------------------------------------------------------------------------
void task_update(struct World *world,
                 struct Population *population);

// ----------------------------------------------------------------------------
// Function: task_interrupt
// Purpose:  Tells an agent a new rule has been given. If any task on its list
//           finishes when interrupted, that task and those before it stay and
//           the rest are dropped; otherwise the whole list is dropped. An agent
//           left with nothing takes up the new rule's tasks at once.
// Params:   world      - the world to act in
//           population - population database
//           row        - row of the agent in the task table
// Returns:  nothing
// Reads:    TASK_TABLE, population.nation_rule
// Writes:   population.tasks, and whatever the new rule's plan and its first
//           task write
// ----------------------------------------------------------------------------
void task_interrupt(struct World *world,
                    struct Population *population,
                    s32 row);

#endif
