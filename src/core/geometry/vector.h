// ============================================================================
// File:    src/core/geometry/vector.h
// Layer:   core
// Purpose: Two and three component vectors over f32 and s32, and the
//          arithmetic the application performs on them. Vectors are small
//          value types: they are passed and returned by value.
// ============================================================================

#ifndef CORE_GEOMETRY_VECTOR_H
#define CORE_GEOMETRY_VECTOR_H

#include "core/types.h"

// Names the coordinate axes. The values double as indices into per-axis column arrays such as
// Agent.position, which is why AXIS_COUNT closes the list.
typedef enum Axis
{
    // East-west axis; east is positive.
    AXIS_X,
    // North-south axis; north is positive.
    AXIS_Y,
    // Vertical axis; up is positive.
    AXIS_Z,
    // Number of axes.
    AXIS_COUNT
} Axis;

// Two component floating point vector.
typedef struct Vec2
{
    // Component along AXIS_X.
    f32 x;
    // Component along AXIS_Y.
    f32 y;
} Vec2;

// Three component floating point vector; also used for Euler rotations in degrees, where x is
// pitch, y is roll and z is yaw.
typedef struct Vec3
{
    // Component along AXIS_X.
    f32 x;
    // Component along AXIS_Y.
    f32 y;
    // Component along AXIS_Z.
    f32 z;
} Vec3;

// Two component integer vector, used for cell and sector coordinates in the horizontal plane.
typedef struct IVec2
{
    // Component along AXIS_X.
    s32 x;
    // Component along AXIS_Y.
    s32 y;
} IVec2;

// Three component integer vector, used for cell coordinates.
typedef struct IVec3
{
    // Component along AXIS_X.
    s32 x;
    // Component along AXIS_Y.
    s32 y;
    // Component along AXIS_Z.
    s32 z;
} IVec3;

Vec2 vec2_make(f32 x,
               f32 y);

Vec3 vec3_make(f32 x,
               f32 y,
               f32 z);

f32 vec3_get(Vec3 vector,
             Axis axis);

void vec3_set(Vec3 *vector,
              Axis axis,
              f32 value);

Vec3 vec3_from_ivec3(IVec3 vector);

Vec3 vec3_add(Vec3 left,
              Vec3 right);

Vec3 vec3_subtract(Vec3 left,
                   Vec3 right);

Vec3 vec3_scale(f32 scalar,
                Vec3 vector);

Vec3 vec3_lerp(Vec3 from,
               Vec3 to,
               f32 amount);

Vec3 vec3_min(Vec3 left,
              Vec3 right);

Vec3 vec3_max(Vec3 left,
              Vec3 right);

f32 vec3_dot(Vec3 left,
             Vec3 right);

Vec3 vec3_cross(Vec3 left,
                Vec3 right);

f32 vec3_length_squared(Vec3 vector);

f32 vec3_length(Vec3 vector);

Vec3 vec3_normalize(Vec3 vector);

IVec2 ivec2_make(s32 x,
                 s32 y);

IVec2 ivec2_add(IVec2 left,
                IVec2 right);

IVec2 ivec2_subtract(IVec2 left,
                     IVec2 right);

IVec3 ivec3_make(s32 x,
                 s32 y,
                 s32 z);

#endif
