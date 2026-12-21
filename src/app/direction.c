// ============================================================================
// File:    src/app/direction.c
// Layer:   app
// Purpose: Definitions of the direction reference tables and helpers
//          declared in app/direction.h.
// ============================================================================

#include "app/direction.h"

#include <assert.h>

#include "app/constants.h"

// Unit step along each direction, as cell coordinate offsets. Rows are in Direction order.
const s32 DIRECTION_NORMAL[DIRECTION_COUNT][AXIS_COUNT] =
{
    { +1,  0,  0 },
    { -1,  0,  0 },
    {  0, +1,  0 },
    {  0, -1,  0 },
    {  0,  0, +1 },
    {  0,  0, -1 }
};

// The direction pointing the other way along the same axis. Rows are in Direction order.
const u8 DIRECTION_OPPOSITE[DIRECTION_COUNT] =
{
    DIRECTION_WEST,
    DIRECTION_EAST,
    DIRECTION_SOUTH,
    DIRECTION_NORTH,
    DIRECTION_DOWN,
    DIRECTION_UP
};

// Distance in the cell table between a cell and its neighbour in each direction: add the stride to
// a cell index to step once. Rows are in Direction order.
const s32 DIRECTION_STRIDE[DIRECTION_COUNT] =
{
    +WORLD_STRIDE_X,
    -WORLD_STRIDE_X,
    +WORLD_STRIDE_Y,
    -WORLD_STRIDE_Y,
    +WORLD_STRIDE_Z,
    -WORLD_STRIDE_Z
};

// Display name of each direction. Rows are in Direction order.
const char *const DIRECTION_NAME[DIRECTION_COUNT] =
{
    "East",
    "West",
    "North",
    "South",
    "Up",
    "Down"
};

// Extracts the lowest direction present in a direction mask, which must have at least one of the
// six bits set. Clearing that bit and calling again walks every direction of the mask in Direction
// order.
Direction
direction_from_mask(const u8 mask)
{
    assert((mask & DIRECTION_MASK_ALL) != 0);

    s32 direction_index;
    for (direction_index = 0; direction_index < DIRECTION_COUNT - 1; ++direction_index)
    {
        if ((mask & (1u << direction_index)) != 0)
        {
            break;
        }
    }

    return (Direction)direction_index;
}

// Converts a heading in degrees to a unit vector in the horizontal plane. A heading of 0 faces +X
// and 90 faces +Y.
Vec2
direction_from_angle(const f32 rotation_degrees)
{
    return vec2_make(
        f32_cos(f32_to_radians(rotation_degrees)),
        f32_sin(f32_to_radians(rotation_degrees))
    );
}

// Rotates a point about a pivot by the quarter turn that takes north to the given horizontal
// direction. North means no rotation, and a vertical direction returns the point unchanged.
IVec2
direction_rotate_point(const IVec2 point,
                       const IVec2 pivot,
                       const Direction direction)
{
    const IVec2 position = ivec2_subtract(point, pivot);

    switch (direction)
    {
        case DIRECTION_NORTH:
            return ivec2_add(pivot, ivec2_make(position.x, position.y));
        case DIRECTION_WEST:
            return ivec2_add(pivot, ivec2_make(-position.y, position.x));
        case DIRECTION_SOUTH:
            return ivec2_add(pivot, ivec2_make(-position.x, -position.y));
        case DIRECTION_EAST:
            return ivec2_add(pivot, ivec2_make(position.y, -position.x));
        default:
            assert(0 && "Invalid direction for rotation");
            return point;
    }
}
