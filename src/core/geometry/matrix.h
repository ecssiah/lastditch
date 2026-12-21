// ============================================================================
// File:    src/core/geometry/matrix.h
// Layer:   core
// Purpose: 4x4 matrices for model, view and projection transforms. Matrices
//          are column-major and laid out exactly as the shaders expect, so
//          a Mat4 can be copied into a uniform buffer unchanged.
// ============================================================================

#ifndef CORE_GEOMETRY_MATRIX_H
#define CORE_GEOMETRY_MATRIX_H

#include "core/geometry/quaternion.h"
#include "core/geometry/vector.h"
#include "core/types.h"

// 4x4 floating point matrix. Sixteen contiguous f32 values with no padding; element (column, row)
// is entry[column][row].
typedef struct Mat4
{
    // Elements indexed [column][row].
    f32 entry[4][4];
} Mat4;

Mat4 mat4_diagonal(f32 scalar);

Mat4 mat4_multiply(Mat4 left,
                   Mat4 right);

Mat4 mat4_translate(Mat4 matrix,
                    Vec3 translation);

Mat4 mat4_rotate(Mat4 matrix,
                 f32 angle,
                 Vec3 axis);

Mat4 mat4_scale(Mat4 matrix,
                Vec3 scale);

Mat4 mat4_look_at(Vec3 position,
                  Vec3 target,
                  Vec3 up);

Mat4 mat4_view(Vec3 position,
               Quaternion orientation);

Mat4 mat4_orthographic(Vec2 min,
                       Vec2 max,
                       f32 near_plane,
                       f32 far_plane);

Mat4 mat4_projection(f32 fov_y,
                     f32 aspect,
                     f32 near_plane,
                     f32 far_plane);

#endif
