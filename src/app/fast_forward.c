// ============================================================================
// File:    src/app/fast_forward.c
// Layer:   app
// Purpose: Implementation of fast forwarding declared in app/fast_forward.h.
// ============================================================================

#include "app/fast_forward.h"

#include <assert.h>

#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>

// Wraps a value into a range starting at 0.
static s32
fast_forward_wrap(const s32 value,
                  const s32 count)
{
    return ((value % count) + count) % count;
}

// Moves the day of the target to the last day of its month, if it lies past it, and finds the day
// of the week it falls on.
static void
fast_forward_fit_day(FastForward *fast_forward)
{
    CalendarDate *target = &fast_forward->target;
    const s32 day_count = calendar_get_month_days(target->year, target->month);

    if (target->day >= day_count)
    {
        target->day = day_count - 1;
    }

    target->week_day = (
        target->month == CALENDAR_NEW_YEAR_MONTH
            ? -1
            : target->day % CALENDAR_DAYS_PER_WEEK
    );
}

// Sets no run under way, with the target one day ahead of the clock, on the hour.
void
fast_forward_init(FastForward *fast_forward,
                  const Clock *clock)
{
    const CalendarDate now = clock_get_date(clock);

    fast_forward->is_running = false;
    fast_forward->start_step = 0;
    fast_forward->target_step = 0;
    fast_forward->pace = 0.0;
    fast_forward->steps_owed = 0.0;
    fast_forward->rate = 0.0;

    fast_forward->target = calendar_from_seconds(
        calendar_to_seconds(now) + (u64)CALENDAR_SECONDS_PER_DAY -
        (u64)(now.minute * CALENDAR_SECONDS_PER_MINUTE + now.second)
    );
}

// Moves one field of the target up or down by one. The hour, day and month wrap around within the
// day, month and year; the year goes no lower than the first. A day past the end of a shorter month
// moves to its last day.
void
fast_forward_adjust_target(FastForward *fast_forward,
                           const FastForwardField field,
                           const s32 change)
{
    CalendarDate *target = &fast_forward->target;

    switch (field)
    {
        case FAST_FORWARD_FIELD_YEAR:
            target->year = (
                target->year + change < CALENDAR_FIRST_YEAR
                    ? CALENDAR_FIRST_YEAR
                    : target->year + change
            );
            break;

        case FAST_FORWARD_FIELD_MONTH:
            target->month = fast_forward_wrap(target->month + change, CALENDAR_MONTH_COUNT);
            break;

        case FAST_FORWARD_FIELD_DAY:
            target->day = fast_forward_wrap(
                target->day + change,
                calendar_get_month_days(target->year, target->month)
            );
            break;

        case FAST_FORWARD_FIELD_HOUR:
            target->hour = fast_forward_wrap(target->hour + change, CALENDAR_HOURS_PER_DAY);
            break;

        default:
            break;
    }

    fast_forward_fit_day(fast_forward);
}

// Begins a run to the target, if it lies ahead of the clock. Returns false, beginning nothing, when
// the target is not ahead of the clock.
int
fast_forward_start(FastForward *fast_forward,
                   const Clock *clock)
{
    const u64 target_step = clock_get_step_at(calendar_to_seconds(fast_forward->target));

    if (target_step <= clock->step)
    {
        return false;
    }

    fast_forward->is_running = true;
    fast_forward->start_step = clock->step;
    fast_forward->target_step = target_step;
    fast_forward->pace = (f64)(target_step - clock->step) / FAST_FORWARD_SHORTEST_SECONDS;
    fast_forward->steps_owed = 0.0;
    fast_forward->rate = 0.0;

    return true;
}

