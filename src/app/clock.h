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

// The time of the world, counted in simulation steps.
typedef struct Clock
{
    // Simulation steps since the game began.
    u64 step;
} Clock;

// The light of one moment of the day.
typedef struct Daylight
{
    // Light falling on the world: every surface's color is multiplied by it.
    Color light;
    // Color of the brightest clouds.
    Color cloud_bright;
    // Color of the darkest clouds.
    Color cloud_dark;
} Daylight;

void clock_init(Clock *clock);

void clock_advance(Clock *clock);

u64 clock_get_world_seconds(const Clock *clock);

CalendarDate clock_get_date(const Clock *clock);

u64 clock_get_step_at(u64 seconds);

void clock_move_to_day_share(Clock *clock,
                             f32 share);

f32 clock_get_day_share(const Clock *clock);

f64 clock_get_seconds(const Clock *clock);

Daylight clock_get_daylight(f32 share);

#endif
