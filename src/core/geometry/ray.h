// ============================================================================
// File:    src/core/geometry/ray.h
// Layer:   core
// Purpose: Rays: where a half-line starting at a point first meets a shape.
// ============================================================================

#ifndef CORE_GEOMETRY_RAY_H
#define CORE_GEOMETRY_RAY_H

#include "core/geometry/vector.h"
#include "core/types.h"

// The distance returned for a ray that meets nothing.
#define RAY_MISS (-1.0f)

f32 ray_hit_box(Vec3 origin,
                Vec3 direction,
                Vec3 center,
                Vec3 radius);

#endif
