// ============================================================================
// File:    src/core/geometry/interpolation.h
// Layer:   core
// Purpose: Smooth transitions between angles and between orientations.
// ============================================================================

#ifndef CORE_GEOMETRY_INTERPOLATION_H
#define CORE_GEOMETRY_INTERPOLATION_H

#include "core/geometry/quaternion.h"
#include "core/types.h"

f32 angle_get_shortest_delta(f32 current,
                             f32 target);

f32 angle_interpolate_to(f32 current_angle,
                         f32 target_angle,
                         f32 rate,
                         f32 delta_time);

Quaternion quaternion_spherical_interpolation_to(Quaternion current,
                                                 Quaternion target,
                                                 f32 amount);

#endif
