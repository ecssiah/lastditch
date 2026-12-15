// ============================================================================
// File:    src/app/task.h
// Layer:   app
// Purpose: The task system and the task table, the ordered list of things each agent
//          is doing and means to do next. Every agent works through its list. When
//          the list runs out, the agent decides for itself what to do next
//          (app/survival.h). When an agent is interrupted, each task on the list
//          decides whether it finishes or is dropped, and the agent decides again
//          once the list is empty.
// ============================================================================

#ifndef APP_TASK_H
#define APP_TASK_H

#include "core/table.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: task limits
// Purpose:   How long an agent's list of tasks can be. Plans are short, so a
//            list that outgrows this is a programming error.
// ----------------------------------------------------------------------------
// Tasks one agent can have at once.
#define TASK_CAPACITY 8

// ----------------------------------------------------------------------------
// Enum:    TaskType
// Purpose: Domain of TaskTable.type and key of TASK_TABLE: what a task is.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Table:    TaskTable
// Purpose:  The tasks of each agent, in order. The first is the one it is doing;
//           the rest are what it means to do afterwards. An agent with no tasks
//           decides for itself on more.
// Key:      actor_id
// Order:    clustered on actor_id, ascending; rows are only ever appended
// Lifetime: filled by population_init; updated by the task system; room set up
//           by task_table_init from the population's arena, which releases it
// Notes:    Every per-task column holds TASK_CAPACITY entries per row, starting
//           at row * TASK_CAPACITY; entry 0 is the current task. An agent has a
//           row here exactly when it steers itself, so judges have none.
// ----------------------------------------------------------------------------
typedef struct TaskTable
{
    // Number of rows stored.
    s32 row_count;

    // Number of rows the columns can hold.
    s32 row_capacity;

    // [PK] [FK -> ActorTable.actor_id] Agent the tasks belong to.
    s32 *actor_id;

    // Number of tasks the agent has.
    s32 *task_count;

    // TaskType of each task.
    u8 *type;

    // How far along each task is; 0 means it has not started.
    u8 *phase;

    // Column each task is about along X, when it has one.
    s32 *x;

    // Column each task is about along Y, when it has one.
    s32 *y;

    // Floor each task is about, when it has one.
    s32 *floor_number;

    // Work done or simulation steps left on each task.
    s32 *counter;
} TaskTable;

// ----------------------------------------------------------------------------
// Function: task_table_insert
// Purpose:  Appends an agent with no tasks.
// Params:   table    - table to insert into
//           actor_id - key of the agent; must be greater than every key in the
//                      table
// Returns:  The row at which the entry was stored.
// Reads:    arguments only
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
s32 task_table_insert(TaskTable *table,
                      s32 actor_id);

// ----------------------------------------------------------------------------
// Function: task_table_find_row
// Purpose:  Looks up an agent's tasks.
// Params:   table    - table to search
//           actor_id - key to look up
// Returns:  The row, or TABLE_ROW_NONE.
// Reads:    table.actor_id
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 task_table_find_row(const TaskTable *table,
                        s32 actor_id);

// ----------------------------------------------------------------------------
// Function: task_table_append
// Purpose:  Adds a task to the end of an agent's list.
// Params:   table        - table to edit
//           row          - row of the agent
//           type         - type of the task
//           x            - column of the task along X
//           y            - column of the task along Y
//           floor_number - floor of the task
//           counter      - starting value of the task's counter
// Returns:  nothing
// Reads:    table.task_count
// Writes:   the agent's task columns, table.task_count
// ----------------------------------------------------------------------------
void task_table_append(TaskTable *table,
                       s32 row,
                       TaskType type,
                       s32 x,
                       s32 y,
                       s32 floor_number,
                       s32 counter);

