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

// ----------------------------------------------------------------------------
// Constants: calendar text
// Purpose:   Room for a date written out.
// ----------------------------------------------------------------------------
// Longest date written by calendar_format, with terminator.
#define CALENDAR_TEXT_CAPACITY 80

// ----------------------------------------------------------------------------
// Value:   CalendarDate
// Purpose: A moment written as the calendar counts it. Months, days, hours,
//          minutes and seconds count from 0; years from CALENDAR_FIRST_YEAR.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Reference: CALENDAR_MONTH_NAME
// Purpose:   Names of the months. Placeholders, to be named.
// Key:       month number
// Order:     the order of the months in a year, the New Year Month last
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const CALENDAR_MONTH_NAME[CALENDAR_MONTH_COUNT];

// ----------------------------------------------------------------------------
// Reference: CALENDAR_WEEK_DAY_NAME
// Purpose:   Names of the days of the week. Placeholders, to be named.
// Key:       day of the week
// Order:     the order of the days in a week
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const CALENDAR_WEEK_DAY_NAME[CALENDAR_DAYS_PER_WEEK];

// ----------------------------------------------------------------------------
// Function: calendar_is_leap_year
// Purpose:  Tells whether a year is a leap year, whose New Year Month has a day
//           more.
// Params:   year - the year
// Returns:  True for every CALENDAR_LEAP_YEAR_INTERVAL-th year.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
int calendar_is_leap_year(s32 year);

// ----------------------------------------------------------------------------
// Function: calendar_get_month_days
// Purpose:  Tells how many days a month has.
// Params:   year  - the year, for the New Year Month of a leap year
//           month - the month, from 0
// Returns:  The number of days.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 calendar_get_month_days(s32 year,
                            s32 month);

// ----------------------------------------------------------------------------
// Function: calendar_from_seconds
// Purpose:  Writes a moment as a date and a time of day.
// Params:   seconds - seconds since the world began
// Returns:  The date.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
CalendarDate calendar_from_seconds(u64 seconds);

// ----------------------------------------------------------------------------
// Function: calendar_to_seconds
// Purpose:  Counts the seconds from the beginning of the world to a date. Its
//           week day is not read.
// Params:   date - the date; its fields must be in range
// Returns:  Seconds since the world began.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
u64 calendar_to_seconds(CalendarDate date);

// ----------------------------------------------------------------------------
// Function: calendar_format
// Purpose:  Writes a date out, as "Week Day 3, Day 12 of Month 4, Year 1, 14:05".
//           A day of the New Year Month has no week day.
// Params:   date     - the date
//           text     - receives the text
//           capacity - size of text, in bytes
// Returns:  nothing
// Reads:    CALENDAR_MONTH_NAME, CALENDAR_WEEK_DAY_NAME
// Writes:   text
// ----------------------------------------------------------------------------
void calendar_format(CalendarDate date,
                     char *text,
                     size_t capacity);

// ----------------------------------------------------------------------------
// Function: calendar_format_day
// Purpose:  Writes the day of a date out, without its week day or time of day, as
//           "Day 12 of Month 4, Year 1".
// Params:   date     - the date
//           text     - receives the text
//           capacity - size of text, in bytes
// Returns:  nothing
// Reads:    CALENDAR_MONTH_NAME
// Writes:   text
// ----------------------------------------------------------------------------
void calendar_format_day(CalendarDate date,
                         char *text,
                         size_t capacity);

#endif
