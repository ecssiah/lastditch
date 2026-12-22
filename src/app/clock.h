#ifndef APP_CLOCK_H
#define APP_CLOCK_H

#include "app/calendar.h"
#include "core/color.h"
#include "core/types.h"

typedef struct Clock
{
    u64 step;
} Clock;

typedef struct Daylight
{
    Color light;
    Color cloud_bright;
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
