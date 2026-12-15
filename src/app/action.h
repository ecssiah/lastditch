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

// ----------------------------------------------------------------------------
// Type:    WorkFunction
// Purpose: Signature of a simulation system that can be scheduled. A system
//          is a transform over tables: it receives the world and population
//          databases and updates rows in place.
// ----------------------------------------------------------------------------
typedef void (*WorkFunction)(struct World *world,
                             struct Population *population);

// ----------------------------------------------------------------------------
// Record:  WorkRecord
// Purpose: Row type of WORK_TABLE. The work runs on every simulation step
//          for which (step + phase) is a multiple of frequency.
// ----------------------------------------------------------------------------
typedef struct WorkRecord
{
    // Run once every this many simulation steps; at least 1.
    s32 frequency;
    // Offset added to the step number before testing the frequency.
    s32 phase;
    // System to run.
    WorkFunction work_function;
} WorkRecord;

// ----------------------------------------------------------------------------
// Constants: work schedule size
// Purpose:   Row count of WORK_TABLE.
// ----------------------------------------------------------------------------
// Rows of WORK_TABLE.
#define WORK_COUNT 15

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
// Purpose:  Judge system. Lets every judge look over its nation.
// Params:   world      - the world the agents act in
//           population - population database
// Returns:  nothing
// Reads:    see judge_update
// Writes:   see judge_update
// ----------------------------------------------------------------------------
void work_judges(World *world,
                 Population *population);

// ----------------------------------------------------------------------------
// Function: work_life
// Purpose:  Life system: runs the actors' lives over the LIFE_STEPS of world time
//           since the last look: children growing up, births and old age.
// Params:   world      - the world, for its clock
//           population - population database
// Returns:  nothing
// Reads:    world.clock; see life_update
// Writes:   see life_update
// ----------------------------------------------------------------------------
void work_life(World *world,
               Population *population);

// ----------------------------------------------------------------------------
// Function: work_remember
// Purpose:  Remembering system, first in every step. Keeps where every actor, ship and
//           hoverbike is and how each is turned, as the step begins, so that the
//           renderer can draw each between where it was and where the step leaves it.
//           Nothing in the simulation reads what it keeps.
// Params:   world      - not used
//           population - population database
// Returns:  nothing
// Reads:    actor.position, actor.movement_yaw, ship.position,
//           population.hoverbike position, yaw and rider_position
// Writes:   actor.previous_position, actor.previous_yaw, ship.previous_position,
//           population.hoverbike previous_position, previous_yaw and
//           previous_rider_position
// ----------------------------------------------------------------------------
void work_remember(World *world,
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
// Function: work_raiders
// Purpose:  Raider system. Places the tower's first raiders, and sends and flies
//           the hoverbikes that bring more.
// Params:   world      - world database, for its floors and breaches
//           population - population database
// Returns:  nothing
// Reads:    see raider_update
// Writes:   see raider_update
// ----------------------------------------------------------------------------
void work_raiders(World *world,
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
// Function: work_raider_stays
// Purpose:  Raider stay system, a decision made every DECISION_STEPS: counts down the
//           raiders' stays and sends away a floor's surplus.
// Params:   world      - not used
//           population - population database
// Returns:  nothing
// Reads:    see raider_update_stays
// Writes:   see raider_update_stays
// ----------------------------------------------------------------------------
void work_raider_stays(World *world,
                       Population *population);

// ----------------------------------------------------------------------------
// Function: work_orient
// Purpose:  Orientation system. Turns every actor's heading smoothly towards its
//           target, by exponential smoothing, putting it on the target once within a
//           hundredth of a degree; an actor already facing its target is left alone.
//           The heading is all the simulation and the renderer turn an actor by.
// Params:   world      - world database; not used by this system
//           population - population database
// Returns:  nothing
// Reads:    actor.turn_speed, actor.rotation_target, actor.movement_yaw
// Writes:   actor.movement_yaw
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
