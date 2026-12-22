#ifndef APP_CALENDAR_H
#define APP_CALENDAR_H

#include "app/constants.h"
#include "core/types.h"

#define CALENDAR_TEXT_CAPACITY 80

typedef struct CalendarDate
{
    s32 year;
    s32 month;
    s32 day;
    s32 week_day;
    s32 hour;
    s32 minute;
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
