#include "app/clock.h"

#include <math.h>

#include "app/constants.h"

typedef struct DaylightMomentRecord
{
    f32 share;
    Color light;
    Color cloud_bright;
    Color cloud_dark;
} DaylightMomentRecord;

#define CLOCK_DAYLIGHT_MOMENT_COUNT 6

#define CLOCK_START_STEPS ((u64)CALENDAR_START_HOUR * (u64)DAY_STEPS / (u64)CALENDAR_HOURS_PER_DAY)

static const DaylightMomentRecord CLOCK_DAYLIGHT_RECORD[CLOCK_DAYLIGHT_MOMENT_COUNT] =
{
    {
        0.00f,
        { 0.64f, 0.67f, 0.78f, 1.0f },
        { 0.25f, 0.27f, 0.33f, 1.0f },
        { 0.12f, 0.13f, 0.17f, 1.0f }
    },
    {
        0.17f,
        { 0.64f, 0.67f, 0.78f, 1.0f },
        { 0.25f, 0.27f, 0.33f, 1.0f },
        { 0.12f, 0.13f, 0.17f, 1.0f }
    },
    {
        0.25f,
        { 0.80f, 0.78f, 0.80f, 1.0f },
        { 0.60f, 0.57f, 0.60f, 1.0f },
        { 0.36f, 0.36f, 0.41f, 1.0f }
    },
    {
        0.54f,
        { 1.00f, 1.00f, 1.00f, 1.0f },
        { 0.74f, 0.75f, 0.77f, 1.0f },
        { 0.47f, 0.49f, 0.53f, 1.0f }
    },
    {
        0.79f,
        { 0.82f, 0.74f, 0.70f, 1.0f },
        { 0.56f, 0.46f, 0.42f, 1.0f },
        { 0.29f, 0.26f, 0.29f, 1.0f }
    },
    {
        0.92f,
        { 0.64f, 0.67f, 0.78f, 1.0f },
        { 0.25f, 0.27f, 0.33f, 1.0f },
        { 0.12f, 0.13f, 0.17f, 1.0f }
    }
};

static Color
clock_blend_color(const Color from,
                  const Color to,
                  const f32 amount)
{
    return color_make(
        from.r + (to.r - from.r) * amount,
        from.g + (to.g - from.g) * amount,
        from.b + (to.b - from.b) * amount,
        from.a + (to.a - from.a) * amount
    );
}

void
clock_init(Clock *clock)
{
    clock->step = 0;
}

void
clock_advance(Clock *clock)
{
    ++clock->step;
}

u64
clock_get_world_seconds(const Clock *clock)
{
    return (CLOCK_START_STEPS + clock->step) * (u64)CALENDAR_SECONDS_PER_DAY / (u64)DAY_STEPS;
}

CalendarDate
clock_get_date(const Clock *clock)
{
    return calendar_from_seconds(clock_get_world_seconds(clock));
}

u64
clock_get_step_at(const u64 seconds)
{
    const u64 from_world_start = (
        (seconds * (u64)DAY_STEPS + (u64)CALENDAR_SECONDS_PER_DAY - 1u) /
        (u64)CALENDAR_SECONDS_PER_DAY
    );

    return from_world_start > CLOCK_START_STEPS ? from_world_start - CLOCK_START_STEPS : 0u;
}

void
clock_move_to_day_share(Clock *clock,
                        const f32 share)
{
    const u64 day = (clock->step + CLOCK_START_STEPS) / (u64)DAY_STEPS;
    const u64 within = (u64)(share * (f32)DAY_STEPS) % (u64)DAY_STEPS;
    u64 target = day * (u64)DAY_STEPS + within;

    if (target < clock->step + CLOCK_START_STEPS)
    {
        target += (u64)DAY_STEPS;
    }

    clock->step = target - CLOCK_START_STEPS;
}

f32
clock_get_day_share(const Clock *clock)
{
    return (f32)((clock->step + CLOCK_START_STEPS) % (u64)DAY_STEPS) / (f32)DAY_STEPS;
}

f64
clock_get_seconds(const Clock *clock)
{
    return (f64)clock->step * FIXED_FRAME_TIME_64;
}

Daylight
clock_get_daylight(f32 share)
{
    share -= floorf(share);

    s32 from = CLOCK_DAYLIGHT_MOMENT_COUNT - 1;

    for (s32 moment = 0; moment < CLOCK_DAYLIGHT_MOMENT_COUNT; ++moment)
    {
        if (CLOCK_DAYLIGHT_RECORD[moment].share <= share)
        {
            from = moment;
        }
    }

    const s32 to = (from + 1) % CLOCK_DAYLIGHT_MOMENT_COUNT;
    const f32 start = CLOCK_DAYLIGHT_RECORD[from].share;
    const f32 end = to == 0 ? 1.0f : CLOCK_DAYLIGHT_RECORD[to].share;
    const f32 linear = (share - start) / (end - start);
    const f32 amount = linear * linear * (3.0f - 2.0f * linear);

    Daylight daylight;
    daylight.light = clock_blend_color(
        CLOCK_DAYLIGHT_RECORD[from].light,
        CLOCK_DAYLIGHT_RECORD[to].light,
        amount
    );
    daylight.cloud_bright = clock_blend_color(
        CLOCK_DAYLIGHT_RECORD[from].cloud_bright,
        CLOCK_DAYLIGHT_RECORD[to].cloud_bright,
        amount
    );
    daylight.cloud_dark = clock_blend_color(
        CLOCK_DAYLIGHT_RECORD[from].cloud_dark,
        CLOCK_DAYLIGHT_RECORD[to].cloud_dark,
        amount
    );

    return daylight;
}
