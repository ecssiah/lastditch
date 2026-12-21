// ============================================================================
// File:    src/app/calendar.c
// Layer:   app
// Purpose: Implementation of the calendar declared in app/calendar.h.
// ============================================================================

#include "app/calendar.h"

#include <assert.h>

#include <SDL3/SDL_stdinc.h>

const char *const CALENDAR_MONTH_NAME[CALENDAR_MONTH_COUNT] =
{
    "Month 1",
    "Month 2",
    "Month 3",
    "Month 4",
    "Month 5",
    "Month 6",
    "Month 7",
    "Month 8",
    "Month 9",
    "Month 10",
    "Month 11",
    "Month 12",
    "Month 13",
    "New Year Month"
};

const char *const CALENDAR_WEEK_DAY_NAME[CALENDAR_DAYS_PER_WEEK] =
{
    "Week Day 1",
    "Week Day 2",
    "Week Day 3",
    "Week Day 4",
    "Week Day 5",
    "Week Day 6",
    "Week Day 7"
};

// ----------------------------------------------------------------------------
// Function: calendar_get_year_days
// Purpose:  Tells how many days a year has.
// Params:   year - the year
// Returns:  The number of days.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
calendar_get_year_days(const s32 year)
{
    return CALENDAR_DAYS_PER_YEAR + (calendar_is_leap_year(year) ? 1 : 0);
}

// Documented in src/app/calendar.h.
int
calendar_is_leap_year(const s32 year)
{
    return year % CALENDAR_LEAP_YEAR_INTERVAL == 0;
}

// Documented in src/app/calendar.h.
s32
calendar_get_month_days(const s32 year,
                        const s32 month)
{
    assert(month >= 0 && month < CALENDAR_MONTH_COUNT);

    if (month == CALENDAR_NEW_YEAR_MONTH)
    {
        return CALENDAR_NEW_YEAR_DAYS + (calendar_is_leap_year(year) ? 1 : 0);
    }

    return CALENDAR_DAYS_PER_MONTH;
}

// Documented in src/app/calendar.h.
CalendarDate
calendar_from_seconds(const u64 seconds)
{
    // Whole runs of years that hold one leap year each, so that a date far ahead
    // is found without counting every year to it.
    const u64 cycle_days = (u64)CALENDAR_LEAP_YEAR_INTERVAL * (u64)CALENDAR_DAYS_PER_YEAR + 1u;
    const u64 day_count = seconds / (u64)CALENDAR_SECONDS_PER_DAY;
    const s32 time_of_day = (s32)(seconds % (u64)CALENDAR_SECONDS_PER_DAY);

    CalendarDate date;
    date.year = CALENDAR_FIRST_YEAR + (s32)(day_count / cycle_days) * CALENDAR_LEAP_YEAR_INTERVAL;

    s32 day = (s32)(day_count % cycle_days);

    while (day >= calendar_get_year_days(date.year))
    {
        day -= calendar_get_year_days(date.year);
        ++date.year;
    }

    date.month = 0;

    while (day >= calendar_get_month_days(date.year, date.month))
    {
        day -= calendar_get_month_days(date.year, date.month);
        ++date.month;
    }

    date.day = day;
    date.week_day = date.month == CALENDAR_NEW_YEAR_MONTH ? -1 : day % CALENDAR_DAYS_PER_WEEK;
    date.hour = time_of_day / (CALENDAR_SECONDS_PER_MINUTE * CALENDAR_MINUTES_PER_HOUR);
    date.minute = time_of_day / CALENDAR_SECONDS_PER_MINUTE % CALENDAR_MINUTES_PER_HOUR;
    date.second = time_of_day % CALENDAR_SECONDS_PER_MINUTE;

    return date;
}

// Documented in src/app/calendar.h.
u64
calendar_to_seconds(const CalendarDate date)
{
    assert(date.year >= CALENDAR_FIRST_YEAR);
    assert(date.month >= 0 && date.month < CALENDAR_MONTH_COUNT);
    assert(date.day >= 0 && date.day < calendar_get_month_days(date.year, date.month));

    const s32 cycle_count = (date.year - CALENDAR_FIRST_YEAR) / CALENDAR_LEAP_YEAR_INTERVAL;
    const u64 cycle_days = (u64)CALENDAR_LEAP_YEAR_INTERVAL * (u64)CALENDAR_DAYS_PER_YEAR + 1u;
    u64 day_count = (u64)cycle_count * cycle_days;

    for (
        s32 year = CALENDAR_FIRST_YEAR + cycle_count * CALENDAR_LEAP_YEAR_INTERVAL;
        year < date.year;
        ++year
    )
    {
        day_count += (u64)calendar_get_year_days(year);
    }

    for (s32 month = 0; month < date.month; ++month)
    {
        day_count += (u64)calendar_get_month_days(date.year, month);
    }

    day_count += (u64)date.day;

    return day_count * (u64)CALENDAR_SECONDS_PER_DAY +
        (u64)date.hour * (u64)(CALENDAR_SECONDS_PER_MINUTE * CALENDAR_MINUTES_PER_HOUR) +
        (u64)date.minute * (u64)CALENDAR_SECONDS_PER_MINUTE +
        (u64)date.second;
}

// Documented in src/app/calendar.h.
void
calendar_format(const CalendarDate date,
                char *text,
                const size_t capacity)
{
    if (date.week_day < 0)
    {
        SDL_snprintf(
            text,
            capacity,
            "Day %d of %s, Year %d, %02d:%02d",
            (int)date.day + 1,
            CALENDAR_MONTH_NAME[date.month],
            (int)date.year,
            (int)date.hour,
            (int)date.minute
        );

        return;
    }

    SDL_snprintf(
        text, capacity, "%s, Day %d of %s, Year %d, %02d:%02d",
        CALENDAR_WEEK_DAY_NAME[date.week_day], (int)date.day + 1, CALENDAR_MONTH_NAME[date.month],
        (int)date.year, (int)date.hour, (int)date.minute
    );
}

// Documented in src/app/calendar.h.
void
calendar_format_day(const CalendarDate date,
                    char *text,
                    const size_t capacity)
{
    SDL_snprintf(
        text,
        capacity,
        "Day %d of %s, Year %d",
        (int)date.day + 1,
        CALENDAR_MONTH_NAME[date.month],
        (int)date.year
    );
}
