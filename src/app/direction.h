// ============================================================================
// File:    src/app/direction.h
// Layer:   app
// Purpose: The six axis-aligned directions of the voxel grid and the
//          reference tables that describe them. Everything that depends on
//          a direction (neighbour offsets, opposite faces, index strides) is
//          looked up in these tables rather than computed by branching.
// ============================================================================

#ifndef APP_DIRECTION_H
#define APP_DIRECTION_H

#include "core/geometry.h"
#include "core/types.h"

// The six directions of the voxel grid. It is the key of the direction reference tables and the bit
// position of a direction in a direction mask (bit n is set for direction n). The order is also the
// order of a block's six faces in BLOCK_FACE_TYPE.
typedef enum Direction
{
    // +X.
    DIRECTION_EAST,
    // -X.
    DIRECTION_WEST,
    // +Y.
    DIRECTION_NORTH,
    // -Y.
    DIRECTION_SOUTH,
    // +Z.
    DIRECTION_UP,
    // -Z.
    DIRECTION_DOWN,
    // Number of directions.
    DIRECTION_COUNT
} Direction;

// Values of a direction mask, a u8 with one bit per Direction.
// No direction.
#define DIRECTION_MASK_NONE 0x00u
// All six directions.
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
