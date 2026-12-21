// ============================================================================
// File:    src/core/geometry/ray.c
// Layer:   core
// Purpose: Implementation of the rays declared in core/geometry/ray.h.
// ============================================================================

#include "core/geometry/ray.h"

#include <float.h>

#include "core/geometry/scalar.h"

// Finds how far along a ray it enters an axis-aligned box. Returns the distance from origin to
// where the ray enters the box, 0.0 when origin is inside it, or RAY_MISS when the ray never meets
// it.
f32
ray_hit_box(const Vec3 origin,
            const Vec3 direction,
            const Vec3 center,
            const Vec3 radius)
{
    const f32 start[3] = { origin.x, origin.y, origin.z };
    const f32 step[3] = { direction.x, direction.y, direction.z };
    const f32 low[3] = { center.x - radius.x, center.y - radius.y, center.z - radius.z };
    const f32 high[3] = { center.x + radius.x, center.y + radius.y, center.z + radius.z };
    f32 enter = 0.0f;
    f32 leave = FLT_MAX;

    // The ray is inside the box exactly while it is between both faces of every
    // axis: enter is the last of the faces it crosses inward, leave the first it
    // crosses outward.
    for (s32 axis = 0; axis < 3; ++axis)
    {
        if (f32_abs(step[axis]) < 1e-8f)
        {
            if (start[axis] < low[axis] || start[axis] > high[axis])
            {
                return RAY_MISS;
            }

            continue;
        }

        const f32 to_low = (low[axis] - start[axis]) / step[axis];
        const f32 to_high = (high[axis] - start[axis]) / step[axis];

        enter = f32_max(enter, f32_min(to_low, to_high));
        leave = f32_min(leave, f32_max(to_low, to_high));

        if (enter > leave)
        {
            return RAY_MISS;
        }
    }

    return enter;
}
