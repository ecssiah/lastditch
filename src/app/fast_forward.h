// ============================================================================
// File:    src/app/fast_forward.h
// Layer:   app
// Purpose: Fast forwarding: running the simulation ahead to a time the player
//          picks, without drawing the world, so that the course of an
//          experiment can be seen without playing through it. The run takes as
//          many steps each frame as fit in a share of the frame, and stretches
//          a short jump so that it can still be followed. The player can stop
//          it at any moment.
// ============================================================================

#ifndef APP_FAST_FORWARD_H
#define APP_FAST_FORWARD_H

#include "app/action.h"
#include "app/calendar.h"
#include "app/clock.h"
#include "app/population.h"
#include "app/world.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: fast forward pacing
// Purpose:   How fast a run goes.
// ----------------------------------------------------------------------------
// Real seconds of each frame a run may spend on simulation steps. A frame of a run
// is mostly steps: its progress is drawn, and the key that stops it read, five times
// a second, which is often enough to follow and to stop it, so that little of the
// run's time goes to drawing and to waiting for the display.
#define FAST_FORWARD_FRAME_BUDGET 0.2
// Real seconds the shortest run takes, so that its progress can be read; a long one
// goes as fast as the frame budget lets it.
#define FAST_FORWARD_SHORTEST_SECONDS 2.0
// Share of a new measurement in the smoothed speed of a run.
#define FAST_FORWARD_RATE_SMOOTHING 0.1

// ----------------------------------------------------------------------------
// Constants: fast forward status
// Purpose:   Size of the text shown during a run.
// ----------------------------------------------------------------------------
// Lines of the status: the day now, then the target, the speed and how much is done.
#define FAST_FORWARD_STATUS_LINE_COUNT 4
// Longest line of the status, with terminator.
#define FAST_FORWARD_STATUS_LINE_CAPACITY (CALENDAR_TEXT_CAPACITY + 16)

// ----------------------------------------------------------------------------
// Enum:    FastForwardField
// Purpose: The parts of the target time the player sets.
// ----------------------------------------------------------------------------
typedef enum FastForwardField
{
    // The year.
    FAST_FORWARD_FIELD_YEAR,
    // The month of the year.
    FAST_FORWARD_FIELD_MONTH,
    // The day of the month.
    FAST_FORWARD_FIELD_DAY,
    // The hour of the day.
    FAST_FORWARD_FIELD_HOUR,
    // Number of fields.
    FAST_FORWARD_FIELD_COUNT
} FastForwardField;

// ----------------------------------------------------------------------------
// State:   FastForward
// Purpose: The target the player has set and, while a run is under way, how it
//          is going.
// ----------------------------------------------------------------------------
typedef struct FastForward
{
    // Time to run to, on the hour: its minute and second are 0.
    CalendarDate target;

    // Non-zero while a run is under way and the world is not drawn.
    int is_running;

    // Step of the clock at which the run began.
    u64 start_step;

    // Step of the clock at which the run ends.
    u64 target_step;

    // Steps a real second the run is held to, so that a short jump takes
    // FAST_FORWARD_SHORTEST_SECONDS.
    f64 pace;

    // Steps the pace allows that have not been taken yet.
    f64 steps_owed;

    // Steps a real second the run has managed, smoothed; 0 before it is measured.
    f64 rate;
} FastForward;

// ----------------------------------------------------------------------------
// Function: fast_forward_init
// Purpose:  Sets no run under way, with the target one day ahead of the clock, on
//           the hour.
// Params:   fast_forward - state to initialise
//           clock        - the world's clock
// Returns:  nothing
// Reads:    clock
// Writes:   fast_forward
// ----------------------------------------------------------------------------
void fast_forward_init(FastForward *fast_forward,
                       const Clock *clock);

// ----------------------------------------------------------------------------
// Function: fast_forward_adjust_target
// Purpose:  Moves one field of the target up or down by one. The hour, day and
//           month wrap around within the day, month and year; the year goes no
//           lower than the first. A day past the end of a shorter month moves to
//           its last day.
// Params:   fast_forward - state to change
//           field        - field to move
//           change       - 1 or -1
// Returns:  nothing
// Reads:    fast_forward.target
// Writes:   fast_forward.target
// ----------------------------------------------------------------------------
void fast_forward_adjust_target(FastForward *fast_forward,
                                FastForwardField field,
                                s32 change);

// ----------------------------------------------------------------------------
// Function: fast_forward_start
// Purpose:  Begins a run to the target, if it lies ahead of the clock.
// Params:   fast_forward - state to change
//           clock        - the world's clock
// Returns:  False, beginning nothing, when the target is not ahead of the clock.
// Reads:    fast_forward.target, clock
// Writes:   fast_forward
// ----------------------------------------------------------------------------
int fast_forward_start(FastForward *fast_forward,
                       const Clock *clock);

// ----------------------------------------------------------------------------
// Function: fast_forward_run
// Purpose:  Takes the simulation steps of one frame of a run: as many as the pace
//           allows for the frame's length and as fit in the budget, and never past
//           the target. The run ends when the clock reaches the target.
// Params:   fast_forward - state of the run; must be running
//           action       - the simulation driver
//           world        - world database
//           population   - population database
//           frame_time   - real seconds since the last frame
//           budget       - real seconds the steps may take
// Returns:  The number of steps taken.
// Reads:    the simulation, through action_update
// Writes:   fast_forward; the simulation, through action_update
// ----------------------------------------------------------------------------
s32 fast_forward_run(FastForward *fast_forward,
                     Action *action,
                     World *world,
                     Population *population,
                     f64 frame_time,
                     f64 budget);

// ----------------------------------------------------------------------------
// Function: fast_forward_stop
// Purpose:  Ends a run where it is.
// Params:   fast_forward - state to change
// Returns:  nothing
// Reads:    nothing
// Writes:   fast_forward.is_running
// ----------------------------------------------------------------------------
void fast_forward_stop(FastForward *fast_forward);

// ----------------------------------------------------------------------------
// Function: fast_forward_get_progress
// Purpose:  Tells how much of a run is done.
// Params:   fast_forward - state of the run
//           clock        - the world's clock
// Returns:  From 0.0 at its start to 1.0 at its target.
// Reads:    fast_forward, clock.step
// Writes:   nothing
// ----------------------------------------------------------------------------
f32 fast_forward_get_progress(const FastForward *fast_forward,
                              const Clock *clock);

// ----------------------------------------------------------------------------
// Function: fast_forward_format_status
// Purpose:  Writes the lines of the screen shown during a run: the day now, its day,
//           month and year only, on its own; then the target, its time, day, month
//           and year; the speed, as a multiple of real time; and the share of the run
//           complete, rounded down. The time of day now is not shown: it changes too
//           fast to read.
// Params:   fast_forward - state of the run
//           clock        - the world's clock
//           line         - receives the lines
// Returns:  nothing
// Reads:    fast_forward, clock
// Writes:   line
// ----------------------------------------------------------------------------
void fast_forward_format_status(const FastForward *fast_forward,
                                const Clock *clock,
                                char line[FAST_FORWARD_STATUS_LINE_COUNT]
                                         [FAST_FORWARD_STATUS_LINE_CAPACITY]);

#endif
