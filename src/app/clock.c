// ============================================================================
// File:    src/app/clock.c
// Layer:   app
// Purpose: Implementation of the day clock declared in app/clock.h.
// ============================================================================

#include "app/clock.h"

#include <math.h>

#include "app/constants.h"

// ----------------------------------------------------------------------------
// Record:  DaylightMomentRecord
// Purpose: Row type of CLOCK_DAYLIGHT_TABLE: the daylight of one moment.
// ----------------------------------------------------------------------------
typedef struct DaylightMomentRecord
{
    // How far through the day the moment is.
    f32 share;
    // Light falling on the world.
    Color light;
    // Color of the brightest clouds.
    Color cloud_bright;
    // Color of the darkest clouds.
    Color cloud_dark;
} DaylightMomentRecord;

// ----------------------------------------------------------------------------
// Constants: daylight moments
// Purpose:   Size of CLOCK_DAYLIGHT_TABLE.
// ----------------------------------------------------------------------------
#define CLOCK_DAYLIGHT_MOMENT_COUNT 6

// ----------------------------------------------------------------------------
// Constants: clock start
// Purpose:   Where in the day the game begins.
// ----------------------------------------------------------------------------
// Steps from midnight to the beginning of the game, at CALENDAR_START_HOUR.
#define CLOCK_START_STEPS ((u64)CALENDAR_START_HOUR * (u64)DAY_STEPS / (u64)CALENDAR_HOURS_PER_DAY)

// ----------------------------------------------------------------------------
// Reference: CLOCK_DAYLIGHT_TABLE
// Purpose:   The moments of the day whose daylight is set, by how far through the
//            day from midnight they are. The light in between blends from one to
//            the next, and after the last moment back to the first. The night
//            is cooler and dimmer, but leaves the world well in sight.
// Key:       row number
// Order:     by share, ascending; the first is at 0.0
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const DaylightMomentRecord CLOCK_DAYLIGHT_TABLE[CLOCK_DAYLIGHT_MOMENT_COUNT] =
{
    // Each row gives, in order: share, light, cloud_bright, cloud_dark.
    // Midnight.
    {
        0.00f,
        { 0.64f, 0.67f, 0.78f, 1.0f },
        { 0.25f, 0.27f, 0.33f, 1.0f },
        { 0.12f, 0.13f, 0.17f, 1.0f }
    },
    // The end of the night, before the morning comes up: 04:00.
    {
        0.17f,
        { 0.64f, 0.67f, 0.78f, 1.0f },
        { 0.25f, 0.27f, 0.33f, 1.0f },
        { 0.12f, 0.13f, 0.17f, 1.0f }
    },
    // Overcast morning: 06:00.
    {
        0.25f,
        { 0.80f, 0.78f, 0.80f, 1.0f },
        { 0.60f, 0.57f, 0.60f, 1.0f },
        { 0.36f, 0.36f, 0.41f, 1.0f }
    },
    // Midday under the clouds: 13:00.
    {
        0.54f,
        { 1.00f, 1.00f, 1.00f, 1.0f },
        { 0.74f, 0.75f, 0.77f, 1.0f },
        { 0.47f, 0.49f, 0.53f, 1.0f }
    },
    // Overcast evening: 19:00.
    {
        0.79f,
        { 0.82f, 0.74f, 0.70f, 1.0f },
        { 0.56f, 0.46f, 0.42f, 1.0f },
        { 0.29f, 0.26f, 0.29f, 1.0f }
    },
    // Nightfall: 22:00.
    {
        0.92f,
        { 0.64f, 0.67f, 0.78f, 1.0f },
        { 0.25f, 0.27f, 0.33f, 1.0f },
        { 0.12f, 0.13f, 0.17f, 1.0f }
    }
};

// ----------------------------------------------------------------------------
// Function: clock_blend_color
// Purpose:  Blends two colors.
// Params:   from   - color at amount 0
//           to     - color at amount 1
//           amount - how far from from to to, 0 to 1
// Returns:  The blended color.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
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

// Documented in src/app/clock.h.
void
clock_init(Clock *clock)
{
    clock->step = 0;
}

// Documented in src/app/clock.h.
void
clock_advance(Clock *clock)
{
    ++clock->step;
}

// Documented in src/app/clock.h.
u64
clock_get_world_seconds(const Clock *clock)
{
    return (CLOCK_START_STEPS + clock->step) * (u64)CALENDAR_SECONDS_PER_DAY / (u64)DAY_STEPS;
}

// Documented in src/app/clock.h.
CalendarDate
clock_get_date(const Clock *clock)
{
    return calendar_from_seconds(clock_get_world_seconds(clock));
}

// Documented in src/app/clock.h.
u64
clock_get_step_at(const u64 seconds)
{
    const u64 from_world_start = (
        (seconds * (u64)DAY_STEPS + (u64)CALENDAR_SECONDS_PER_DAY - 1u) /
        (u64)CALENDAR_SECONDS_PER_DAY
    );

    return from_world_start > CLOCK_START_STEPS ? from_world_start - CLOCK_START_STEPS : 0u;
}

// Documented in src/app/clock.h.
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

// Documented in src/app/clock.h.
f32
clock_get_day_share(const Clock *clock)
{
    return (f32)((clock->step + CLOCK_START_STEPS) % (u64)DAY_STEPS) / (f32)DAY_STEPS;
}

// Documented in src/app/clock.h.
f64
clock_get_seconds(const Clock *clock)
{
    return (f64)clock->step * FIXED_FRAME_TIME_64;
}

// Documented in src/app/clock.h.
Daylight
clock_get_daylight(f32 share)
{
    share -= floorf(share);

    s32 from = CLOCK_DAYLIGHT_MOMENT_COUNT - 1;

    for (s32 row = 0; row < CLOCK_DAYLIGHT_MOMENT_COUNT; ++row)
    {
        if (CLOCK_DAYLIGHT_TABLE[row].share <= share)
        {
            from = row;
        }
    }

    const s32 to = (from + 1) % CLOCK_DAYLIGHT_MOMENT_COUNT;
    const f32 start = CLOCK_DAYLIGHT_TABLE[from].share;
    const f32 end = to == 0 ? 1.0f : CLOCK_DAYLIGHT_TABLE[to].share;
    const f32 linear = (share - start) / (end - start);
    // The light lingers at each moment and moves fastest between them.
    const f32 amount = linear * linear * (3.0f - 2.0f * linear);

    Daylight daylight;
    daylight.light = clock_blend_color(
        CLOCK_DAYLIGHT_TABLE[from].light,
        CLOCK_DAYLIGHT_TABLE[to].light,
        amount
    );
    daylight.cloud_bright = clock_blend_color(
        CLOCK_DAYLIGHT_TABLE[from].cloud_bright,
        CLOCK_DAYLIGHT_TABLE[to].cloud_bright,
        amount
    );
    daylight.cloud_dark = clock_blend_color(
        CLOCK_DAYLIGHT_TABLE[from].cloud_dark,
        CLOCK_DAYLIGHT_TABLE[to].cloud_dark,
        amount
    );

    return daylight;
}
