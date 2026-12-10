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
IBounds2
nation_get_temple_floor_bounds(const NationType nation_type,
                               const s32 level)
{
    const s32 depth_max = TOWER_SIZE / 2 - TEMPLE_BORDER_OFFSET;
    const s32 inset = level * TEMPLE_FLOOR_INSET;

    return nation_get_layout_bounds(
        nation_type,
        depth_max - TEMPLE_SIZE_Y + inset,
        depth_max - inset,
        -TEMPLE_SIZE_X / 2 + inset,
        TEMPLE_SIZE_X / 2 - inset
    );
}

// Documented in src/app/data/nation.h.
void
nation_get_temple_ladder(const NationType nation_type,
                         const s32 level,
                         const s32 index,
                         s32 *x,
                         s32 *y,
                         u8 *direction)
{
    const s32 depth = TOWER_SIZE / 2 - TEMPLE_BORDER_OFFSET - TEMPLE_SIZE_Y / 2;
    const s32 offset = TEMPLE_LADDER_ALONG - level * TEMPLE_LADDER_ALONG_STEP;

    // The cells -offset - 1 and offset lie the same distance either side of the middle.
    const s32 along = index == 0 ? -offset - 1 : offset;
    const IBounds2 cell = nation_get_layout_bounds(nation_type, depth, depth + 1, along, along + 1);

    *x = cell.min.x;
    *y = cell.min.y;
    *direction = (u8)NATION_DIRECTION[nation_type];
}

// Documented in src/app/data/nation.h.
IBounds2
nation_get_yard_bounds(const NationType nation_type)
{
    const s32 half = YARD_PATH_CLEARANCE + STASH_COLUMN_COUNT / 2 * YARD_SPACING;

    return nation_get_layout_bounds(
        nation_type,
        YARD_BACK_DEPTH - (STASH_ROW_COUNT - 1) * YARD_SPACING,
        YARD_BACK_DEPTH + 1,
        -half,
        half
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
nation_get_plating_station_cell(const NationType nation_type)
{
    const IBounds2 cell = nation_get_layout_bounds(
        nation_type,
        PLATING_STATION_DEPTH,
        PLATING_STATION_DEPTH + 1,
        PLATING_STATION_ALONG,
        PLATING_STATION_ALONG + 1
    );

    return ivec3_make(cell.min.x, cell.min.y, ROOF_Z + 1);
}

// Documented in src/app/data/nation.h.
IBounds2
nation_get_plot_bounds(const NationType nation_type,
                       const s32 plot)
{
    // Plots lie two to a row, on either side of the temple, with the areas of the roof
    // that hold the temple between them.
    const s32 depth = (3 - plot % 2) * CONSTRUCTION_PLOT_SIZE;
    const s32 along = plot < CONSTRUCTION_PLOT_COUNT / 2 ? -2 * CONSTRUCTION_PLOT_SIZE : CONSTRUCTION_PLOT_SIZE;

    return nation_get_layout_bounds(nation_type, depth, depth + CONSTRUCTION_PLOT_SIZE, along, along + CONSTRUCTION_PLOT_SIZE);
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
