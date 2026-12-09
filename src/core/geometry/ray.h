// ============================================================================
// File:    src/core/geometry/ray.h
// Layer:   core
// Purpose: Rays: where a half-line starting at a point first meets a shape.
// ============================================================================

#ifndef CORE_GEOMETRY_RAY_H
#define CORE_GEOMETRY_RAY_H

#include "core/geometry/vector.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: ray results
// Purpose:   The distance returned for a ray that meets nothing.
// ----------------------------------------------------------------------------
#define RAY_MISS (-1.0f)

// ----------------------------------------------------------------------------
// Function: ray_hit_box
// Purpose:  Finds how far along a ray it enters an axis-aligned box.
// Params:   origin    - start of the ray
//           direction - unit vector the ray runs along
//           center    - center of the box
//           radius    - half extents of the box, each above zero
// Returns:  The distance from origin to where the ray enters the box, 0.0 when
//           origin is inside it, or RAY_MISS when the ray never meets it.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
f32 ray_hit_box(Vec3 origin,
                Vec3 direction,
                Vec3 center,
                Vec3 radius);

#endif
