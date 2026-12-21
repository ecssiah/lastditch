// ============================================================================
// File:    src/app/calendar.h
// Layer:   app
// Purpose: The world's calendar: turning a count of seconds since the world
//          began into a date and a time of day, and back. The world began at
//          midnight before the first day of the first month of the first year.
//          The shape of the calendar is set in app/constants.h; the names
//          of its months and week days are placeholders until they are named.
// ============================================================================

#ifndef APP_CALENDAR_H
#define APP_CALENDAR_H

#include "app/constants.h"
#include "core/types.h"

// Room for a date written out.
// Longest date written by calendar_format, with terminator.
#define CALENDAR_TEXT_CAPACITY 80

// A moment written as the calendar counts it. Months, days, hours, minutes and seconds count from
// 0; years from CALENDAR_FIRST_YEAR.
typedef struct CalendarDate
{
    // Year, from CALENDAR_FIRST_YEAR.
    s32 year;

    // Month of the year, from 0; CALENDAR_NEW_YEAR_MONTH is the New Year Month.
    s32 month;

    // Day of the month, from 0.
    s32 day;

    // Day of the week, from 0, or -1 in the New Year Month, which stands outside
    // the weeks.
    s32 week_day;

    // Hour of the day, from 0.
    s32 hour;

    // Minute of the hour, from 0.
    s32 minute;

    // Second of the minute, from 0.
    s32 second;
} CalendarDate;

extern const char *const CALENDAR_MONTH_NAME[CALENDAR_MONTH_COUNT];

extern const char *const CALENDAR_WEEK_DAY_NAME[CALENDAR_DAYS_PER_WEEK];

int calendar_is_leap_year(s32 year);

s32 calendar_get_month_days(s32 year,
                            s32 month);

CalendarDate calendar_from_seconds(u64 seconds);

u64 calendar_to_seconds(CalendarDate date);

void calendar_format(CalendarDate date,
                     char *text,
                     size_t capacity);

void calendar_format_day(CalendarDate date,
                         char *text,
                         size_t capacity);

#endif
