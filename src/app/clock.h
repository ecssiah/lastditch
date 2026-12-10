// ============================================================================
// File:    src/app/clock.h
// Layer:   app
// Purpose: The world clock: the time of the world, as simulation steps since
//          the game began and as the calendar's date and time of day, and the
//          daylight of every moment of a day. Days pass under unbroken cloud,
//          from an overcast morning through a pale midday to an overcast
//          evening and a night that is dim but never dark. The clock runs on
//          simulation steps, so it stops when the simulation does, and runs
//          ahead when it is fast forwarded.
// ============================================================================

#ifndef APP_CLOCK_H
#define APP_CLOCK_H

#include "app/calendar.h"
#include "core/color.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// State:   Clock
// Purpose: The time of the world.
// ----------------------------------------------------------------------------
typedef struct Clock
{
    // Simulation steps since the game began.
    u64 step;
} Clock;

// ----------------------------------------------------------------------------
// Record:  Daylight
// Purpose: The light of one moment of the day.
// ----------------------------------------------------------------------------
typedef struct Daylight
{
    // Light falling on the world: every surface's color is multiplied by it.
    Color light;
    // Color of the brightest clouds.
    Color cloud_bright;
    // Color of the darkest clouds.
    Color cloud_dark;
} Daylight;

// ----------------------------------------------------------------------------
// Function: clock_init
// Purpose:  Starts the clock at the beginning of the game.
// Params:   clock - clock to start
// Returns:  nothing
// Reads:    nothing
// Writes:   clock
// ----------------------------------------------------------------------------
void clock_init(Clock *clock);

// ----------------------------------------------------------------------------
// Function: clock_advance
// Purpose:  Moves the clock on by one simulation step.
// Params:   clock - clock to advance
// Returns:  nothing
// Reads:    clock.step
// Writes:   clock.step
// ----------------------------------------------------------------------------
void clock_advance(Clock *clock);

// ----------------------------------------------------------------------------
// Function: clock_get_world_seconds
// Purpose:  Tells the time of the world.
// Params:   clock - clock to read
// Returns:  Seconds since the world began, by the calendar: at
//           CALENDAR_START_HOUR of the first day when the game begins, and a day
//           of CALENDAR_SECONDS_PER_DAY for every DAY_STEPS steps after.
// Reads:    clock.step
// Writes:   nothing
// ----------------------------------------------------------------------------
u64 clock_get_world_seconds(const Clock *clock);

// ----------------------------------------------------------------------------
// Function: clock_get_date
// Purpose:  Tells the date and time of day of the world.
// Params:   clock - clock to read
// Returns:  The date.
// Reads:    clock.step
// Writes:   nothing
// ----------------------------------------------------------------------------
CalendarDate clock_get_date(const Clock *clock);

// ----------------------------------------------------------------------------
// Function: clock_get_step_at
// Purpose:  Finds the simulation step at which the world reaches a time.
// Params:   seconds - seconds since the world began
// Returns:  The first step at which clock_get_world_seconds is at least seconds;
//           0 for a time before the game began.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
u64 clock_get_step_at(u64 seconds);

// ----------------------------------------------------------------------------
// Function: clock_move_to_day_share
// Purpose:  Moves the clock on to the next time the day reaches a share. The
//           clock only ever goes forward.
// Params:   clock - clock to move
//           share - how far through the day from midnight, from 0.0 up to 1.0
// Returns:  nothing
// Reads:    clock.step, DAY_STEPS, CALENDAR_START_HOUR
// Writes:   clock.step
// ----------------------------------------------------------------------------
void clock_move_to_day_share(Clock *clock,
                             f32 share);

// ----------------------------------------------------------------------------
// Function: clock_get_day_share
// Purpose:  Tells how far through its day the world is.
// Params:   clock - clock to read
// Returns:  From 0.0 at midnight up to, but not including, 1.0 at the next.
// Reads:    clock.step, DAY_STEPS, CALENDAR_START_HOUR
// Writes:   nothing
// ----------------------------------------------------------------------------
f32 clock_get_day_share(const Clock *clock);

// ----------------------------------------------------------------------------
// Function: clock_get_seconds
// Purpose:  Tells how long the game has run in simulated time.
// Params:   clock - clock to read
// Returns:  Seconds of simulation since the game began, as they pass when it
//           runs in real time.
// Reads:    clock.step
// Writes:   nothing
// ----------------------------------------------------------------------------
f64 clock_get_seconds(const Clock *clock);

// ----------------------------------------------------------------------------
// Function: clock_get_daylight
// Purpose:  Gives the daylight of a moment of the day, blending smoothly between
//           the moments of CLOCK_DAYLIGHT_TABLE.
// Params:   share - how far through the day, as clock_get_day_share gives it;
//                   wrapped into [0, 1)
// Returns:  The daylight.
// Reads:    CLOCK_DAYLIGHT_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
Daylight clock_get_daylight(f32 share);

#endif