// ----------------------------------------------------------------------------
// Function: task_table_push_front
// Purpose:  Puts a task in front of an agent's list: it becomes the current
//           task, and the one that was current resumes when it is done.
// Params:   table        - table to edit
//           row          - row of the agent
//           type         - type of the task
//           x            - column of the task along X
//           y            - column of the task along Y
//           floor_number - floor of the task
//           counter      - starting value of the task's counter
// Returns:  nothing
// Reads:    the agent's task columns
// Writes:   the agent's task columns, table.task_count
// ----------------------------------------------------------------------------
void task_table_push_front(TaskTable *table,
                           s32 row,
                           TaskType type,
                           s32 x,
                           s32 y,
                           s32 floor_number,
                           s32 counter);

// ----------------------------------------------------------------------------
// Function: task_table_pop_front
// Purpose:  Removes an agent's current task; the next one becomes current.
// Params:   table - table to edit
//           row   - row of the agent; must have a task
// Returns:  nothing
// Reads:    the agent's task columns
// Writes:   the agent's task columns, table.task_count
// ----------------------------------------------------------------------------
void task_table_pop_front(TaskTable *table,
                          s32 row);

// ----------------------------------------------------------------------------
// Function: task_table_init
// Purpose:  Sets up an empty task table with room for a number of rows, its columns
//           taken from an arena. The table is released with the arena.
// Params:   table    - table to set up
//           arena    - arena of the table's database
//           capacity - most rows the table will ever hold
// Returns:  nothing
// Reads:    nothing
// Writes:   table: every column, row_capacity; arena.used
// ----------------------------------------------------------------------------
void task_table_init(TaskTable *table,
                     MemoryArena *arena,
                     s32 capacity);

// ----------------------------------------------------------------------------
// Function: task_table_delete_row
// Purpose:  Removes one row, the agent's tasks, keeping the order of the rest.
// Params:   table - table to edit
//           row   - row to remove, 0 <= row < row_count
// Returns:  nothing
// Reads:    table.row_count
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
void task_table_delete_row(TaskTable *table,
                           s32 row);

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Enum:    TaskStatus
// Purpose: What a task reports after a step of work.
// ----------------------------------------------------------------------------
typedef enum TaskStatus
{
    // Still going.
    TASK_STATUS_RUNNING,
    // Finished; the next task takes over.
    TASK_STATUS_DONE,
    // Cannot go on; the agent's whole list is abandoned.
    TASK_STATUS_FAILED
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
    // Name of the task.
    const char *name;
    // One step of work on the task.
    TaskUpdateFunction update;
    // Whether an interruption lets this task, and those before it, finish.
    int finishes_when_interrupted;
} TaskRecord;

// ----------------------------------------------------------------------------
// Reference: TASK_TABLE
// Purpose:   What each kind of task does, and what happens to it when the agent
//            is interrupted. Adding a kind of task is adding a row.
// Key:       TaskType
// Order:     rows in TaskType order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const TaskRecord TASK_TABLE[TASK_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Function: task_update
// Purpose:  Advances every agent by one simulation step: has it decide on more
//           tasks if it has none, then works on the current one.
// Params:   world      - the world to act in
//           population - population database
// Returns:  nothing
// Reads:    population.tasks, TASK_TABLE; see survival_plan
// Writes:   population.tasks, and whatever the tasks and plans write
// ----------------------------------------------------------------------------
void task_update(struct World *world,
                 struct Population *population);

// ----------------------------------------------------------------------------
// Function: task_interrupt
// Purpose:  Interrupts an agent, as when its calling changes. If any task on its
//           list finishes when interrupted, that task and those before it stay and
//           the rest are dropped; otherwise the whole list is dropped. An agent
//           left with nothing decides again at once.
// Params:   world      - the world to act in
//           population - population database
//           row        - row of the agent in the task table
// Returns:  nothing
// Reads:    TASK_TABLE
// Writes:   population.tasks, and whatever its new plan and its first task write
// ----------------------------------------------------------------------------
void task_interrupt(struct World *world,
                    struct Population *population,
                    s32 row);

#endif
