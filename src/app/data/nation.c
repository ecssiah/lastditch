// ============================================================================
// File:    src/app/data/nation.c
// Layer:   app
// Purpose: The positions of each nation declared in app/data/nation.h, all
//          derived from NATION_DIRECTION.
// ============================================================================

#include "app/data/nation.h"

#include "app/data/constants.h"
#include "app/data/direction.h"

const NationType NATION_SPAWN_ORDER[NATION_TYPE_COUNT] =
{
    NATION_TYPE_WOLF,
    NATION_TYPE_EAGLE,
    NATION_TYPE_LION,
    NATION_TYPE_BEAR
};

// Documented in src/app/data/nation.h.
IVec3
nation_get_home(const NationType nation_type)
{
    const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation_type]];

    return ivec3_make(
        WORLD_CENTER_S32 + normal[AXIS_X] * NATION_HOME_OFFSET,
        WORLD_CENTER_S32 + normal[AXIS_Y] * NATION_HOME_OFFSET,
        ROOF_Z + 3
    );
}

// Documented in src/app/data/nation.h.
IBounds2
nation_get_layout_bounds(const NationType nation_type,
                         const s32 depth_min,
                         const s32 depth_max,
                         const s32 along_min,
                         const s32 along_max)
{
    const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation_type]];
    const s32 along_x = -normal[AXIS_Y];
    const s32 along_y = normal[AXIS_X];

    // These are cell boundaries, not cells, so two opposite corners rotate
    // exactly and the half-open rectangle between them keeps its size.
    const s32 first_x = WORLD_CENTER_S32 + normal[AXIS_X] * depth_min + along_x * along_min;
    const s32 first_y = WORLD_CENTER_S32 + normal[AXIS_Y] * depth_min + along_y * along_min;
    const s32 second_x = WORLD_CENTER_S32 + normal[AXIS_X] * depth_max + along_x * along_max;
    const s32 second_y = WORLD_CENTER_S32 + normal[AXIS_Y] * depth_max + along_y * along_max;

    return ibounds2_make(
        s32_min(first_x, second_x),
        s32_min(first_y, second_y),
        s32_max(first_x, second_x),
        s32_max(first_y, second_y)
    );
}

// Documented in src/app/data/nation.h.
IBounds2
nation_get_temple_bounds(const NationType nation_type)
{
    const s32 depth_max = TOWER_SIZE / 2 - TEMPLE_BORDER_OFFSET;

    return nation_get_layout_bounds(
        nation_type,
        depth_max - TEMPLE_SIZE_Y,
        depth_max,
        -TEMPLE_SIZE_X / 2,
        TEMPLE_SIZE_X / 2
    );
}

// Documented in src/app/data/nation.h.
IVec3
nation_get_storage_cell(const NationType nation_type)
{
    const IBounds2 cell = nation_get_layout_bounds(
        nation_type,
        NATION_STORAGE_DEPTH,
        NATION_STORAGE_DEPTH + 1,
        NATION_STORAGE_ALONG,
        NATION_STORAGE_ALONG + 1
    );

    return ivec3_make(cell.min.x, cell.min.y, ROOF_Z + 1);
}

// Documented in src/app/data/nation.h.
IVec3
nation_get_totem_cell(const NationType nation_type,
                      const s32 totem)
{
    // The cells -TOTEM_ALONG - 1 and TOTEM_ALONG lie the same distance either side
    // of the middle of the temple's front.
    const s32 along = totem == 0 ? -TOTEM_ALONG - 1 : TOTEM_ALONG;
    const IBounds2 cell = nation_get_layout_bounds(nation_type, TOTEM_DEPTH, TOTEM_DEPTH + 1, along, along + 1);

    return ivec3_make(cell.min.x, cell.min.y, ROOF_Z + 1);
}

// Documented in src/app/data/nation.h.
IBounds2
nation_get_platform_bounds(const NationType nation_type)
{
    return nation_get_layout_bounds(
        nation_type,
        TOWER_SIZE / 2,
        TOWER_SIZE / 2 + PLATFORM_SIZE_Y,
        -PLATFORM_SIZE_X / 2,
        PLATFORM_SIZE_X / 2
    );
}
