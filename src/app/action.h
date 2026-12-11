// ============================================================================
// File:    src/app/action.h
// Layer:   app
// Purpose: The fixed-step simulation driver. It owns the step counter and
//          runs the work schedule: a reference table that lists every
//          simulation system together with how often it runs.
// ============================================================================

#ifndef APP_ACTION_H
#define APP_ACTION_H

#include "app/data/constants.h"
#include "app/data/work.h"
#include "app/population.h"
#include "app/world.h"
#include "core/random.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: work schedule size
// Purpose:   Row count of WORK_TABLE.
// ----------------------------------------------------------------------------
// Rows of WORK_TABLE.
#define WORK_COUNT 12

// ----------------------------------------------------------------------------
// State:   Action
// Purpose: State of the simulation driver.
// ----------------------------------------------------------------------------
typedef struct Action
{
    // Random stream reserved for scheduled work, seeded with WORK_SEED.
    Random random;
    // Number of simulation steps started so far.
    u64 tick_count;
} Action;

// ----------------------------------------------------------------------------
// Reference: WORK_TABLE
// Purpose:   The work schedule. On every simulation step the rows that are
//            due run in table order, so the order of the rows is the order
//            of the systems within a step.
// Key:       row number
// Order:     execution order within a simulation step
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const WorkRecord WORK_TABLE[WORK_COUNT];

// ----------------------------------------------------------------------------
// Function: action_init
// Purpose:  Resets the simulation driver.
// Params:   action - driver state to initialise
// Returns:  nothing
// Reads:    nothing
// Writes:   action
// ----------------------------------------------------------------------------
void action_init(Action *action);

// ----------------------------------------------------------------------------
// Function: action_update
// Purpose:  Runs one simulation step: advances the step counter and calls
//           every work function that is due on the new step.
// Params:   action     - driver state
//           world      - world database passed to the work functions
//           population - population database passed to the work functions
// Returns:  nothing
// Reads:    WORK_TABLE
// Writes:   action.tick_count, and whatever the due work functions write
// ----------------------------------------------------------------------------
void action_update(Action *action,
                   World *world,
                   Population *population);

// ----------------------------------------------------------------------------
// Function: action_is_due
// Purpose:  Tests whether a row of the work schedule runs on the current
//           simulation step.
// Params:   action - driver state
//           work   - row of the work schedule
// Returns:  true when (tick_count + phase) is a multiple of frequency.
// Reads:    action.tick_count, work
// Writes:   nothing
// ----------------------------------------------------------------------------
int action_is_due(const Action *action,
                  const WorkRecord *work);

// ----------------------------------------------------------------------------
// Function: work_judges
// Purpose:  Judge system. Lets every judge the player does not embody decide.
// Params:   world      - the world the agents act in
//           population - population database
// Returns:  nothing
// Reads:    see judge_update
// Writes:   see judge_update
// ----------------------------------------------------------------------------
void work_judges(World *world,
                 Population *population);

// ----------------------------------------------------------------------------
// Function: work_messages
// Purpose:  Message system. Ages the player's messages.
// Params:   world      - not used
//           population - population database
// Returns:  nothing
// Reads:    population.message
// Writes:   population.message
// ----------------------------------------------------------------------------
void work_messages(World *world,
                   Population *population);

// ----------------------------------------------------------------------------
// Function: work_clock
// Purpose:  Clock system. Moves the time of day on by one step.
// Params:   world      - world database
//           population - not used
// Returns:  nothing
// Reads:    world.clock
// Writes:   world.clock
// ----------------------------------------------------------------------------
void work_clock(World *world,
                Population *population);

// ----------------------------------------------------------------------------
// Function: work_ships
// Purpose:  Ship system. Advances every trading ship and trader.
// Params:   world      - not used
//           population - population database
// Returns:  nothing
// Reads:    see trade_update_ships
// Writes:   see trade_update_ships
// ----------------------------------------------------------------------------
void work_ships(World *world,
                Population *population);

// ----------------------------------------------------------------------------
// Function: work_scavengers
// Purpose:  Scavenger system. Places the tower's first scavengers, and sends and flies
//           the drop ships that bring more.
// Params:   world      - world database, for its floors and breaches
//           population - population database
// Returns:  nothing
// Reads:    see scavenger_update
// Writes:   see scavenger_update
// ----------------------------------------------------------------------------
void work_scavengers(World *world,
                     Population *population);

// ----------------------------------------------------------------------------
// Function: work_needs
// Purpose:  Need system. Advances every agent's food, water and rest.
// Params:   world      - not used
//           population - population database
// Returns:  nothing
// Reads:    see need_update
// Writes:   see need_update
// ----------------------------------------------------------------------------
void work_needs(World *world,
                Population *population);

// ----------------------------------------------------------------------------
// Function: work_tasks
// Purpose:  Task system. Advances every agent's list of tasks.
// Params:   world      - world database; tasks can change its blocks
//           population - population database
// Returns:  nothing
// Reads:    see task_update
// Writes:   see task_update
// ----------------------------------------------------------------------------
void work_tasks(World *world,
                Population *population);

// ----------------------------------------------------------------------------
// Function: work_navigate
// Purpose:  Navigation search system. Runs waiting path searches within the
//           budget of one simulation step.
// Params:   world      - world database to search
//           population - population database
// Returns:  nothing
// Reads:    see navigation_update
// Writes:   see navigation_update
// ----------------------------------------------------------------------------
void work_navigate(World *world,
                   Population *population);

// ----------------------------------------------------------------------------
// Function: work_follow
// Purpose:  Route following system. Steers every actor along its route.
// Params:   world      - world database to walk through
//           population - population database
// Returns:  nothing
// Reads:    see navigation_follow
// Writes:   see navigation_follow
// ----------------------------------------------------------------------------
void work_follow(World *world,
                 Population *population);

// ----------------------------------------------------------------------------
// Function: work_orient
// Purpose:  Orientation system. Turns every actor smoothly towards its
//           rotation target: the heading by exponential smoothing and the
//           full orientation by spherical interpolation.
// Params:   world      - world database; not used by this system
//           population - population database
// Returns:  nothing
// Reads:    actor.turn_speed, actor.rotation_target, actor.movement_yaw,
//           actor.orientation
// Writes:   actor.movement_yaw, actor.orientation
// ----------------------------------------------------------------------------
void work_orient(World *world,
                 Population *population);

// ----------------------------------------------------------------------------
// Function: work_move
// Purpose:  Movement system. Advances every actor by one physics step,
//           except those another system is moving.
// Params:   world      - world database to collide against
//           population - population database
// Returns:  nothing
// Reads:    world.cell.block_type; actor.velocity, actor.position,
//           actor.collider_radius, actor.collision_enabled, actor.is_kinematic
// Writes:   actor.velocity, actor.position, actor.is_grounded
// ----------------------------------------------------------------------------
void work_move(World *world,
               Population *population);

// ----------------------------------------------------------------------------
// Function: work_combat
// Purpose:  Combat system. Fighters look out for their enemies and fire, and
//           projectiles fly and strike, once every actor has moved.
// Params:   world      - world database to look and shoot through
//           population - population database
// Returns:  nothing
// Reads:    see combat_update
// Writes:   see combat_update
// ----------------------------------------------------------------------------
void work_combat(World *world,
                 Population *population);

#endif
