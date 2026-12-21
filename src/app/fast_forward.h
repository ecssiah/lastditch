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

// How fast a run goes.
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

// Size of the text shown during a run.
// Lines of the status: the day now, then the target, the speed and how much is done.
#define FAST_FORWARD_STATUS_LINE_COUNT 4
// Longest line of the status, with terminator.
#define FAST_FORWARD_STATUS_LINE_CAPACITY (CALENDAR_TEXT_CAPACITY + 16)

// The parts of the target time the player sets.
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

// The target the player has set and, while a run is under way, how it is going.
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

void fast_forward_init(FastForward *fast_forward,
                       const Clock *clock);

void fast_forward_adjust_target(FastForward *fast_forward,
                                FastForwardField field,
                                s32 change);

int fast_forward_start(FastForward *fast_forward,
                       const Clock *clock);

s32 fast_forward_run(FastForward *fast_forward,
                     Action *action,
                     World *world,
                     Population *population,
                     f64 frame_time,
                     f64 budget);

void fast_forward_stop(FastForward *fast_forward);

f32 fast_forward_get_progress(const FastForward *fast_forward,
                              const Clock *clock);

void fast_forward_format_status(const FastForward *fast_forward,
                                const Clock *clock,
                                char line[FAST_FORWARD_STATUS_LINE_COUNT]
                                         [FAST_FORWARD_STATUS_LINE_CAPACITY]);

#endif
