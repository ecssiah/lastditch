#ifndef CORE_GEOMETRY_QUATERNION_H
#define CORE_GEOMETRY_QUATERNION_H

#include "core/types.h"

typedef struct Quaternion
{
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} Quaternion;

Quaternion quaternion_make(f32 x,
                           f32 y,
                           f32 z,
                           f32 w);

Quaternion quaternion_identity(void);

Quaternion quaternion_normalize(Quaternion value);

f32 quaternion_dot(Quaternion left,
                   Quaternion right);

Quaternion quaternion_negate(Quaternion value);

Quaternion quaternion_multiply(Quaternion left,
                               Quaternion right);

Quaternion quaternion_from_euler_radians(f32 pitch,
                                         f32 roll,
                                         f32 yaw);

Quaternion quaternion_from_euler_degrees(f32 pitch,
                                         f32 roll,
                                         f32 yaw);

#endif
