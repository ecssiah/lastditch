// ============================================================================
// File:    src/app/fast_forward.c
// Layer:   app
// Purpose: Implementation of fast forwarding declared in app/fast_forward.h.
// ============================================================================

#include "app/fast_forward.h"

#include <assert.h>

#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>

// ----------------------------------------------------------------------------
// Function: fast_forward_wrap
// Purpose:  Wraps a value into a range starting at 0.
// Params:   value - the value
//           count - length of the range; positive
// Returns:  The value, from 0 up to count.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
fast_forward_wrap(const s32 value,
                  const s32 count)
{
    return ((value % count) + count) % count;
}

// ----------------------------------------------------------------------------
// Function: fast_forward_fit_day
// Purpose:  Moves the day of the target to the last day of its month, if it lies
//           past it, and finds the day of the week it falls on.
// Params:   fast_forward - state to change
// Returns:  nothing
// Reads:    fast_forward.target
// Writes:   fast_forward.target.day, fast_forward.target.week_day
// ----------------------------------------------------------------------------
static void
fast_forward_fit_day(FastForward *fast_forward)
{
    CalendarDate *target = &fast_forward->target;
    const s32 day_count = calendar_get_month_days(target->year, target->month);

    if (target->day >= day_count)
    {
        target->day = day_count - 1;
    }

    target->week_day = target->month == CALENDAR_NEW_YEAR_MONTH ? -1 : target->day % CALENDAR_DAYS_PER_WEEK;
}

// ----------------------------------------------------------------------------
// Function: fast_forward_format_span
// Purpose:  Writes a span of world time in its two largest units, as "3 days 4
//           hours".
// Params:   seconds  - the span, in world seconds
//           text     - receives the text
//           capacity - size of text, in bytes
// Returns:  nothing
// Reads:    arguments only
// Writes:   text
// ----------------------------------------------------------------------------
static void
fast_forward_format_span(const u64 seconds,
                         char *text,
                         const size_t capacity)
{
    const u64 hour = (u64)(CALENDAR_SECONDS_PER_MINUTE * CALENDAR_MINUTES_PER_HOUR);
    const u64 days = seconds / (u64)CALENDAR_SECONDS_PER_DAY;
    const u64 hours = seconds % (u64)CALENDAR_SECONDS_PER_DAY / hour;
    const u64 minutes = seconds % hour / (u64)CALENDAR_SECONDS_PER_MINUTE;

    if (days > 0)
    {
        SDL_snprintf(text, capacity, "%llu days %llu hours", (unsigned long long)days, (unsigned long long)hours);
    }
    else
    {
        SDL_snprintf(text, capacity, "%llu hours %llu minutes", (unsigned long long)hours, (unsigned long long)minutes);
    }
}

// Documented in src/app/fast_forward.h.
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

// Documented in src/app/fast_forward.h.
void
fast_forward_adjust_target(FastForward *fast_forward,
                           const FastForwardField field,
                           const s32 change)
{
    CalendarDate *target = &fast_forward->target;

    switch (field)
    {
        case FAST_FORWARD_FIELD_YEAR:
            target->year = target->year + change < CALENDAR_FIRST_YEAR ? CALENDAR_FIRST_YEAR : target->year + change;
            break;

        case FAST_FORWARD_FIELD_MONTH:
            target->month = fast_forward_wrap(target->month + change, CALENDAR_MONTH_COUNT);
            break;

        case FAST_FORWARD_FIELD_DAY:
            target->day = fast_forward_wrap(target->day + change, calendar_get_month_days(target->year, target->month));
            break;

        case FAST_FORWARD_FIELD_HOUR:
            target->hour = fast_forward_wrap(target->hour + change, CALENDAR_HOURS_PER_DAY);
            break;

        default:
            break;
    }

    fast_forward_fit_day(fast_forward);
}

// Documented in src/app/fast_forward.h.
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

// Documented in src/app/fast_forward.h.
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

// Documented in src/app/fast_forward.h.
void
fast_forward_stop(FastForward *fast_forward)
{
    fast_forward->is_running = false;
}

// Documented in src/app/fast_forward.h.
f32
fast_forward_get_progress(const FastForward *fast_forward,
                          const Clock *clock)
{
    if (fast_forward->target_step <= fast_forward->start_step)
    {
        return 1.0f;
    }

    const f64 done = (f64)(clock->step - fast_forward->start_step) / (f64)(fast_forward->target_step - fast_forward->start_step);

    return done > 1.0 ? 1.0f : (f32)done;
}

// Documented in src/app/fast_forward.h.
void
fast_forward_format_status(const FastForward *fast_forward,
                           const Clock *clock,
                           char line[FAST_FORWARD_STATUS_LINE_COUNT][FAST_FORWARD_STATUS_LINE_CAPACITY])
{
    char now[CALENDAR_TEXT_CAPACITY];
    char target[CALENDAR_TEXT_CAPACITY];
    char span[CALENDAR_TEXT_CAPACITY];

    calendar_format(clock_get_date(clock), now, sizeof(now));
    calendar_format(fast_forward->target, target, sizeof(target));

    const u64 steps_left = fast_forward->target_step > clock->step ? fast_forward->target_step - clock->step : 0;
    const u64 target_seconds = calendar_to_seconds(fast_forward->target);
    const u64 now_seconds = clock_get_world_seconds(clock);

    fast_forward_format_span(target_seconds > now_seconds ? target_seconds - now_seconds : 0, span, sizeof(span));

    SDL_strlcpy(line[0], "Fast forward", FAST_FORWARD_STATUS_LINE_CAPACITY);
    SDL_snprintf(line[1], FAST_FORWARD_STATUS_LINE_CAPACITY, "Now:     %s", now);
    SDL_snprintf(line[2], FAST_FORWARD_STATUS_LINE_CAPACITY, "Target:  %s", target);

    if (fast_forward->rate > 0.0)
    {
        const f64 real_seconds_left = (f64)steps_left / fast_forward->rate;

        SDL_snprintf(
            line[3], FAST_FORWARD_STATUS_LINE_CAPACITY, "Speed:   %.0fx real time, %.0f steps a second",
            fast_forward->rate / FRAMES_PER_SECOND, fast_forward->rate
        );
        if (real_seconds_left < 60.0)
        {
            SDL_snprintf(
                line[5], FAST_FORWARD_STATUS_LINE_CAPACITY, "Left:    %s of world time, about %.1fs",
                span, real_seconds_left
            );
        }
        else
        {
            SDL_snprintf(
                line[5], FAST_FORWARD_STATUS_LINE_CAPACITY, "Left:    %s of world time, about %dm %02ds",
                span, (int)(real_seconds_left / 60.0), (int)real_seconds_left % 60
            );
        }
    }
    else
    {
        SDL_strlcpy(line[3], "Speed:   measuring", FAST_FORWARD_STATUS_LINE_CAPACITY);
        SDL_snprintf(line[5], FAST_FORWARD_STATUS_LINE_CAPACITY, "Left:    %s of world time", span);
    }

    SDL_snprintf(line[4], FAST_FORWARD_STATUS_LINE_CAPACITY, "Done:    %d%%", (int)(fast_forward_get_progress(fast_forward, clock) * 100.0f));
    SDL_strlcpy(line[6], "Tab  stop here and return to the world", FAST_FORWARD_STATUS_LINE_CAPACITY);
}
