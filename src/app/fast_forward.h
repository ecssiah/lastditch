#ifndef APP_FAST_FORWARD_H
#define APP_FAST_FORWARD_H

#include "app/action.h"
#include "app/calendar.h"
#include "app/clock.h"
#include "app/population.h"
#include "app/world.h"
#include "core/types.h"

#define FAST_FORWARD_FRAME_BUDGET 0.2
#define FAST_FORWARD_SHORTEST_SECONDS 2.0
#define FAST_FORWARD_RATE_SMOOTHING 0.1

#define FAST_FORWARD_STATUS_LINE_COUNT 4
#define FAST_FORWARD_STATUS_LINE_CAPACITY (CALENDAR_TEXT_CAPACITY + 16)

typedef enum FastForwardField
{
    FAST_FORWARD_FIELD_YEAR,
    FAST_FORWARD_FIELD_MONTH,
    FAST_FORWARD_FIELD_DAY,
    FAST_FORWARD_FIELD_HOUR,
    FAST_FORWARD_FIELD_COUNT
} FastForwardField;

typedef struct FastForward
{
    CalendarDate target;
    int is_running;
    u64 start_step;
    u64 target_step;
    f64 pace;
    f64 steps_owed;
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
