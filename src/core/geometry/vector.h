#ifndef CORE_GEOMETRY_VECTOR_H
#define CORE_GEOMETRY_VECTOR_H

#include "core/types.h"

typedef enum Axis
{
    AXIS_X,
    AXIS_Y,
    AXIS_Z,
    AXIS_COUNT
} Axis;

typedef struct Vec2
{
    f32 x;
    f32 y;
} Vec2;

typedef struct Vec3
{
    f32 x;
    f32 y;
    f32 z;
} Vec3;

typedef struct IVec2
{
    s32 x;
    s32 y;
} IVec2;

typedef struct IVec3
{
    s32 x;
    s32 y;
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