// Takes the simulation steps of one frame of a run: as many as the pace allows for the frame's
// length and as fit in the budget, and never past the target. The run ends when the clock reaches
// the target.
s32
fast_forward_run(FastForward *fast_forward,
                 Action *action,
                 World *world,
                 Population *population,
                 const f64 frame_time,
                 const f64 budget)
{
    assert(fast_forward->is_running);

    const u64 frequency = SDL_GetPerformanceFrequency();
    const u64 started = SDL_GetPerformanceCounter();
    const u64 budget_ticks = (u64)(budget * (f64)frequency);
    s32 step_count = 0;

    fast_forward->steps_owed += fast_forward->pace * frame_time;

    while (world->clock.step < fast_forward->target_step &&
           fast_forward->steps_owed >= 1.0 &&
           SDL_GetPerformanceCounter() - started < budget_ticks)
    {
        action_update(action, world, population);

        fast_forward->steps_owed -= 1.0;
        ++step_count;
    }

    // Whatever the pace allowed that the budget left untaken is not carried over,
    // or a run held back by a slow machine would race once it could.
    if (fast_forward->steps_owed > 1.0)
    {
        fast_forward->steps_owed = 1.0;
    }

    const f64 elapsed = (f64)(SDL_GetPerformanceCounter() - started) / (f64)frequency;

    if (step_count > 0 && frame_time > 0.0)
    {
        // The speed is steps over the whole frame, drawing included, as the player
        // sees it go.
        const f64 measured = (f64)step_count / (frame_time > elapsed ? frame_time : elapsed);

        fast_forward->rate = fast_forward->rate == 0.0
            ? measured
            : fast_forward->rate + (measured - fast_forward->rate) * FAST_FORWARD_RATE_SMOOTHING;
    }

    if (world->clock.step >= fast_forward->target_step)
    {
        fast_forward->is_running = false;
    }

    return step_count;
}

// Ends a run where it is.
void
fast_forward_stop(FastForward *fast_forward)
{
    fast_forward->is_running = false;
}

// Tells how much of a run is done, from 0.0 at its start to 1.0 at its target.
f32
fast_forward_get_progress(const FastForward *fast_forward,
                          const Clock *clock)
{
    if (fast_forward->target_step <= fast_forward->start_step)
    {
        return 1.0f;
    }

    const f64 done = (
        (f64)(clock->step - fast_forward->start_step) /
        (f64)(fast_forward->target_step - fast_forward->start_step)
    );

    return done > 1.0 ? 1.0f : (f32)done;
}

// Writes the lines of the screen shown during a run: the day now, its day, month and year only, on
// its own; then the target, its time, day, month and year; the speed, as a multiple of real time;
// and the share of the run complete, rounded down. The time of day now is not shown: it changes too
// fast to read.
void
fast_forward_format_status(
    const FastForward *fast_forward,
    const Clock *clock,
    char line[FAST_FORWARD_STATUS_LINE_COUNT][FAST_FORWARD_STATUS_LINE_CAPACITY]
)
{
    char day[CALENDAR_TEXT_CAPACITY];
    const CalendarDate target = fast_forward->target;
    const f32 done = fast_forward_get_progress(fast_forward, clock);

    calendar_format_day(clock_get_date(clock), line[0], FAST_FORWARD_STATUS_LINE_CAPACITY);

    calendar_format_day(target, day, sizeof(day));
    SDL_snprintf(
        line[1],
        FAST_FORWARD_STATUS_LINE_CAPACITY,
        "Target:  %02d:%02d, %s",
        (int)target.hour,
        (int)target.minute,
        day
    );

    if (fast_forward->rate > 0.0)
    {
        SDL_snprintf(
            line[2],
            FAST_FORWARD_STATUS_LINE_CAPACITY,
            "Speed:   %.0fx real time",
            fast_forward->rate / FRAMES_PER_SECOND
        );
    }
    else
    {
        SDL_strlcpy(line[2], "Speed:   measuring", FAST_FORWARD_STATUS_LINE_CAPACITY);
    }

    // Rounded down, so that it reads 100% only when the run is done.
    SDL_snprintf(line[3], FAST_FORWARD_STATUS_LINE_CAPACITY, "%d%% complete", (int)(done * 100.0f));
}
