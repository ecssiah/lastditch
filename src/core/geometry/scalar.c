#include "core/geometry/scalar.h"

#include <math.h>

f32
f32_to_radians(const f32 degrees)
{
    return degrees * F32_PI / 180.0f;
}

f32
f32_to_degrees(const f32 radians)
{
    return radians * 180.0f / F32_PI;
}

f32
f32_square_root(const f32 value)
{
    return (f32)sqrt((f64)value);
}

SinCos
f32_sin_cos(const f32 angle)
{
    SinCos sin_cos;

    sin_cos.sin = f32_sin(angle);
    sin_cos.cos = f32_cos(angle);

    return sin_cos;
}

f32
f32_sin(const f32 angle)
{
    return (f32)sin((f64)angle);
}

f32
f32_cos(const f32 angle)
{
    return (f32)cos((f64)angle);
}

f32
f32_tan(const f32 angle)
{
    return (f32)tan((f64)angle);
}

f32
f32_acos(const f32 value)
{
    return (f32)acos((f64)value);
}

f32
f32_atan2(const f32 y,
          const f32 x)
{
    return (f32)atan2((f64)y, (f64)x);
}

f32
f32_exp(const f32 value)
{
    return (f32)exp((f64)value);
}

f32
f32_floor(const f32 value)
{
    return (f32)floor((f64)value);
}

f32
f32_ceil(const f32 value)
{
    return (f32)ceil((f64)value);
}

f32
f32_abs(const f32 value)
{
    return (f32)fabs((f64)value);
}

f32
f32_min(const f32 left,
        const f32 right)
{
    return right < left ? right : left;
}

f32
f32_max(const f32 left,
        const f32 right)
{
    return left < right ? right : left;
}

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

f32
f32_infinity(void)
{
    return (f32)HUGE_VAL;
}

s32
s32_min(const s32 left,
        const s32 right)
{
    return right < left ? right : left;
}

s32
s32_max(const s32 left,
        const s32 right)
{
    return left < right ? right : left;
}
