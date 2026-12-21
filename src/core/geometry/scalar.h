// ============================================================================
// File:    src/core/geometry/scalar.h
// Layer:   core
// Purpose: Scalar arithmetic helpers. Every single precision operation the
//          application needs is wrapped here; the wrappers compute in double
//          and round the result to f32.
// ============================================================================

#ifndef CORE_GEOMETRY_SCALAR_H
#define CORE_GEOMETRY_SCALAR_H

#include <float.h>

#include "core/types.h"

// Numeric constants of the f32 type used by the geometry library.
// Ratio of a circle's circumference to its diameter.
#define F32_PI 3.14159265358979323846f
// Distance from 1.0f to the next larger f32.
#define F32_EPSILON FLT_EPSILON

// Sine and cosine of one angle, computed together because the callers in this library always need
// both.
typedef struct SinCos
{
    // Sine of the angle.
    f32 sin;
    // Cosine of the angle.
    f32 cos;
} SinCos;

f32 f32_to_radians(f32 degrees);

f32 f32_to_degrees(f32 radians);

f32 f32_square_root(f32 value);

SinCos f32_sin_cos(f32 angle);

f32 f32_sin(f32 angle);

f32 f32_cos(f32 angle);

f32 f32_tan(f32 angle);

f32 f32_acos(f32 value);

f32 f32_atan2(f32 y,
              f32 x);

f32 f32_exp(f32 value);

f32 f32_floor(f32 value);

f32 f32_ceil(f32 value);

f32 f32_abs(f32 value);

f32 f32_min(f32 left,
            f32 right);

f32 f32_max(f32 left,
            f32 right);

f32 f32_clamp(f32 value,
              f32 minimum,
              f32 maximum);

f32 f32_infinity(void);

s32 s32_min(s32 left,
            s32 right);

s32 s32_max(s32 left,
            s32 right);

#endif
