// ============================================================================
// File:    src/core/geometry/scalar.c
// Layer:   core
// Purpose: Implementation of the scalar helpers declared in
//          core/geometry/scalar.h.
// ============================================================================

#include "core/geometry/scalar.h"

#include <math.h>

// Converts an angle from degrees to radians.
f32
f32_to_radians(const f32 degrees)
{
    return degrees * F32_PI / 180.0f;
}

// Converts an angle from radians to degrees.
f32
f32_to_degrees(const f32 radians)
{
    return radians * 180.0f / F32_PI;
}

// Computes a square root in single precision. A negative value yields NaN.
f32
f32_square_root(const f32 value)
{
    return (f32)sqrt((f64)value);
}

// Computes the sine and cosine of an angle in radians.
SinCos
f32_sin_cos(const f32 angle)
{
    SinCos sin_cos;

    sin_cos.sin = f32_sin(angle);
    sin_cos.cos = f32_cos(angle);

    return sin_cos;
}

// Computes the sine of an angle in radians.
f32
f32_sin(const f32 angle)
{
    return (f32)sin((f64)angle);
}

// Computes the cosine of an angle in radians.
f32
f32_cos(const f32 angle)
{
    return (f32)cos((f64)angle);
}

// Computes the tangent of an angle in radians.
f32
f32_tan(const f32 angle)
{
    return (f32)tan((f64)angle);
}

// Computes the arc cosine of a value in [-1, 1], as an angle in radians in [0, pi].
f32
f32_acos(const f32 value)
{
    return (f32)acos((f64)value);
}

// Computes the angle of a vector in the plane from the +X axis, in radians between -pi and pi.
f32
f32_atan2(const f32 y,
          const f32 x)
{
    return (f32)atan2((f64)y, (f64)x);
}

// Computes e raised to the power of a value.
f32
f32_exp(const f32 value)
{
    return (f32)exp((f64)value);
}

// Rounds a value towards negative infinity.
f32
f32_floor(const f32 value)
{
    return (f32)floor((f64)value);
}

// Rounds a value towards positive infinity.
f32
f32_ceil(const f32 value)
{
    return (f32)ceil((f64)value);
}

// Returns a value without its sign.
f32
f32_abs(const f32 value)
{
    return (f32)fabs((f64)value);
}

// Returns the smaller of two values: the right one when it is less than the left, otherwise the
// left.
f32
f32_min(const f32 left,
        const f32 right)
{
    return right < left ? right : left;
}

// Returns the larger of two values: the right one when it is greater than the left, otherwise the
// left.
f32
f32_max(const f32 left,
        const f32 right)
{
    return left < right ? right : left;
}

// Limits a value to the closed range from minimum to maximum, which must not be less than minimum.
f32
f32_clamp(const f32 value,
          const f32 minimum,
          const f32 maximum)
{
    if (value < minimum)
    {
        return minimum;
    }

    if (maximum < value)
    {
        return maximum;
    }

    return value;
}

// Returns positive infinity.
f32
f32_infinity(void)
{
    return (f32)HUGE_VAL;
}

// Returns the smaller of two integers.
s32
s32_min(const s32 left,
        const s32 right)
{
    return right < left ? right : left;
}

// Returns the larger of two integers.
s32
s32_max(const s32 left,
        const s32 right)
{
    return left < right ? right : left;
}
