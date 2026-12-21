// ============================================================================
// File:    src/core/geometry/orientation.h
// Layer:   core
// Purpose: Direction vectors derived from orientations. The world is
//          Z-up: with no rotation, forward is +X, left is +Y and up is +Z.
// ============================================================================

#ifndef CORE_GEOMETRY_ORIENTATION_H
#define CORE_GEOMETRY_ORIENTATION_H

#include "core/geometry/quaternion.h"
#include "core/geometry/vector.h"
#include "core/types.h"

Vec3 rotation_get_forward(Vec3 rotation);

Vec3 rotation_get_right(Vec3 rotation);

Vec3 quaternion_rotate_vector(Quaternion orientation,
                              Vec3 vector);

Vec3 quaternion_get_forward(Quaternion orientation);

Vec3 quaternion_get_right(Quaternion orientation);

Vec3 quaternion_get_up(Quaternion orientation);

#endif
