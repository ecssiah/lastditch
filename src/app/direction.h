#ifndef APP_DIRECTION_H
#define APP_DIRECTION_H

#include "core/geometry.h"
#include "core/types.h"

typedef enum Direction
{
    DIRECTION_EAST,
    DIRECTION_WEST,
    DIRECTION_NORTH,
    DIRECTION_SOUTH,
    DIRECTION_UP,
    DIRECTION_DOWN,
    DIRECTION_COUNT
} Direction;

#define DIRECTION_MASK_NONE 0x00u
#define DIRECTION_MASK_ALL 0x3Fu

extern const s32 DIRECTION_NORMAL[DIRECTION_COUNT][AXIS_COUNT];

extern const u8 DIRECTION_OPPOSITE[DIRECTION_COUNT];

extern const s32 DIRECTION_STRIDE[DIRECTION_COUNT];

extern const char *const DIRECTION_NAME[DIRECTION_COUNT];

Direction direction_from_mask(u8 mask);

Vec2 direction_from_angle(f32 rotation_degrees);

IVec2 direction_rotate_point(IVec2 point,
                             IVec2 pivot,
                             Direction direction);

#endif
