// ============================================================================
// File:    src/app/construction.c
// Layer:   app
// Purpose: Implementation of the construction behavior declared in
//          app/construction.h, and the planning of the buildings themselves.
// ============================================================================

#include "app/construction.h"

#include <assert.h>
#include <string.h>

#include "app/constants.h"
#include "app/held_block.h"
#include "app/need.h"
#include "app/population.h"
#include "app/scavenge.h"
#include "app/task.h"
#include "app/trade.h"
#include "app/world.h"

#include "core/geometry.h"
#include "core/log.h"
#include "core/table.h"

// Documented in src/app/construction.h.
void
structure_table_init(StructureTable *table,
                     MemoryArena *arena,
                     const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->structure_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->nation_type = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->first_slice = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->slice_count = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->is_complete = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->kind = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->cluster = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->floor_number = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->top_min_x = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->top_min_y = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->top_max_x = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->top_max_y = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->parent = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->other = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->ladder_x = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->ladder_y = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->area_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->door_count = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->door_x = (s32 *)column_reserve(arena, sizeof(s32), capacity * STRUCTURE_DOOR_COUNT);
    table->door_y = (s32 *)column_reserve(arena, sizeof(s32), capacity * STRUCTURE_DOOR_COUNT);
    table->door_axis = (u8 *)column_reserve(arena, sizeof(u8), capacity * STRUCTURE_DOOR_COUNT);
    table->door_far_x = (s32 *)column_reserve(arena, sizeof(s32), capacity * STRUCTURE_DOOR_COUNT);
    table->door_far_y = (s32 *)column_reserve(arena, sizeof(s32), capacity * STRUCTURE_DOOR_COUNT);
    table->wall_block = (BlockType *)column_reserve(arena, sizeof(BlockType), capacity);
    table->base_block = (BlockType *)column_reserve(arena, sizeof(BlockType), capacity);
    table->floor_block = (BlockType *)column_reserve(arena, sizeof(BlockType), capacity);
    table->is_joined = (u8 *)column_reserve(arena, sizeof(u8), capacity);

    table->row_capacity = capacity;
}

// Documented in src/app/construction.h.
s32
structure_table_insert(StructureTable *table,
                       const NationType nation_type,
                       const s32 first_slice)
{
    const s32 row = table->row_count;

    table_require_room("structure", row + 1, table->row_capacity);

    table->structure_id[row] = sequence_next(&table->id_sequence);
    table->nation_type[row] = (u8)nation_type;
    table->first_slice[row] = first_slice;
    table->slice_count[row] = 0;
    table->is_complete[row] = 0;
    table->kind[row] = (u8)STRUCTURE_KIND_ROOM;
    table->cluster[row] = table->structure_id[row];
    table->floor_number[row] = ROOF_FLOOR_NUMBER;
    table->top_min_x[row] = 0;
    table->top_min_y[row] = 0;
    table->top_max_x[row] = 0;
    table->top_max_y[row] = 0;
    table->parent[row] = TABLE_ROW_NONE;
    table->other[row] = TABLE_ROW_NONE;
    table->ladder_x[row] = TABLE_ROW_NONE;
    table->ladder_y[row] = TABLE_ROW_NONE;
    table->area_id[row] = TABLE_ROW_NONE;
    table->door_count[row] = 0;
    table->wall_block[row] = (BlockType)BLOCK_TYPE_METAL1;
    table->base_block[row] = (BlockType)BLOCK_TYPE_METAL1;
    table->floor_block[row] = (BlockType)BLOCK_TYPE_METAL1;
    table->is_joined[row] = 0;

    for (s32 door = 0; door < STRUCTURE_DOOR_COUNT; ++door)
    {
        const s32 index = row * STRUCTURE_DOOR_COUNT + door;

        table->door_x[index] = 0;
        table->door_y[index] = 0;
        table->door_axis[index] = (u8)AXIS_X;
        table->door_far_x[index] = 0;
        table->door_far_y[index] = 0;
    }

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/construction.h.
void
structure_slice_table_init(StructureSliceTable *table,
                           MemoryArena *arena,
                           const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->structure = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->kind = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->x = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->y = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->z_min = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->height = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->stand_floor = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->stage = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->base_block = (BlockType *)column_reserve(arena, sizeof(BlockType), capacity);
    table->block_type = (BlockType *)column_reserve(arena, sizeof(BlockType), capacity);
    table->insignia_z = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->insignia_block = (BlockType *)column_reserve(arena, sizeof(BlockType), capacity);
    table->ladder_direction = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->is_post = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->window_part = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->is_built = (u8 *)column_reserve(arena, sizeof(u8), capacity);

    table->row_capacity = capacity;
}

// Documented in src/app/construction.h.
s32
structure_slice_table_insert(StructureSliceTable *table,
                             const s32 structure,
                             const SliceKind kind,
                             const IVec3 cell,
                             const s32 height,
                             const s32 stand_floor,
                             const u8 stage,
                             const BlockType base_block,
                             const BlockType block_type)
{
    const s32 row = table->row_count;

    table_require_room("structure slice", row + 1, table->row_capacity);

    table->structure[row] = structure;
    table->kind[row] = (u8)kind;
    table->x[row] = cell.x;
    table->y[row] = cell.y;
    table->z_min[row] = cell.z;
    table->height[row] = height;
    table->stand_floor[row] = stand_floor;
    table->stage[row] = stage;
    table->base_block[row] = base_block;
    table->block_type[row] = block_type;
    table->insignia_z[row] = TABLE_ROW_NONE;
    table->insignia_block[row] = (BlockType)BLOCK_TYPE_NONE;
    table->ladder_direction[row] = 0;
    table->is_post[row] = 0;
    table->window_part[row] = (u8)WINDOW_PART_NONE;
    table->is_built[row] = 0;

    table->row_count = row + 1;

    return row;
}

// ----------------------------------------------------------------------------
// Function: structure_grid_get_side_square
// Purpose:  Finds which square along one side of a floor a cell falls in.
// Params:   value - the cell
// Returns:  The square, from 0 to STRUCTURE_GRID_SIDE - 1.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
structure_grid_get_side_square(const s32 value)
{
    return s32_max(0, s32_min(value / STRUCTURE_GRID_SQUARE_CELLS, STRUCTURE_GRID_SIDE - 1));
}

// Documented in src/app/construction.h.
void
structure_grid_init(StructureGridIndex *index,
                    MemoryArena *arena,
                    const s32 capacity)
{
    index->first_row = (s32 *)column_reserve(arena, sizeof(s32), STRUCTURE_GRID_SQUARE_COUNT);
    index->next_row = (s32 *)column_reserve(arena, sizeof(s32), capacity);

    for (s32 square = 0; square < STRUCTURE_GRID_SQUARE_COUNT; ++square)
    {
        index->first_row[square] = TABLE_ROW_NONE;
    }
}

// Documented in src/app/construction.h.
void
structure_grid_add(StructureGridIndex *index,
                   const s32 row,
                   const IBounds2 bounds,
                   const s32 floor_number)
{
    if (
        bounds.max.x - bounds.min.x > STRUCTURE_GRID_REACH ||
        bounds.max.y - bounds.min.y > STRUCTURE_GRID_REACH ||
        floor_number < 0 ||
        floor_number >= FLOOR_COUNT
    )
    {
        LOG_FATAL("Project %d does not fit the structure grid", (int)row);
    }

    const s32 square =
        structure_grid_get_side_square(bounds.min.x) +
        structure_grid_get_side_square(bounds.min.y) * STRUCTURE_GRID_SIDE +
        floor_number * STRUCTURE_GRID_SIDE * STRUCTURE_GRID_SIDE;

    index->next_row[row] = index->first_row[square];
    index->first_row[square] = row;
}

// Documented in src/app/construction.h.
s32
structure_grid_find(const StructureGridIndex *index,
                    const s32 floor_number,
                    const IBounds2 bounds,
                    s32 *rows,
                    const s32 capacity)
{
    s32 count = 0;

    if (floor_number < 0 || floor_number >= FLOOR_COUNT)
    {
        return 0;
    }

    // A project overlapping the rectangle has its lower corner at most
    // STRUCTURE_GRID_REACH before it, and before its upper edge.
    const s32 square_x_min = structure_grid_get_side_square(bounds.min.x - STRUCTURE_GRID_REACH);
    const s32 square_x_max = structure_grid_get_side_square(bounds.max.x - 1);
    const s32 square_y_min = structure_grid_get_side_square(bounds.min.y - STRUCTURE_GRID_REACH);
    const s32 square_y_max = structure_grid_get_side_square(bounds.max.y - 1);

    for (s32 square_y = square_y_min; square_y <= square_y_max; ++square_y)
    {
        for (s32 square_x = square_x_min; square_x <= square_x_max; ++square_x)
        {
            const s32 square = (
                square_x +
                square_y * STRUCTURE_GRID_SIDE +
                floor_number * STRUCTURE_GRID_SIDE * STRUCTURE_GRID_SIDE
            );

            for (
                s32 row = index->first_row[square];
                row != TABLE_ROW_NONE;
                row = index->next_row[row]
            )
            {
                table_require_room("structure grid search", count + 1, capacity);

                // Kept in ascending order as it is listed.
                s32 at = count++;

                while (at > 0 && rows[at - 1] > row)
                {
                    rows[at] = rows[at - 1];
                    --at;
                }

                rows[at] = row;
            }
        }
    }

    return count;
}

// ----------------------------------------------------------------------------
// Constants: building plan
// Purpose:   The order in which a project goes up, and the limits of laying one
//            out. A room is made ready (a doorway cut into the room it is built on
//            to, the floor it reaches out over), then walled, then given its ladder,
//            then roofed, a block at a time. A hallway is made ready (doorways into
//            both rooms, its floor across the air) and then walled.
// ----------------------------------------------------------------------------
// How far an agent may stand from a wall, ladder or doorway it builds, along each axis.
#define PLAN_REACH 4
// Stage of the doorways cut and the floor laid before a project's walls.
#define PLAN_STAGE_PREPARE 0
// Stage of a project's walls.
#define PLAN_STAGE_WALLS 1
// Stage of a room's ladder up to its roof.
#define PLAN_STAGE_LADDER 2
// Stage of a room's roof.
#define PLAN_STAGE_ROOF 3
// Sides of a room: east, west, north, south.
#define PLAN_SIDE_COUNT 4
// Number of basic metal block types.
#define PLAN_METAL_COUNT 5
// Limit on the plating of a slice that lets any slice be chosen.
#define PLAN_PARTS_ANY 0x7FFFFFFF
// Most complete rooms a nation's agent weighs at once when it chooses what to build.
#define PLAN_ANCHOR_CAPACITY 512
// Kinds of growth a nation chooses between.
#define PLAN_GROWTH_COUNT 4

// ----------------------------------------------------------------------------
// Enum:    PlanGrowth
// Purpose: The ways a nation's buildings grow.
// ----------------------------------------------------------------------------
typedef enum PlanGrowth
{
    // A room on the roof, built on to a room there, with a door between them.
    PLAN_GROWTH_GROUND_ROOM,
    // A room on the roof of a room, reaching a little past its edges.
    PLAN_GROWTH_UPPER_ROOM,
    // A hallway between two rooms of one floor that face each other across a gap.
    PLAN_GROWTH_HALLWAY,
    // A room on the roof on its own, the start of a new building.
    PLAN_GROWTH_NEW_BUILDING
} PlanGrowth;

// ----------------------------------------------------------------------------
// Reference: PLAN_GROWTH_WEIGHT
// Purpose:   How likely a nation is to try each way of growing, once it has its
//            first rooms.
// Key:       PlanGrowth
// Order:     PlanGrowth order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const s32 PLAN_GROWTH_WEIGHT[PLAN_GROWTH_COUNT] =
{
    CONSTRUCTION_GROUND_ROOM_WEIGHT,
    CONSTRUCTION_UPPER_ROOM_WEIGHT,
    CONSTRUCTION_HALLWAY_WEIGHT,
    CONSTRUCTION_NEW_BUILDING_WEIGHT
};

// ----------------------------------------------------------------------------
// Record:  PlanDoor
// Purpose: A door of a project being laid out: its two cells in the wall, and the
//          link that joins it into the world.
// ----------------------------------------------------------------------------
typedef struct PlanDoor
{
    // First cell of the door in the wall along X.
    s32 x;

    // First cell of the door in the wall along Y.
    s32 y;

    // AXIS_X or AXIS_Y: the axis along which the wall runs; the door's two cells lie
    // along it.
    s32 axis;

    // Lower cell across the border at the door, along X.
    s32 link_x;

    // Lower cell across the border at the door, along Y.
    s32 link_y;

    // The cell just past the wall along X, in the area the door opens into.
    s32 far_x;

    // The cell just past the wall along Y.
    s32 far_y;
} PlanDoor;

// ----------------------------------------------------------------------------
// State:   PlanLayout
// Purpose: A project being laid out, before it becomes rows. Kept only while it is
//          checked and turned into rows.
// ----------------------------------------------------------------------------
typedef struct PlanLayout
{
    // StructureKind of the project.
    StructureKind kind;

    // Outer edge of the project, its walls included.
    IBounds2 bounds;

    // Floor it is walked on.
    s32 floor_number;

    // Building it belongs to; TABLE_ROW_NONE for a new one.
    s32 cluster;

    // Room it is built on to or starts from, or TABLE_ROW_NONE.
    s32 parent;

    // Room a hallway reaches, or TABLE_ROW_NONE.
    s32 other;

    // Doors of a room: its door out first, then the one into its parent, if any; or
    // the two ends of a hallway, at its parent first.
    PlanDoor door[STRUCTURE_DOOR_COUNT];

    // Number of doors.
    s32 door_count;

    // Doorways to cut into the walls of other rooms, a cell of wall each, in pairs.
    IVec2 opening[2 * CONSTRUCTION_DOOR_WIDTH];

    // Number of cells of doorway to cut.
    s32 opening_count;

    // Column of a room's ladder along X.
    s32 ladder_x;

    // Column of a room's ladder along Y.
    s32 ladder_y;

    // [FK -> Direction] Wall of its cell the ladder is mounted on.
    u8 ladder_direction;

    // AXIS_X or AXIS_Y: the axis a hallway runs along.
    s32 axis;

    // Non-zero when a hallway starts at its lower end along its axis.
    int starts_at_min;
} PlanLayout;

// ----------------------------------------------------------------------------
// Function: construction_get_bounds
// Purpose:  Gives the outer edge of a project.
// Params:   table - structure table
//           row   - row of the project
// Returns:  The bounds, walls included.
// Reads:    table.top_*
// Writes:   nothing
// ----------------------------------------------------------------------------
static IBounds2
construction_get_bounds(const StructureTable *table,
                        const s32 row)
{
    return ibounds2_make(
        table->top_min_x[row],
        table->top_min_y[row],
        table->top_max_x[row],
        table->top_max_y[row]
    );
}

// ----------------------------------------------------------------------------
// Function: construction_expand
// Purpose:  Grows a rectangle by a margin on every side.
// Params:   bounds - the rectangle
//           margin - cells to add on each side
// Returns:  The grown rectangle.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static IBounds2
construction_expand(const IBounds2 bounds,
                    const s32 margin)
{
    return ibounds2_make(
        bounds.min.x - margin,
        bounds.min.y - margin,
        bounds.max.x + margin,
        bounds.max.y + margin
    );
}

// ----------------------------------------------------------------------------
// Function: construction_contains
// Purpose:  Tests whether a rectangle contains a cell.
// Params:   bounds - the rectangle
//           x      - cell along X
//           y      - cell along Y
// Returns:  true when it does.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_contains(const IBounds2 bounds,
                      const s32 x,
                      const s32 y)
{
    return x >= bounds.min.x && x < bounds.max.x && y >= bounds.min.y && y < bounds.max.y;
}

// ----------------------------------------------------------------------------
// Function: construction_cell_is_reserved
// Purpose:  Tests whether a column of the roof is closed to a nation's buildings:
//           outside its own quarter of the roof or near another's, near the edge of
//           the tower or the elevator's shaft, on the path down the middle of its
//           quarter, or on or near its temple, its yard, its station, its store or its
//           totems.
// Params:   nation - nation building
//           x      - column along X
//           y      - column along Y
// Returns:  true when the nation may not build there.
// Reads:    NATION_DIRECTION, the nation's layout
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_cell_is_reserved(const NationType nation,
                              const s32 x,
                              const s32 y)
{
    const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation]];
    const s32 edge_min = TOWER_BORDER + CONSTRUCTION_EDGE_MARGIN;
    const s32 edge_max = TOWER_BORDER + TOWER_SIZE - CONSTRUCTION_EDGE_MARGIN;

    if (x < edge_min || y < edge_min || x >= edge_max || y >= edge_max)
    {
        return true;
    }

    // Twice the offset of the cell's middle from the world's, along the nation's
    // direction and across it.
    const s32 offset_x = 2 * x + 1 - 2 * WORLD_CENTER_S32;
    const s32 offset_y = 2 * y + 1 - 2 * WORLD_CENTER_S32;
    const s32 depth = offset_x * normal[AXIS_X] + offset_y * normal[AXIS_Y];
    const s32 along = offset_y * normal[AXIS_X] - offset_x * normal[AXIS_Y];
    const s32 along_abs = along < 0 ? -along : along;

    if (depth < 2 * CONSTRUCTION_DEPTH_MIN ||
        depth < along_abs + 2 * CONSTRUCTION_TERRITORY_MARGIN ||
        along_abs < ROOF_PATH_WIDTH)
    {
        return true;
    }

    const IVec3 station = nation_get_plating_station_cell(nation);
    const IVec3 storage = nation_get_storage_cell(nation);

    if (
        construction_contains(
            construction_expand(nation_get_temple_bounds(nation), CONSTRUCTION_GROUND_MARGIN),
            x,
            y
        ) ||
        construction_contains(
            construction_expand(nation_get_yard_bounds(nation), CONSTRUCTION_GROUND_MARGIN),
            x,
            y
        ) ||
        construction_contains(
            construction_expand(
                ibounds2_make(station.x, station.y, station.x + 1, station.y + 1),
                CONSTRUCTION_GROUND_MARGIN
            ),
            x,
            y
        ) ||
        construction_contains(
            construction_expand(
                ibounds2_make(storage.x, storage.y, storage.x + 1, storage.y + 1),
                CONSTRUCTION_GROUND_MARGIN
            ),
            x,
            y
        )
    )
    {
        return true;
    }

    for (s32 totem = 0; totem < TOTEM_COUNT; ++totem)
    {
        const IVec3 cell = nation_get_totem_cell(nation, totem);

        if (
            construction_contains(
                construction_expand(
                    ibounds2_make(cell.x, cell.y, cell.x + 1, cell.y + 1),
                    CONSTRUCTION_GROUND_MARGIN
                ),
                x,
                y
            )
        )
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_bounds_are_reserved
// Purpose:  Tests whether any column of a rectangle is closed to a nation.
// Params:   nation - nation building
//           bounds - the rectangle
// Returns:  true when any of it is.
// Reads:    see construction_cell_is_reserved
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_bounds_are_reserved(const NationType nation,
                                 const IBounds2 bounds)
{
    for (s32 y = bounds.min.y; y < bounds.max.y; ++y)
    {
        for (s32 x = bounds.min.x; x < bounds.max.x; ++x)
        {
            if (construction_cell_is_reserved(nation, x, y))
            {
                return true;
            }
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_find_structure
// Purpose:  Finds a project of any nation on a floor that overlaps a rectangle by
//           more than a touching edge.
// Params:   population   - population database
//           bounds       - the rectangle
//           floor_number - floor to look on
//           ignore_a     - row of a project to leave out, or TABLE_ROW_NONE
//           ignore_b     - row of another to leave out, or TABLE_ROW_NONE
// Returns:  The row of the project, or TABLE_ROW_NONE.
// Reads:    population.structure, population.structure_grid
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_find_structure(const Population *population,
                            const IBounds2 bounds,
                            const s32 floor_number,
                            const s32 ignore_a,
                            const s32 ignore_b)
{
    const StructureTable *table = &population->structure;
    s32 rows[STRUCTURE_CAPACITY];
    const s32 count = structure_grid_find(
        &population->structure_grid,
        floor_number,
        bounds,
        rows,
        STRUCTURE_CAPACITY
    );

    for (s32 index = 0; index < count; ++index)
    {
        const s32 row = rows[index];

        if (
            row != ignore_a &&
            row != ignore_b &&
            ibounds2_overlaps(construction_get_bounds(table, row), bounds)
        )
        {
            return row;
        }
    }

    return TABLE_ROW_NONE;
}

// ----------------------------------------------------------------------------
// Function: construction_cell_can_be_floored
// Purpose:  Tells whether floor may be laid in a column above the roof, for a project
//           reaching out past what it is built on: over the air, or over the finished
//           roof of a room. A hallway below has its ceiling lower than the floor above,
//           so nothing is laid over one, and nothing over a room still going up.
// Params:   world        - the world to read
//           population   - population database
//           x            - column along X
//           y            - column along Y
//           floor_number - floor the project is on
// Returns:  true when floor may be laid there.
// Reads:    world.area, population.structure
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_cell_can_be_floored(const World *world,
                                 const Population *population,
                                 const s32 x,
                                 const s32 y,
                                 const s32 floor_number)
{
    const StructureTable *table = &population->structure;
    const s32 below = construction_find_structure(
        population,
        ibounds2_make(x, y, x + 1, y + 1),
        floor_number - 1,
        TABLE_ROW_NONE,
        TABLE_ROW_NONE
    );
    const s32 area = world_find_area(world, x, y, floor_number);

    if (
        below != TABLE_ROW_NONE &&
        (table->kind[below] != (u8)STRUCTURE_KIND_ROOM || !table->is_complete[below])
    )
    {
        return false;
    }

    return area == TABLE_ROW_NONE || world->area.area_type[area] == AREA_TYPE_FREE;
}

// ----------------------------------------------------------------------------
// Function: construction_crown_is_clear
// Purpose:  Tests the gap every building keeps around itself, at every height, as the
//           crowns of trees do: nothing of another building may come within
//           CONSTRUCTION_CROWN_GAP of the rectangle. The buildings a hallway joins
//           are its own.
// Params:   population - population database
//           bounds     - the rectangle
//           cluster_a  - building it belongs to, or TABLE_ROW_NONE for a new one
//           cluster_b  - another building it belongs to, or TABLE_ROW_NONE
// Returns:  true when the gap is kept.
// Reads:    population.structure, population.structure_grid
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_crown_is_clear(const Population *population,
                            const IBounds2 bounds,
                            const s32 cluster_a,
                            const s32 cluster_b)
{
    const StructureTable *table = &population->structure;
    const IBounds2 crown = construction_expand(bounds, CONSTRUCTION_CROWN_GAP);
    s32 rows[STRUCTURE_CAPACITY];

    // The gap is kept on every floor.
    for (s32 floor_number = 0; floor_number < FLOOR_COUNT; ++floor_number)
    {
        const s32 count = structure_grid_find(
            &population->structure_grid,
            floor_number,
            crown,
            rows,
            STRUCTURE_CAPACITY
        );

        for (s32 index = 0; index < count; ++index)
        {
            const s32 row = rows[index];

            if (table->cluster[row] != cluster_a && table->cluster[row] != cluster_b &&
                ibounds2_overlaps(construction_get_bounds(table, row), crown))
            {
                return false;
            }
        }
    }

    return true;
}

// ----------------------------------------------------------------------------
// Function: construction_cell_is_landing
// Purpose:  Tests whether a ladder from the floor below comes up in a column.
// Params:   world        - the world to read
//           x            - column along X
//           y            - column along Y
//           floor_number - floor it would come up on
// Returns:  true when one does.
// Reads:    world.area, world.area_floor_index, world.link, world.area_link_index
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_cell_is_landing(const World *world,
                             const s32 x,
                             const s32 y,
                             const s32 floor_number)
{
    const LinkTable *link = &world->link;
    const s32 area_row = world_find_area(world, x, y, floor_number);

    if (area_row == TABLE_ROW_NONE)
    {
        return false;
    }

    // A ladder comes up in the area holding its top, as one of that area's links.
    s32 count = 0;
    const s32 *rows = area_link_index_get_rows(
        &world->area_link_index,
        &world->area,
        link,
        area_row,
        &count
    );

    for (s32 index = 0; index < count; ++index)
    {
        const s32 row = rows[index];

        if (
            link->link_type[row] == LINK_TYPE_VERTICAL &&
            link->position[AXIS_X][row] == x &&
            link->position[AXIS_Y][row] == y &&
            link->area_2_id[row] == world->area.area_id[area_row]
        )
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_count_reachable
// Purpose:  Counts the standable columns of a floor, inside a window, that can be
//           walked to from a set of starting columns without passing through a
//           rectangle. On the roof the start is the elevator's rim; higher up it is
//           every column a ladder comes up in, and only open areas count as floor.
// Params:   world           - the world to read
//           window          - columns the walk keeps to
//           floor_number    - floor to walk
//           blocked         - rectangle that cannot be walked through
//           counted         - rectangle whose reached columns are counted apart
//           counted_reached - receives the number of columns reached in it
// Returns:  The number of columns reached.
// Reads:    world.cell.block_type, world.area, world.area_floor_index, world.link,
//           world.area_link_index
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_count_reachable(const World *world,
                             const IBounds2 window,
                             const s32 floor_number,
                             const IBounds2 blocked,
                             const IBounds2 counted,
                             s32 *counted_reached)
{
    static u8 seen[WORLD_SIZE_IN_CELLS][WORLD_SIZE_IN_CELLS];
    static s32 queue[WORLD_AREA_IN_CELLS];
    const int is_roof = floor_number == ROOF_FLOOR_NUMBER;
    s32 head = 0;
    s32 tail = 0;

    for (s32 y = window.min.y; y < window.max.y; ++y)
    {
        memset(&seen[y][window.min.x], 0, (size_t)(window.max.x - window.min.x));
    }

    // A column counts as floor here when it can be stood on and, above the roof, lies in
    // an open area: a room's inside is reached through its doors, not across its roof.
    #define CONSTRUCTION_IS_FLOOR(cx, cy) \
        ( \
            construction_contains(window, (cx), (cy)) && \
            !construction_contains(blocked, (cx), (cy)) && \
            world_is_standable(world, (cx), (cy), floor_number) && \
            ( \
                is_roof || \
                ( \
                    world_find_area(world, (cx), (cy), floor_number) != TABLE_ROW_NONE && \
                    world->area.area_type[world_find_area(world, (cx), (cy), floor_number)] == \
                        AREA_TYPE_FREE \
                ) \
            ) \
        )

    if (is_roof)
    {
        const IVec2 rim = world_get_elevator_rim(0);

        if (CONSTRUCTION_IS_FLOOR(rim.x, rim.y))
        {
            seen[rim.y][rim.x] = 1;
            queue[tail++] = rim.y * WORLD_SIZE_IN_CELLS + rim.x;
        }
    }
    else
    {
        // The ladders that come up in the window: links of the areas the window
        // overlaps, each coming up in the area holding its top.
        static s32 area_rows[AREA_CAPACITY];
        const s32 area_count = area_floor_index_find_overlapping(
            &world->area_floor_index,
            &world->area,
            window,
            floor_number,
            area_rows,
            AREA_CAPACITY
        );

        for (s32 area_index = 0; area_index < area_count; ++area_index)
        {
            s32 link_count = 0;
            const s32 *link_rows = area_link_index_get_rows(
                &world->area_link_index,
                &world->area,
                &world->link,
                area_rows[area_index],
                &link_count
            );

            for (s32 link_index = 0; link_index < link_count; ++link_index)
            {
                const s32 row = link_rows[link_index];
                const s32 x = world->link.position[AXIS_X][row];
                const s32 y = world->link.position[AXIS_Y][row];

                if (world->link.link_type[row] == LINK_TYPE_VERTICAL &&
                    world->link.area_2_id[row] == world->area.area_id[area_rows[area_index]] &&
                    CONSTRUCTION_IS_FLOOR(x, y) && !seen[y][x])
                {
                    seen[y][x] = 1;
                    queue[tail++] = y * WORLD_SIZE_IN_CELLS + x;
                }
            }
        }
    }

    while (head < tail)
    {
        const s32 here = queue[head++];
        const s32 x = here % WORLD_SIZE_IN_CELLS;
        const s32 y = here / WORLD_SIZE_IN_CELLS;

        for (s32 direction = 0; direction < DIRECTION_UP; ++direction)
        {
            const s32 next_x = x + DIRECTION_NORMAL[direction][AXIS_X];
            const s32 next_y = y + DIRECTION_NORMAL[direction][AXIS_Y];

            if (CONSTRUCTION_IS_FLOOR(next_x, next_y) && !seen[next_y][next_x])
            {
                seen[next_y][next_x] = 1;
                queue[tail++] = next_y * WORLD_SIZE_IN_CELLS + next_x;
            }
        }
    }

    #undef CONSTRUCTION_IS_FLOOR

    *counted_reached = 0;

    for (s32 y = counted.min.y; y < counted.max.y; ++y)
    {
        for (s32 x = counted.min.x; x < counted.max.x; ++x)
        {
            *counted_reached += construction_contains(window, x, y) && seen[y][x];
        }
    }

    return tail;
}

// ----------------------------------------------------------------------------
// Function: construction_keeps_floor_connected
// Purpose:  Tests that a project would cut no part of its floor off: every column
//           that can be walked to now, but for its own, can be walked to once it
//           stands. On the roof the whole roof is tested; higher up, the roofs around
//           it that ladders reach.
// Params:   world        - the world to read
//           bounds       - the project, walls included
//           floor_number - floor it stands on
// Returns:  true when nothing would be cut off.
// Reads:    see construction_count_reachable
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_keeps_floor_connected(const World *world,
                                   const IBounds2 bounds,
                                   const s32 floor_number)
{
    const IBounds2 none = ibounds2_make(0, 0, 0, 0);
    const IBounds2 window = floor_number == ROOF_FLOOR_NUMBER
        ? ibounds2_make(
              TOWER_BORDER,
              TOWER_BORDER,
              TOWER_BORDER + TOWER_SIZE,
              TOWER_BORDER + TOWER_SIZE
          )
        : ibounds2_make(
              s32_max(0, bounds.min.x - CONSTRUCTION_CONNECT_WINDOW),
              s32_max(0, bounds.min.y - CONSTRUCTION_CONNECT_WINDOW),
              s32_min(WORLD_SIZE_IN_CELLS, bounds.max.x + CONSTRUCTION_CONNECT_WINDOW),
              s32_min(WORLD_SIZE_IN_CELLS, bounds.max.y + CONSTRUCTION_CONNECT_WINDOW)
          );

    s32 inside = 0;
    s32 unused = 0;
    const s32 before = construction_count_reachable(
        world,
        window,
        floor_number,
        none,
        bounds,
        &inside
    );

    // What was reachable inside the project's own bounds is lost to it; nothing else may be.
    return (
        construction_count_reachable(world, window, floor_number, bounds, none, &unused) ==
        before - inside
    );
}

// ----------------------------------------------------------------------------
// Function: construction_make_door
// Purpose:  Lays out a door in one side of a room: its two cells in the wall, and the
//           link that joins it to what lies beyond.
// Params:   bounds - the room, walls included
//           side   - 0 east, 1 west, 2 north, 3 south
//           along  - first cell of the door along the wall
// Returns:  The door.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static PlanDoor
construction_make_door(const IBounds2 bounds,
                       const s32 side,
                       const s32 along)
{
    PlanDoor door;

    if (side < 2)
    {
        const s32 wall = side == 0 ? bounds.max.x - 1 : bounds.min.x;

        door.axis = AXIS_Y;
        door.x = wall;
        door.y = along;
        door.link_x = side == 0 ? wall : wall - 1;
        door.link_y = along;
        door.far_x = side == 0 ? wall + 1 : wall - 1;
        door.far_y = along;
    }
    else
    {
        const s32 wall = side == 2 ? bounds.max.y - 1 : bounds.min.y;

        door.axis = AXIS_X;
        door.x = along;
        door.y = wall;
        door.link_x = along;
        door.link_y = side == 2 ? wall : wall - 1;
        door.far_x = along;
        door.far_y = side == 2 ? wall + 1 : wall - 1;
    }

    return door;
}

// ----------------------------------------------------------------------------
// Function: construction_door_opens_on_floor
// Purpose:  Tests that what lies past a door is open floor of the area it is to open
//           into: the two columns beyond its first cell and beyond its second can be
//           stood on, lie in one open area, the same for all of them, and in nothing
//           built or being built.
// Params:   world      - the world to read
//           population - population database
//           door       - the door
//           floor      - floor of the door
// Returns:  true when it does.
// Reads:    world.cell.block_type, world.area, population.structure
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_door_opens_on_floor(const World *world,
                                 const Population *population,
                                 const PlanDoor *door,
                                 const s32 floor)
{
    const s32 step_x = door->far_x == door->x ? 0 : (door->far_x > door->x ? 1 : -1);
    const s32 step_y = door->far_y == door->y ? 0 : (door->far_y > door->y ? 1 : -1);
    const s32 beyond = world_find_area(world, door->far_x, door->far_y, floor);

    for (s32 width = 0; width < CONSTRUCTION_DOOR_WIDTH; ++width)
    {
        for (s32 depth = 1; depth <= 2; ++depth)
        {
            const s32 x = door->x + (door->axis == AXIS_X ? width : 0) + step_x * depth;
            const s32 y = door->y + (door->axis == AXIS_Y ? width : 0) + step_y * depth;
            const s32 area = world_find_area(world, x, y, floor);

            if (
                !world_is_standable(world, x, y, floor) ||
                area == TABLE_ROW_NONE ||
                area != beyond ||
                world->area.area_type[area] != AREA_TYPE_FREE ||
                construction_find_structure(
                    population,
                    ibounds2_make(x, y, x + 1, y + 1),
                    floor,
                    TABLE_ROW_NONE,
                    TABLE_ROW_NONE
                ) !=
                TABLE_ROW_NONE
            )
            {
                return false;
            }
        }
    }

    return true;
}

// ----------------------------------------------------------------------------
// Function: construction_cell_is_door
// Purpose:  Tests whether a cell of wall is one of a layout's doors.
// Params:   layout - the layout
//           x      - cell along X
//           y      - cell along Y
// Returns:  true when it is.
// Reads:    layout.door
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_cell_is_door(const PlanLayout *layout,
                          const s32 x,
                          const s32 y)
{
    for (s32 row = 0; row < layout->door_count; ++row)
    {
        const PlanDoor *door = &layout->door[row];

        for (s32 width = 0; width < CONSTRUCTION_DOOR_WIDTH; ++width)
        {
            if (
                door->x + (door->axis == AXIS_X ? width : 0) == x &&
                door->y + (door->axis == AXIS_Y ? width : 0) == y
            )
            {
                return true;
            }
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_choose_ladder
// Purpose:  Places a room's ladder in a corner of its inside, against its west or east
//           wall, clear of where any of its doors is walked through.
// Params:   layout     - the room; its ladder is set
//           population - source of random numbers
// Returns:  nothing
// Reads:    layout.bounds
// Writes:   layout.ladder_*, population.random
// ----------------------------------------------------------------------------
static void
construction_choose_ladder(PlanLayout *layout,
                           Population *population)
{
    const IBounds2 b = layout->bounds;
    const s32 corner = random_uniform_s32(&population->random, 0, 3);
    const int is_east = corner % 2 == 1;
    const int is_north = corner >= 2;

    // Doors keep two cells from a room's corners, so its corners are never in their way.
    layout->ladder_x = is_east ? b.max.x - 2 : b.min.x + 1;
    layout->ladder_y = is_north ? b.max.y - 2 : b.min.y + 1;
    layout->ladder_direction = (u8)(is_east ? DIRECTION_EAST : DIRECTION_WEST);
}

// ----------------------------------------------------------------------------
// Function: construction_cells_are_clear
// Purpose:  Tests that nothing stands in a rectangle on a floor, from the layer above
//           its slab up to the slab of the floor above.
// Params:   world        - the world to read
//           bounds       - the rectangle
//           floor_number - floor to test
// Returns:  true when every cell is empty.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_cells_are_clear(const World *world,
                             const IBounds2 bounds,
                             const s32 floor_number)
{
    const s32 base = world_get_height(floor_number);

    for (s32 y = bounds.min.y; y < bounds.max.y; ++y)
    {
        for (s32 x = bounds.min.x; x < bounds.max.x; ++x)
        {
            for (s32 z = base + 1; z <= base + FLOOR_HEIGHT; ++z)
            {
                if (world_is_solid(world, x, y, z))
                {
                    return false;
                }
            }
        }
    }

    return true;
}

// ----------------------------------------------------------------------------
// Function: construction_cells_avoid_crossings
// Purpose:  Tests that no column of a rectangle lies on a crossing between areas of its
//           floor, a door, or where a ladder comes up.
// Params:   world        - the world to read
//           bounds       - the rectangle
//           floor_number - floor to test
// Returns:  true when none does.
// Reads:    world.link, world.area
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_cells_avoid_crossings(const World *world,
                                   const IBounds2 bounds,
                                   const s32 floor_number)
{
    for (s32 y = bounds.min.y; y < bounds.max.y; ++y)
    {
        for (s32 x = bounds.min.x; x < bounds.max.x; ++x)
        {
            if (
                world_is_on_crossing(world, x, y, floor_number) ||
                construction_cell_is_landing(world, x, y, floor_number)
            )
            {
                return false;
            }
        }
    }

    return true;
}

// ----------------------------------------------------------------------------
// Function: construction_room_is_clear_above
// Purpose:  Tests that a room's roof would have room: nothing is built or being built
//           over it on the floor above.
// Params:   population   - population database
//           bounds       - the room
//           floor_number - floor it stands on
// Returns:  true when its roof is clear.
// Reads:    population.structure
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_room_is_clear_above(const Population *population,
                                 const IBounds2 bounds,
                                 const s32 floor_number)
{
    return (
        construction_find_structure(
            population,
            bounds,
            floor_number + 1,
            TABLE_ROW_NONE,
            TABLE_ROW_NONE
        ) ==
        TABLE_ROW_NONE
    );
}

// ----------------------------------------------------------------------------
// Function: construction_wall_cell_is_plain
// Purpose:  Tests whether a cell of a finished room's wall is plain wall, from its floor
//           to the floor above, that a doorway can be cut into: no door is in it, it
//           shows no insignia, and no window is in it or beside it, so that a doorway
//           never runs into a window.
// Params:   population - population database
//           room       - row of the room
//           x          - cell along X
//           y          - cell along Y
// Returns:  true when it is.
// Reads:    population.structure, population.structure_slice
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_wall_cell_is_plain(const Population *population,
                                const s32 room,
                                const s32 x,
                                const s32 y)
{
    const StructureTable *table = &population->structure;
    const StructureSliceTable *slice = &population->structure_slice;
    const s32 base_z = world_get_height(table->floor_number[room]);

    for (
        s32 row = table->first_slice[room];
        row < table->first_slice[room] + table->slice_count[room];
        ++row
    )
    {
        const s32 distance = (
            s32_max(slice->x[row] - x, x - slice->x[row]) +
            s32_max(slice->y[row] - y, y - slice->y[row])
        );

        if (
            slice->kind[row] == SLICE_KIND_WALL &&
            slice->window_part[row] != WINDOW_PART_NONE &&
            distance <= 1
        )
        {
            return false;
        }
    }

    for (
        s32 row = table->first_slice[room];
        row < table->first_slice[room] + table->slice_count[room];
        ++row
    )
    {
        if (slice->kind[row] == SLICE_KIND_WALL && slice->x[row] == x && slice->y[row] == y)
        {
            return slice->z_min[row] == base_z + 1 && slice->insignia_z[row] == TABLE_ROW_NONE;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_try_ground_room
// Purpose:  Tries to lay out a room on the roof built on to a room there, on one of its
//           sides, sharing a stretch of wall long enough for a door with a cell of wall
//           to either side, with a door out on its far side. Some are wings instead,
//           standing a short gap apart, facing the parent along a stretch long enough
//           for a hallway, with only their door out.
// Params:   world      - the world to read
//           population - population database
//           nation     - nation building
//           parent     - row of the room it is built on to
//           layout     - receives the layout
// Returns:  true when it fits.
// Reads:    world, population.structure
// Writes:   layout, population.random
// ----------------------------------------------------------------------------
static int
construction_try_ground_room(const World *world,
                             Population *population,
                             const NationType nation,
                             const s32 parent,
                             PlanLayout *layout)
{
    Random *random = &population->random;
    const StructureTable *table = &population->structure;
    const IBounds2 p = construction_get_bounds(table, parent);
    const s32 side = random_uniform_s32(random, 0, PLAN_SIDE_COUNT - 1);
    const s32 size_x = random_uniform_s32(
        random,
        CONSTRUCTION_ROOM_MIN,
        CONSTRUCTION_ROOM_MAX_SIZE
    );
    const s32 size_y = random_uniform_s32(
        random,
        CONSTRUCTION_ROOM_MIN,
        CONSTRUCTION_ROOM_MAX_SIZE
    );
    const s32 floor = table->floor_number[parent];
    IBounds2 b;

    // Most rooms are built against their parent, with a door between them. Some stand a
    // short gap apart from it instead, a wing of the same building, facing it along a
    // stretch that a hallway can later join them across.
    const int is_wing = random_uniform_s32(random, 0, 99) < CONSTRUCTION_WING_PERCENT;
    const s32 gap = is_wing
        ? random_uniform_s32(random, CONSTRUCTION_DOOR_DEPTH, CONSTRUCTION_WING_GAP_MAX)
        : 0;

    // The new room slides along the side it is built on, keeping a stretch of shared wall
    // that a door and a cell of wall either side of it fit into, or that a hallway does.
    const s32 span = s32_max(CONSTRUCTION_DOOR_WIDTH + 4, CONSTRUCTION_HALLWAY_WIDTH + 2);

    if (side < 2)
    {
        const s32 min_y = random_uniform_s32(random, p.min.y - size_y + span, p.max.y - span);
        const s32 min_x = side == 0 ? p.max.x + gap : p.min.x - size_x - gap;

        b = ibounds2_make(min_x, min_y, min_x + size_x, min_y + size_y);
    }
    else
    {
        const s32 min_x = random_uniform_s32(random, p.min.x - size_x + span, p.max.x - span);
        const s32 min_y = side == 2 ? p.max.y + gap : p.min.y - size_y - gap;

        b = ibounds2_make(min_x, min_y, min_x + size_x, min_y + size_y);
    }

    const s32 shared_min = side < 2 ? s32_max(b.min.y, p.min.y) + 2 : s32_max(b.min.x, p.min.x) + 2;
    const s32 shared_max = side < 2
        ? s32_min(b.max.y, p.max.y) - 2 - CONSTRUCTION_DOOR_WIDTH
        : s32_min(b.max.x, p.max.x) - 2 - CONSTRUCTION_DOOR_WIDTH;

    if (shared_max < shared_min)
    {
        return false;
    }

    memset(layout, 0, sizeof(*layout));

    layout->kind = STRUCTURE_KIND_ROOM;
    layout->bounds = b;
    layout->floor_number = floor;
    layout->cluster = table->cluster[parent];
    layout->parent = parent;
    layout->other = TABLE_ROW_NONE;

    // The door out is on the side facing away from the parent.
    const s32 out_side = side ^ 1;
    const s32 out_min = side < 2 ? b.min.y + 2 : b.min.x + 2;
    const s32 out_max = side < 2
        ? b.max.y - 2 - CONSTRUCTION_DOOR_WIDTH
        : b.max.x - 2 - CONSTRUCTION_DOOR_WIDTH;

    layout->door[0] = construction_make_door(b, side, random_uniform_s32(random, out_min, out_max));
    layout->door[1] = construction_make_door(
        b,
        out_side,
        random_uniform_s32(random, shared_min, shared_max)
    );
    layout->door_count = is_wing ? 1 : 2;

    if (is_wing)
    {
        layout->parent = TABLE_ROW_NONE;
    }

    // The parent's wall facing the new room's door is cut through as well.
    const PlanDoor *inner = &layout->door[1];

    for (s32 width = 0; width < CONSTRUCTION_DOOR_WIDTH && !is_wing; ++width)
    {
        const s32 x = inner->axis == AXIS_X
            ? inner->x + width
            : (side == 0 ? b.min.x - 1 : b.max.x);
        const s32 y = inner->axis == AXIS_Y
            ? inner->y + width
            : (side == 2 ? b.min.y - 1 : b.max.y);

        layout->opening[layout->opening_count++] = ivec2_make(x, y);

        // The parent's ladder is never in the doorway's way, and the wall cut into is
        // plain wall.
        if ((x + (side == 0 ? -1 : side == 1 ? 1 : 0) == table->ladder_x[parent] &&
             y + (side == 2 ? -1 : side == 3 ? 1 : 0) == table->ladder_y[parent]) ||
            !construction_wall_cell_is_plain(population, parent, x, y))
        {
            return false;
        }
    }

    construction_choose_ladder(layout, population);

    return (
        !construction_bounds_are_reserved(nation, b) &&
        construction_find_structure(
            population,
            b,
            floor,
            TABLE_ROW_NONE,
            TABLE_ROW_NONE
        ) == TABLE_ROW_NONE &&
        construction_room_is_clear_above(population, b, floor) &&
        construction_crown_is_clear(population, b, layout->cluster, TABLE_ROW_NONE) &&
        construction_cells_are_clear(world, b, floor) &&
        construction_cells_avoid_crossings(world, b, floor) &&
        construction_door_opens_on_floor(world, population, &layout->door[0], floor) &&
        construction_keeps_floor_connected(world, b, floor)
    );
}

// ----------------------------------------------------------------------------
// Function: construction_try_new_building
// Purpose:  Tries to lay out a room on the roof on its own, somewhere in the nation's
//           quarter, the start of a new building.
// Params:   world      - the world to read
//           population - population database
//           nation     - nation building
//           layout     - receives the layout
// Returns:  true when it fits.
// Reads:    world, population.structure
// Writes:   layout, population.random
// ----------------------------------------------------------------------------
static int
construction_try_new_building(const World *world,
                              Population *population,
                              const NationType nation,
                              PlanLayout *layout)
{
    Random *random = &population->random;
    const s32 size_x = random_uniform_s32(
        random,
        CONSTRUCTION_ROOM_MIN,
        CONSTRUCTION_ROOM_MAX_SIZE
    );
    const s32 size_y = random_uniform_s32(
        random,
        CONSTRUCTION_ROOM_MIN,
        CONSTRUCTION_ROOM_MAX_SIZE
    );
    const s32 depth = random_uniform_s32(
        random,
        CONSTRUCTION_DEPTH_MIN,
        TOWER_SIZE / 2 - CONSTRUCTION_EDGE_MARGIN - CONSTRUCTION_ROOM_MAX_SIZE
    );
    const s32 along = random_uniform_s32(random, -depth, depth);
    const IBounds2 cell = nation_get_layout_bounds(nation, depth, depth + 1, along, along + 1);
    const IBounds2 b = ibounds2_make(
        cell.min.x,
        cell.min.y,
        cell.min.x + size_x,
        cell.min.y + size_y
    );
    const s32 side = random_uniform_s32(random, 0, PLAN_SIDE_COUNT - 1);
    const s32 door_min = side < 2 ? b.min.y + 2 : b.min.x + 2;
    const s32 door_max = side < 2
        ? b.max.y - 2 - CONSTRUCTION_DOOR_WIDTH
        : b.max.x - 2 - CONSTRUCTION_DOOR_WIDTH;

    memset(layout, 0, sizeof(*layout));

    layout->kind = STRUCTURE_KIND_ROOM;
    layout->bounds = b;
    layout->floor_number = ROOF_FLOOR_NUMBER;
    layout->cluster = TABLE_ROW_NONE;
    layout->parent = TABLE_ROW_NONE;
    layout->other = TABLE_ROW_NONE;
    layout->door[0] = construction_make_door(
        b,
        side,
        random_uniform_s32(random, door_min, door_max)
    );
    layout->door_count = 1;

    construction_choose_ladder(layout, population);

    return (
        !construction_bounds_are_reserved(nation, b) &&
        construction_find_structure(
            population,
            b,
            ROOF_FLOOR_NUMBER,
            TABLE_ROW_NONE,
            TABLE_ROW_NONE
        ) ==
        TABLE_ROW_NONE &&
        construction_room_is_clear_above(population, b, ROOF_FLOOR_NUMBER) &&
        construction_crown_is_clear(population, b, TABLE_ROW_NONE, TABLE_ROW_NONE) &&
        construction_cells_are_clear(world, b, ROOF_FLOOR_NUMBER) &&
        construction_cells_avoid_crossings(world, b, ROOF_FLOOR_NUMBER) &&
        construction_door_opens_on_floor(world, population, &layout->door[0], ROOF_FLOOR_NUMBER) &&
        construction_keeps_floor_connected(world, b, ROOF_FLOOR_NUMBER)
    );
}

// ----------------------------------------------------------------------------
// Function: construction_try_upper_room
// Purpose:  Tries to lay out a room on the roof of a room, keeping to the floor plan
//           below as a building does. Most often it covers the room below exactly,
//           and is reached by the ladder that comes up from it. Sometimes it stops
//           short of one side, leaving a patio along that side with a door out on to
//           it. Rarely it reaches out past one side, over the air. Its own ladder goes
//           on up from the column the ladder from below comes up in whenever that
//           column still stands against a west or east wall of it.
// Params:   world      - the world to read
//           population - population database
//           nation     - nation building
//           base       - row of the room it is built on
//           layout     - receives the layout
// Returns:  true when it fits.
// Reads:    world, population.structure
// Writes:   layout, population.random
// ----------------------------------------------------------------------------
static int
construction_try_upper_room(const World *world,
                            Population *population,
                            const NationType nation,
                            const s32 base,
                            PlanLayout *layout)
{
    Random *random = &population->random;
    const StructureTable *table = &population->structure;
    const IBounds2 below = construction_get_bounds(table, base);
    const s32 floor = table->floor_number[base] + 1;
    const s32 choice = random_uniform_s32(random, 0, 99);
    const s32 side = random_uniform_s32(random, 0, PLAN_SIDE_COUNT - 1);
    const int is_patio = (
        choice >= CONSTRUCTION_UPPER_SAME_PERCENT &&
        choice < 100 - CONSTRUCTION_UPPER_EXTEND_PERCENT
    );
    const int is_extension = choice >= 100 - CONSTRUCTION_UPPER_EXTEND_PERCENT;
    const s32 shift = is_patio
        ? -random_uniform_s32(random, CONSTRUCTION_DOOR_DEPTH, CONSTRUCTION_PATIO_DEPTH_MAX)
        : is_extension ? random_uniform_s32(random, 1, CONSTRUCTION_OVERHANG) : 0;
    IBounds2 b = below;

    if (floor >= ROOF_FLOOR_NUMBER + CONSTRUCTION_STOREY_MAX)
    {
        return false;
    }

    // One side moves, out or in; the others keep to the room below.
    if (side == 0)
    {
        b.max.x += shift;
    }
    else if (side == 1)
    {
        b.min.x -= shift;
    }
    else if (side == 2)
    {
        b.max.y += shift;
    }
    else
    {
        b.min.y -= shift;
    }

    const IVec2 size = ibounds2_size(b);

    if (
        size.x < CONSTRUCTION_ROOM_MIN ||
        size.y < CONSTRUCTION_ROOM_MIN ||
        size.x > CONSTRUCTION_ROOM_MAX_SIZE + CONSTRUCTION_OVERHANG ||
        size.y > CONSTRUCTION_ROOM_MAX_SIZE + CONSTRUCTION_OVERHANG
    )
    {
        return false;
    }

    // The ladder from the room below comes up inside the new room, or on the patio; never
    // in its walls.
    const s32 landing_x = table->ladder_x[base];
    const s32 landing_y = table->ladder_y[base];
    const int lands_inside = (
        landing_x > b.min.x &&
        landing_x < b.max.x - 1 &&
        landing_y > b.min.y &&
        landing_y < b.max.y - 1
    );

    if (!lands_inside && construction_contains(b, landing_x, landing_y))
    {
        return false;
    }

    // Past the room below, the floor is laid out over the air, where nothing may be, or
    // over the finished roof of a room beside it, never over a hallway.
    for (s32 y = b.min.y; y < b.max.y; ++y)
    {
        for (s32 x = b.min.x; x < b.max.x; ++x)
        {
            if (construction_contains(below, x, y))
            {
                continue;
            }

            if (
                !construction_cell_can_be_floored(world, population, x, y, floor) ||
                world_is_on_crossing(world, x, y, floor) ||
                construction_cell_is_landing(world, x, y, floor)
            )
            {
                return false;
            }
        }
    }

    memset(layout, 0, sizeof(*layout));

    layout->kind = STRUCTURE_KIND_ROOM;
    layout->bounds = b;
    layout->floor_number = floor;
    layout->cluster = table->cluster[base];
    layout->parent = TABLE_ROW_NONE;
    layout->other = TABLE_ROW_NONE;
    layout->door_count = 0;

    // A patio is reached through a door out on to it, from the new room or, when the
    // ladder comes up on the patio, into it.
    if (is_patio)
    {
        const s32 door_min = side < 2 ? b.min.y + 2 : b.min.x + 2;
        const s32 door_max = side < 2
            ? b.max.y - 2 - CONSTRUCTION_DOOR_WIDTH
            : b.max.x - 2 - CONSTRUCTION_DOOR_WIDTH;
        const s32 door_first = door_max >= door_min
            ? random_uniform_s32(random, door_min, door_max)
            : door_min;

        for (s32 turn = 0; turn <= door_max - door_min && layout->door_count == 0; ++turn)
        {
            layout->door[0] = construction_make_door(
                b,
                side,
                door_min + (door_first - door_min + turn) % (door_max - door_min + 1)
            );
            layout->door_count = construction_door_opens_on_floor(
                world,
                population,
                &layout->door[0],
                floor
            )
                ? 1
                : 0;
        }

        if (layout->door_count == 0)
        {
            return false;
        }
    }
    else if (!lands_inside)
    {
        return false;
    }

    // The ladder from below goes on up from the same column whenever it can: when it
    // comes up inside the new room against the same wall of it, clear of its door, so
    // that a building's ladders climb one shaft. A room's ladder always stands against
    // its west or east wall, a cell in, which tells which wall it is mounted on.
    const u8 landing_direction = (
        (u8)(landing_x == below.min.x + 1 ? DIRECTION_WEST : DIRECTION_EAST)
    );
    const s32 mount_x = landing_direction == DIRECTION_WEST ? landing_x - 1 : landing_x + 1;
    const int continues = lands_inside &&
        mount_x == (landing_direction == DIRECTION_WEST ? b.min.x : b.max.x - 1) &&
        !construction_cell_is_door(layout, mount_x, landing_y);

    if (continues)
    {
        layout->ladder_x = landing_x;
        layout->ladder_y = landing_y;
        layout->ladder_direction = landing_direction;
    }
    else
    {
        // Only when it cannot does the new room's own ladder stand in another corner than
        // the one the ladder from below comes up in.
        for (s32 turn = 0; turn < PLAN_SIDE_COUNT; ++turn)
        {
            construction_choose_ladder(layout, population);

            if (layout->ladder_x != landing_x || layout->ladder_y != landing_y)
            {
                break;
            }
        }

        if (layout->ladder_x == landing_x && layout->ladder_y == landing_y)
        {
            return false;
        }
    }

    return (
        !construction_bounds_are_reserved(nation, b) &&
        construction_find_structure(
            population,
            b,
            floor,
            TABLE_ROW_NONE,
            TABLE_ROW_NONE
        ) == TABLE_ROW_NONE &&
        construction_room_is_clear_above(population, b, floor) &&
        construction_crown_is_clear(population, b, layout->cluster, TABLE_ROW_NONE) &&
        construction_cells_are_clear(world, b, floor)
    );
}

// ----------------------------------------------------------------------------
// Function: construction_try_hallway
// Purpose:  Tries to lay out a hallway from a room, straight out of one of its sides, to
//           the nearest finished room of the nation on the same floor whose wall faces it
//           across a gap no longer than CONSTRUCTION_HALLWAY_MAX, where their walls face
//           each other along a stretch the hallway fits. Its walkway is two
//           cells wide, between two walls, and doorways are cut into both rooms at its
//           ends. On the roof it must cut no part of the roof off; higher up, its floor
//           is laid over the air, or over the finished roofs of rooms below, never over
//           another hallway.
// Params:   world      - the world to read
//           population - population database
//           nation     - nation building
//           start      - row of the room it starts from
//           layout     - receives the layout
// Returns:  true when it fits.
// Reads:    world, population.structure, population.structure_grid
// Writes:   layout, population.random
// ----------------------------------------------------------------------------
static int
construction_try_hallway(const World *world,
                         Population *population,
                         const NationType nation,
                         const s32 start,
                         PlanLayout *layout)
{
    Random *random = &population->random;
    const StructureTable *table = &population->structure;
    const IBounds2 a = construction_get_bounds(table, start);
    const s32 floor = table->floor_number[start];
    const s32 first_side = random_uniform_s32(random, 0, PLAN_SIDE_COUNT - 1);
    s32 side = first_side;
    s32 target = TABLE_ROW_NONE;
    s32 length = 0;
    s32 lane_min = 0;
    s32 lane_max = -1;
    // Every room that could face a side of this one across a gap a hallway spans.
    s32 near[STRUCTURE_CAPACITY];
    const s32 near_count = structure_grid_find(
        &population->structure_grid,
        floor,
        construction_expand(a, CONSTRUCTION_HALLWAY_MAX + 1),
        near,
        STRUCTURE_CAPACITY
    );

    // Each side is looked out of in turn, from a random one, until a room faces it.
    for (s32 turn = 0; turn < PLAN_SIDE_COUNT && target == TABLE_ROW_NONE; ++turn)
    {
        side = (first_side + turn) % PLAN_SIDE_COUNT;

        const int side_runs_x = side < 2;
        const s32 side_outward = side == 0 || side == 2 ? 1 : -1;
        const s32 side_face = side == 0
            ? a.max.x
            : (side == 1 ? a.min.x - 1 : side == 2 ? a.max.y : a.min.y - 1);

        // The nearest finished room of the nation on the same floor whose wall faces this
        // side across the gap, along a stretch wide enough for the hallway. The hallway's
        // first wall lies along the side; its walkway is the two cells after, which keep a
        // cell from the corners of both rooms.
        for (s32 index = 0; index < near_count; ++index)
        {
            const s32 row = near[index];

            if (
                row == start ||
                table->nation_type[row] != (u8)nation ||
                table->kind[row] != (u8)STRUCTURE_KIND_ROOM ||
                !table->is_complete[row]
            )
            {
                continue;
            }

            const IBounds2 r = construction_get_bounds(table, row);
            const s32 r_face = side == 0
                ? r.min.x
                : (side == 1 ? r.max.x - 1 : side == 2 ? r.min.y : r.max.y - 1);
            const s32 step = (r_face - side_face) * side_outward;
            const s32 overlap_min = (
                s32_max(side_runs_x ? a.min.y : a.min.x, side_runs_x ? r.min.y : r.min.x) + 1
            );
            const s32 overlap_max = (
                s32_min(side_runs_x ? a.max.y : a.max.x, side_runs_x ? r.max.y : r.max.x) -
                1 -
                CONSTRUCTION_HALLWAY_WIDTH
            );

            if (
                step >= CONSTRUCTION_DOOR_DEPTH &&
                step <= CONSTRUCTION_HALLWAY_MAX &&
                overlap_max >= overlap_min &&
                (target == TABLE_ROW_NONE || step < length)
            )
            {
                target = row;
                length = step;
                lane_min = overlap_min;
                lane_max = overlap_max;
            }
        }
    }

    if (target == TABLE_ROW_NONE)
    {
        return false;
    }

    const int runs_x = side < 2;
    const s32 outward = side == 0 || side == 2 ? 1 : -1;
    const s32 face = side == 0
        ? a.max.x
        : (side == 1 ? a.min.x - 1 : side == 2 ? a.max.y : a.min.y - 1);
    const IBounds2 r = construction_get_bounds(table, target);

    // The hallway's lane is the first, from a random one, along which both doorways cut
    // only plain wall: no door of either room, no insignia, and not where a room's ladder
    // stands just inside.
    const s32 lane_first = random_uniform_s32(random, lane_min, lane_max);
    s32 lane = TABLE_ROW_NONE;

    for (s32 turn = 0; turn <= lane_max - lane_min && lane == TABLE_ROW_NONE; ++turn)
    {
        const s32 candidate = lane_min + (lane_first - lane_min + turn) % (lane_max - lane_min + 1);
        int is_plain = true;

        for (s32 end = 0; end < 2 && is_plain; ++end)
        {
            const PlanDoor door = construction_make_door(
                end == 0 ? a : r,
                end == 0 ? side : side ^ 1,
                candidate + 1
            );
            const s32 room = end == 0 ? start : target;
            const s32 inward = end == 0 ? -outward : outward;

            for (s32 width = 0; width < CONSTRUCTION_DOOR_WIDTH && is_plain; ++width)
            {
                const s32 x = door.x + (door.axis == AXIS_X ? width : 0);
                const s32 y = door.y + (door.axis == AXIS_Y ? width : 0);

                is_plain = (
                    (
                        x + (runs_x ? inward : 0) != table->ladder_x[room] ||
                        y + (runs_x ? 0 : inward) != table->ladder_y[room]
                    ) &&
                    !world_is_on_crossing(world, x, y, floor) &&
                    construction_wall_cell_is_plain(population, room, x, y)
                );
            }
        }

        lane = is_plain ? candidate : lane;
    }

    if (lane == TABLE_ROW_NONE)
    {
        return false;
    }

    const s32 near_end = outward > 0 ? face : face - length + 1;
    const s32 far_end = near_end + length;
    const IBounds2 b = runs_x
        ? ibounds2_make(near_end, lane, far_end, lane + CONSTRUCTION_HALLWAY_WIDTH)
        : ibounds2_make(lane, near_end, lane + CONSTRUCTION_HALLWAY_WIDTH, far_end);

    memset(layout, 0, sizeof(*layout));

    layout->kind = STRUCTURE_KIND_HALLWAY;
    layout->bounds = b;
    layout->floor_number = floor;
    layout->cluster = table->cluster[start];
    layout->parent = start;
    layout->other = target;
    layout->axis = runs_x ? AXIS_X : AXIS_Y;
    layout->starts_at_min = outward > 0;
    layout->ladder_x = TABLE_ROW_NONE;
    layout->ladder_y = TABLE_ROW_NONE;

    // Each end is a door through the wall of a room, seen from the hallway's side, so
    // its link lies across that wall.
    layout->door[0] = construction_make_door(a, side, lane + 1);
    layout->door[1] = construction_make_door(r, side ^ 1, lane + 1);
    layout->door_count = 2;

    for (s32 end = 0; end < 2; ++end)
    {
        const PlanDoor *door = &layout->door[end];

        for (s32 width = 0; width < CONSTRUCTION_DOOR_WIDTH; ++width)
        {
            const s32 x = door->x + (door->axis == AXIS_X ? width : 0);
            const s32 y = door->y + (door->axis == AXIS_Y ? width : 0);

            layout->opening[layout->opening_count++] = ivec2_make(x, y);
        }
    }

    // Higher up, the walkway is laid over the air, or over finished roofs, never over
    // another hallway.
    for (s32 y = b.min.y; y < b.max.y && floor > ROOF_FLOOR_NUMBER; ++y)
    {
        for (s32 x = b.min.x; x < b.max.x; ++x)
        {
            if (!construction_cell_can_be_floored(world, population, x, y, floor))
            {
                return false;
            }
        }
    }

    return (floor > ROOF_FLOOR_NUMBER || !construction_bounds_are_reserved(nation, b)) &&
        construction_find_structure(population, b, floor, start, target) == TABLE_ROW_NONE &&
        construction_crown_is_clear(population, b, table->cluster[start], table->cluster[target]) &&
        construction_cells_are_clear(world, b, floor) &&
        construction_cells_avoid_crossings(world, b, floor) &&
        construction_keeps_floor_connected(world, b, floor);
}

// ----------------------------------------------------------------------------
// Function: construction_add_slice
// Purpose:  Adds one slice of a project.
// Params:   population  - population database
//           structure   - row of the project
//           kind        - what the slice is
//           cell        - its lowest cell
//           height      - cells in it
//           stand_floor - floor an agent stands on to build it
//           stage       - stage of the project it belongs to
//           base_block  - block of its lowest cell
//           block_type  - block of its other cells
// Returns:  The row of the slice.
// Reads:    arguments only
// Writes:   population.structure_slice
// ----------------------------------------------------------------------------
static s32
construction_add_slice(Population *population,
                       const s32 structure,
                       const SliceKind kind,
                       const IVec3 cell,
                       const s32 height,
                       const s32 stand_floor,
                       const s32 stage,
                       const BlockType base_block,
                       const BlockType block_type)
{
    return structure_slice_table_insert(
        &population->structure_slice,
        structure,
        kind,
        cell,
        height,
        stand_floor,
        (u8)stage,
        base_block,
        block_type
    );
}

// ----------------------------------------------------------------------------
// Function: construction_join_door
// Purpose:  Joins one of a project's doors into the world: from the project's area to
//           the area beyond the door.
// Params:   world      - the world to edit
//           population - population database
//           row        - row of the project
//           door       - door of the project
// Returns:  nothing
// Reads:    population.structure, world.area
// Writes:   see world_add_door_link
// ----------------------------------------------------------------------------
static void
construction_join_door(World *world,
                       const Population *population,
                       const s32 row,
                       const s32 door)
{
    const StructureTable *table = &population->structure;
    const s32 index = row * STRUCTURE_DOOR_COUNT + door;
    const s32 own = area_table_find_row(&world->area, table->area_id[row]);
    const s32 far = world_find_area(
        world,
        table->door_far_x[index],
        table->door_far_y[index],
        table->floor_number[row]
    );

    if (own != TABLE_ROW_NONE && far != TABLE_ROW_NONE && far != own)
    {
        world_add_door_link(
            world,
            own,
            far,
            table->door_x[index],
            table->door_y[index],
            table->door_axis[index]
        );
    }
}

// ----------------------------------------------------------------------------
// Function: construction_choose_windows
// Purpose:  Lays out a window in each side of a room that faces out: two cells of its
//           wall, a cell of wall kept between them and its corners and its doors, never
//           in its insignia or in the wall its ladder is mounted on, and with nothing
//           built or standing beyond them on its floor.
// Params:   world      - the world to read
//           population - population database
//           layout     - the room
//           insignia_x - cell of wall showing the insignia along X, or TABLE_ROW_NONE
//           insignia_y - the same along Y
//           window     - receives the cells of wall the windows are in
// Returns:  The number of cells of window.
// Reads:    world.cell.block_type, population.structure
// Writes:   window, population.random
// ----------------------------------------------------------------------------
static s32
construction_choose_windows(const World *world,
                            Population *population,
                            const PlanLayout *layout,
                            const s32 insignia_x,
                            const s32 insignia_y,
                            IVec2 window[PLAN_SIDE_COUNT * CONSTRUCTION_WINDOW_WIDTH])
{
    const IBounds2 b = layout->bounds;
    const s32 floor = layout->floor_number;
    const s32 gap_z = world_get_height(floor) + 1 + CONSTRUCTION_WINDOW_SILL;
    const s32 mount_x = layout->ladder_direction == DIRECTION_WEST
        ? layout->ladder_x - 1
        : layout->ladder_x + 1;
    s32 count = 0;

    for (s32 side = 0; side < PLAN_SIDE_COUNT; ++side)
    {
        const int runs_y = side < 2;
        const s32 wall = side == 0
            ? b.max.x - 1
            : (side == 1 ? b.min.x : side == 2 ? b.max.y - 1 : b.min.y);
        const s32 outward = side == 0 || side == 2 ? 1 : -1;
        const s32 low = (runs_y ? b.min.y : b.min.x) + 2;
        const s32 high = (runs_y ? b.max.y : b.max.x) - 2 - CONSTRUCTION_WINDOW_WIDTH;

        if (high < low)
        {
            continue;
        }

        const s32 first = random_uniform_s32(&population->random, low, high);

        for (s32 turn = 0; turn <= high - low; ++turn)
        {
            const s32 along = low + (first - low + turn) % (high - low + 1);
            int fits = true;

            // The window's own cells, and the cell of wall to either side of it.
            for (s32 offset = -1; offset <= CONSTRUCTION_WINDOW_WIDTH && fits; ++offset)
            {
                const s32 x = runs_y ? wall : along + offset;
                const s32 y = runs_y ? along + offset : wall;
                const s32 out_x = x + (runs_y ? outward : 0);
                const s32 out_y = y + (runs_y ? 0 : outward);
                const int is_pane = offset >= 0 && offset < CONSTRUCTION_WINDOW_WIDTH;

                fits = !construction_cell_is_door(layout, x, y);

                if (fits && is_pane)
                {
                    fits = (x != insignia_x || y != insignia_y) &&
                        (x != mount_x || y != layout->ladder_y) &&
                        construction_find_structure(
                            population,
                            ibounds2_make(out_x, out_y, out_x + 1, out_y + 1),
                            floor,
                            TABLE_ROW_NONE,
                            TABLE_ROW_NONE
                        ) == TABLE_ROW_NONE;
                }

                for (s32 z = gap_z; fits && is_pane && z < gap_z + CONSTRUCTION_WINDOW_HEIGHT; ++z)
                {
                    fits = !world_is_solid(world, out_x, out_y, z);
                }
            }

            if (fits)
            {
                for (s32 offset = 0; offset < CONSTRUCTION_WINDOW_WIDTH; ++offset)
                {
                    window[count++] = runs_y
                        ? ivec2_make(wall, along + offset)
                        : ivec2_make(along + offset, wall);
                }

                break;
            }
        }
    }

    return count;
}

// ----------------------------------------------------------------------------
// Function: construction_cell_is_window
// Purpose:  Tests whether a cell of wall is in one of a room's windows.
// Params:   window - the cells of window
//           count  - number of cells
//           x      - cell along X
//           y      - cell along Y
// Returns:  true when it is.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_cell_is_window(const IVec2 *window,
                            const s32 count,
                            const s32 x,
                            const s32 y)
{
    for (s32 cell = 0; cell < count; ++cell)
    {
        if (window[cell].x == x && window[cell].y == y)
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_fill_covered_windows
// Purpose:  Fills in the windows of the other projects of a floor that a new project is
//           built against: where the cell beyond a window lies inside the new project,
//           so that it would look into its wall, the new project fills the window with
//           a slice of the other's wall, made ready before its own walls go up.
// Params:   population - population database
//           row        - row of the new project
//           bounds     - the new project, walls included
//           floor      - floor it is walked on
// Returns:  nothing
// Reads:    population.structure, population.structure_slice
// Writes:   population.structure_slice
// ----------------------------------------------------------------------------
static void
construction_fill_covered_windows(Population *population,
                                  const s32 row,
                                  const IBounds2 bounds,
                                  const s32 floor)
{
    const StructureTable *table = &population->structure;
    StructureSliceTable *slice = &population->structure_slice;
    const s32 earlier = table->first_slice[row];

    for (s32 other = 0; other < earlier; ++other)
    {
        const s32 owner = slice->structure[other];

        if (slice->window_part[other] != WINDOW_PART_SILL || table->floor_number[owner] != floor)
        {
            continue;
        }

        const IBounds2 r = construction_get_bounds(table, owner);
        const s32 x = slice->x[other];
        const s32 y = slice->y[other];
        const s32 out_x = x == r.min.x ? x - 1 : x == r.max.x - 1 ? x + 1 : x;
        const s32 out_y = y == r.min.y ? y - 1 : y == r.max.y - 1 ? y + 1 : y;

        if (!construction_contains(bounds, out_x, out_y))
        {
            continue;
        }

        const s32 infill = construction_add_slice(
            population,
            row,
            SLICE_KIND_WALL,
            ivec3_make(x, y, slice->z_min[other] + CONSTRUCTION_WINDOW_SILL),
            CONSTRUCTION_WINDOW_HEIGHT,
            floor,
            PLAN_STAGE_PREPARE,
            table->wall_block[owner],
            table->wall_block[owner]
        );

        slice->window_part[infill] = (u8)WINDOW_PART_INFILL;
    }
}

// ----------------------------------------------------------------------------
// Function: construction_start
// Purpose:  Starts a project from its layout: stores it, and adds its slices stage by
//           stage. A room gets the doorway into its parent cut and the floor it reaches
//           out over laid, then its walls, with its doors, the tribe's corner posts at
//           its corners, a window in each side that faces out and, in the first room of
//           a building and some of the others, the nation's insignia a cell from a
//           corner, then its ladder, then its roof. Any window of another project that
//           the new one is built against is filled in as it is made ready. A
//           hallway gets its doorways cut, then its floor laid a row at a time out from
//           the room it starts from, then the walls along both its sides, then a ceiling
//           over its walkway, leaving a passage two cells wide and as high as a door.
//           Each is given its area at once: a room joined through its doors, a hallway to
//           the room it starts from.
// Params:   world      - the world to edit
//           population - population database
//           nation     - nation building
//           layout     - the layout
// Returns:  The row of the project.
// Reads:    population.structure
// Writes:   population.structure, population.structure_grid, population.structure_slice,
//           population.random; see world_carve_area and world_add_door_link
// ----------------------------------------------------------------------------
static s32
construction_start(World *world,
                   Population *population,
                   const NationType nation,
                   const PlanLayout *layout)
{
    StructureTable *table = &population->structure;
    StructureSliceTable *slice = &population->structure_slice;
    Random *random = &population->random;
    const IBounds2 b = layout->bounds;
    const s32 floor = layout->floor_number;
    const s32 base_z = world_get_height(floor);
    const s32 row = structure_table_insert(table, nation, slice->row_count);

    table->kind[row] = (u8)layout->kind;
    table->floor_number[row] = floor;
    table->top_min_x[row] = b.min.x;
    table->top_min_y[row] = b.min.y;
    table->top_max_x[row] = b.max.x;
    table->top_max_y[row] = b.max.y;
    structure_grid_add(&population->structure_grid, row, b, floor);
    table->parent[row] = layout->parent;
    table->other[row] = layout->other;
    table->ladder_x[row] = layout->kind == STRUCTURE_KIND_ROOM ? layout->ladder_x : TABLE_ROW_NONE;
    table->ladder_y[row] = layout->kind == STRUCTURE_KIND_ROOM ? layout->ladder_y : TABLE_ROW_NONE;
    table->door_count[row] = (u8)layout->door_count;

    for (s32 door = 0; door < layout->door_count; ++door)
    {
        const s32 index = row * STRUCTURE_DOOR_COUNT + door;

        table->door_x[index] = layout->door[door].link_x;
        table->door_y[index] = layout->door[door].link_y;
        table->door_axis[index] = (u8)layout->door[door].axis;
        table->door_far_x[index] = layout->door[door].far_x;
        table->door_far_y[index] = layout->door[door].far_y;
    }

    // A building keeps its metals: every project after its first takes them from one of
    // its own, and a new building draws three, whichever they are.
    s32 same = TABLE_ROW_NONE;

    for (s32 other = 0; other < row && layout->cluster != TABLE_ROW_NONE; ++other)
    {
        same = table->cluster[other] == layout->cluster ? other : same;
    }

    if (same != TABLE_ROW_NONE)
    {
        table->cluster[row] = layout->cluster;
        table->wall_block[row] = table->wall_block[same];
        table->base_block[row] = table->base_block[same];
        table->floor_block[row] = table->floor_block[same];
    }
    else
    {
        table->wall_block[row] = (
            (BlockType)(BLOCK_TYPE_METAL1 + random_uniform_s32(random, 0, PLAN_METAL_COUNT - 1))
        );
        table->base_block[row] = (
            (BlockType)(BLOCK_TYPE_METAL1 + random_uniform_s32(random, 0, PLAN_METAL_COUNT - 1))
        );
        table->floor_block[row] = (
            (BlockType)(BLOCK_TYPE_METAL1 + random_uniform_s32(random, 0, PLAN_METAL_COUNT - 1))
        );
    }

    const BlockType wall_block = table->wall_block[row];
    const BlockType base_block = table->base_block[row];
    const BlockType floor_block = table->floor_block[row];

    for (s32 cell = 0; cell < layout->opening_count; ++cell)
    {
        construction_add_slice(
            population,
            row,
            SLICE_KIND_OPENING,
            ivec3_make(layout->opening[cell].x, layout->opening[cell].y, base_z + 1),
            CONSTRUCTION_DOOR_HEIGHT,
            floor,
            PLAN_STAGE_PREPARE,
            (BlockType)BLOCK_TYPE_NONE,
            (BlockType)BLOCK_TYPE_NONE
        );
    }

    construction_fill_covered_windows(population, row, b, floor);

    // A hallway's floor goes out from the room it starts from a row at a time, each row a
    // stage of its own, so that every row is laid by an agent standing on the row before,
    // which can always be walked to.
    const IVec2 size = ibounds2_size(b);
    const s32 length = layout->kind == STRUCTURE_KIND_HALLWAY
        ? (layout->axis == AXIS_X ? size.x : size.y)
        : 0;
    const s32 walls_stage = layout->kind == STRUCTURE_KIND_HALLWAY
        ? PLAN_STAGE_WALLS + length
        : PLAN_STAGE_WALLS;

    // Floor is laid wherever the project reaches out over nothing, except where a ladder
    // from the floor below comes up: that hole is the way up, and is left open.
    for (s32 y = b.min.y; y < b.max.y && floor > ROOF_FLOOR_NUMBER; ++y)
    {
        for (s32 x = b.min.x; x < b.max.x; ++x)
        {
            if (
                !world_is_solid(world, x, y, base_z) &&
                !construction_cell_is_landing(world, x, y, floor)
            )
            {
                const s32 along = layout->axis == AXIS_X ? x - b.min.x : y - b.min.y;
                const s32 distance = layout->starts_at_min ? along : length - 1 - along;
                const s32 stage = layout->kind == STRUCTURE_KIND_HALLWAY
                    ? PLAN_STAGE_WALLS + distance
                    : PLAN_STAGE_PREPARE;

                construction_add_slice(
                    population,
                    row,
                    SLICE_KIND_FLOOR,
                    ivec3_make(x, y, base_z),
                    1,
                    floor,
                    stage,
                    floor_block,
                    floor_block
                );
            }
        }
    }

    if (layout->kind == STRUCTURE_KIND_HALLWAY)
    {
        // A passage as high as a door between its two walls, under a ceiling a block thick
        // that the walls carry.
        for (s32 wall = 0; wall < 2; ++wall)
        {
            for (s32 along = 0; along < length; ++along)
            {
                const s32 x = layout->axis == AXIS_X
                    ? b.min.x + along
                    : (wall == 0 ? b.min.x : b.max.x - 1);
                const s32 y = layout->axis == AXIS_X
                    ? (wall == 0 ? b.min.y : b.max.y - 1)
                    : b.min.y + along;
                const s32 wall_row = construction_add_slice(
                    population,
                    row,
                    SLICE_KIND_WALL,
                    ivec3_make(x, y, base_z + 1),
                    CONSTRUCTION_DOOR_HEIGHT + 1,
                    floor,
                    walls_stage,
                    base_block,
                    wall_block
                );

                if (along == length / 2)
                {
                    slice->insignia_z[wall_row] = base_z + 1 + CONSTRUCTION_INSIGNIA_LAYER;
                }
            }
        }

        for (s32 lane = 1; lane < CONSTRUCTION_HALLWAY_WIDTH - 1; ++lane)
        {
            for (s32 along = 0; along < length; ++along)
            {
                const s32 x = layout->axis == AXIS_X ? b.min.x + along : b.min.x + lane;
                const s32 y = layout->axis == AXIS_X ? b.min.y + lane : b.min.y + along;

                construction_add_slice(
                    population,
                    row,
                    SLICE_KIND_WALL,
                    ivec3_make(x, y, base_z + 1 + CONSTRUCTION_DOOR_HEIGHT),
                    1,
                    floor,
                    walls_stage + 1,
                    wall_block,
                    wall_block
                );
            }
        }

        table->slice_count[row] = slice->row_count - table->first_slice[row];

        // The hallway is its own area from the start, reached from the room it starts
        // from; the far room is joined once it is done.
        const s32 area = world_carve_area(world, b, floor, AREA_TYPE_ROOM);
        const s32 from = area_table_find_row(&world->area, table->area_id[layout->parent]);

        table->area_id[row] = world->area.area_id[area];

        if (from != TABLE_ROW_NONE)
        {
            world_add_door_link(
                world,
                from,
                area,
                layout->door[0].link_x,
                layout->door[0].link_y,
                layout->door[0].axis
            );
        }

        return row;
    }

    // The first room of a building always shows who built it, and the others sometimes
    // do. The insignia goes a cell in from a corner of the first side with no door beside
    // it. Doors and doorways keep two cells from the corners, so no doorway later cut into
    // the wall, for a room built on to this one or a hallway, ever takes it.
    const int shows_insignia = (
        same == TABLE_ROW_NONE || random_uniform_s32(random, 0, 99) < CONSTRUCTION_INSIGNIA_PERCENT
    );
    s32 insignia_x = TABLE_ROW_NONE;
    s32 insignia_y = TABLE_ROW_NONE;

    for (
        s32 side = 0;
        side < PLAN_SIDE_COUNT && shows_insignia && insignia_x == TABLE_ROW_NONE;
        ++side
    )
    {
        const s32 x = side == 0 ? b.max.x - 1 : side == 1 ? b.min.x : b.min.x + 1;
        const s32 y = side == 2 ? b.max.y - 1 : side == 3 ? b.min.y : b.min.y + 1;

        if (!construction_cell_is_door(layout, x, y) &&
            !construction_cell_is_door(layout, x + (side >= 2), y + (side < 2)) &&
            !construction_cell_is_door(layout, x - (side >= 2), y - (side < 2)))
        {
            insignia_x = x;
            insignia_y = y;
        }
    }

    IVec2 window[PLAN_SIDE_COUNT * CONSTRUCTION_WINDOW_WIDTH];
    const s32 window_count = construction_choose_windows(
        world,
        population,
        layout,
        insignia_x,
        insignia_y,
        window
    );

    for (s32 y = b.min.y; y < b.max.y; ++y)
    {
        for (s32 x = b.min.x; x < b.max.x; ++x)
        {
            if (x != b.min.x && x != b.max.x - 1 && y != b.min.y && y != b.max.y - 1)
            {
                continue;
            }

            // A column of wall with a window in it is its sill and its head, the window
            // left open between them.
            if (construction_cell_is_window(window, window_count, x, y))
            {
                const s32 sill = construction_add_slice(
                    population, row, SLICE_KIND_WALL, ivec3_make(x, y, base_z + 1),
                    CONSTRUCTION_WINDOW_SILL, floor, PLAN_STAGE_WALLS, base_block, wall_block
                );
                const s32 head = construction_add_slice(
                    population,
                    row,
                    SLICE_KIND_WALL,
                    ivec3_make(
                        x,
                        y,
                        base_z + 1 + CONSTRUCTION_WINDOW_SILL + CONSTRUCTION_WINDOW_HEIGHT
                    ),
                    FLOOR_HEIGHT - CONSTRUCTION_WINDOW_SILL - CONSTRUCTION_WINDOW_HEIGHT,
                    floor,
                    PLAN_STAGE_WALLS,
                    wall_block,
                    wall_block
                );

                slice->window_part[sill] = (u8)WINDOW_PART_SILL;
                slice->window_part[head] = (u8)WINDOW_PART_HEAD;

                continue;
            }

            const int is_door = construction_cell_is_door(layout, x, y);
            const s32 wall_row = construction_add_slice(
                population, row, SLICE_KIND_WALL,
                ivec3_make(x, y, base_z + 1 + (is_door ? CONSTRUCTION_DOOR_HEIGHT : 0)),
                FLOOR_HEIGHT - (is_door ? CONSTRUCTION_DOOR_HEIGHT : 0),
                floor, PLAN_STAGE_WALLS,
                is_door ? wall_block : base_block,
                wall_block
            );

            if (x == insignia_x && y == insignia_y)
            {
                slice->insignia_z[wall_row] = base_z + 1 + CONSTRUCTION_INSIGNIA_LAYER;
            }

            // Every corner of a room is the tribe's corner post, from its floor to the floor
            // above, never through either.
            slice->is_post[wall_row] = (
                (x == b.min.x || x == b.max.x - 1) && (y == b.min.y || y == b.max.y - 1)
            );
        }
    }

    const s32 ladder = construction_add_slice(
        population,
        row,
        SLICE_KIND_LADDER,
        ivec3_make(layout->ladder_x, layout->ladder_y, base_z + 1),
        FLOOR_SIZE_Z + WALK_CLEARANCE_Z,
        floor,
        PLAN_STAGE_LADDER,
        (BlockType)BLOCK_TYPE_NONE,
        (BlockType)BLOCK_TYPE_NONE
    );

    slice->ladder_direction[ladder] = layout->ladder_direction;

    for (s32 y = b.min.y; y < b.max.y; ++y)
    {
        for (s32 x = b.min.x; x < b.max.x; ++x)
        {
            if (x != layout->ladder_x || y != layout->ladder_y)
            {
                construction_add_slice(
                    population,
                    row,
                    SLICE_KIND_FLOOR,
                    ivec3_make(x, y, world_get_height(floor + 1)),
                    1,
                    floor + 1,
                    PLAN_STAGE_ROOF,
                    floor_block,
                    floor_block
                );
            }
        }
    }

    table->slice_count[row] = slice->row_count - table->first_slice[row];

    // The room is an area of its own from the start, reached through its doors, so that
    // routes in and out of it hold while its walls go up, however it lies across the
    // areas of the floor it is built on.
    const s32 area = world_carve_area(world, b, floor, AREA_TYPE_ROOM);

    table->area_id[row] = world->area.area_id[area];
    table->is_joined[row] = 1;

    for (s32 door = 0; door < layout->door_count; ++door)
    {
        construction_join_door(world, population, row, door);
    }

    return row;
}

// ----------------------------------------------------------------------------
// Function: construction_count_rooms
// Purpose:  Counts the rooms a nation has started.
// Params:   population - population database
//           nation     - nation to count
// Returns:  The number of rooms.
// Reads:    population.structure
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_count_rooms(const Population *population,
                         const NationType nation)
{
    const StructureTable *table = &population->structure;
    s32 count = 0;

    for (s32 row = 0; row < table->row_count; ++row)
    {
        count += (
            table->nation_type[row] == (u8)nation &&
            table->kind[row] == (u8)STRUCTURE_KIND_ROOM
        );
    }

    return count;
}

// ----------------------------------------------------------------------------
// Function: construction_may_start
// Purpose:  Tests whether a nation may start another project: whether it has fewer,
//           rooms and hallways together, than its limit.
// Params:   population - population database
//           nation     - nation to query
// Returns:  true when it may.
// Reads:    population.structure, population.nation_structure_limit
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_may_start(const Population *population,
                       const NationType nation)
{
    const StructureTable *table = &population->structure;
    s32 count = 0;

    for (s32 row = 0; row < table->row_count; ++row)
    {
        count += table->nation_type[row] == (u8)nation;
    }

    return count < population->nation_structure_limit[nation];
}

// ----------------------------------------------------------------------------
// Function: construction_list_anchors
// Purpose:  Lists the finished rooms of a nation that an agent of it has in sight, to
//           build on to: those within CONSTRUCTION_SIGHT of where it stands, or all of
//           them, which it knows of, if none are.
// Params:   population - population database
//           nation     - nation building
//           actor_row  - row of the agent choosing, or TABLE_ROW_NONE for every room
//           anchor     - receives the rows of the rooms
// Returns:  The number of rooms.
// Reads:    population.structure, population.structure_grid, actor.position
// Writes:   anchor
// ----------------------------------------------------------------------------
static s32
construction_list_anchors(const Population *population,
                          const NationType nation,
                          const s32 actor_row,
                          s32 anchor[PLAN_ANCHOR_CAPACITY])
{
    const StructureTable *table = &population->structure;
    const int sees_all = actor_row == TABLE_ROW_NONE;
    const f32 x = sees_all ? 0.0f : population->actor.position[AXIS_X][actor_row];
    const f32 y = sees_all ? 0.0f : population->actor.position[AXIS_Y][actor_row];
    s32 seen[STRUCTURE_CAPACITY];
    s32 seen_count = 0;

    // The rooms in sight, on any floor: those whose middle is within
    // CONSTRUCTION_SIGHT lie within a square that far about the agent.
    if (!sees_all)
    {
        const IBounds2 sight = ibounds2_make(
            (s32)f32_floor(x) - CONSTRUCTION_SIGHT - 1,
            (s32)f32_floor(y) - CONSTRUCTION_SIGHT - 1,
            (s32)f32_floor(x) + CONSTRUCTION_SIGHT + 2,
            (s32)f32_floor(y) + CONSTRUCTION_SIGHT + 2
        );

        for (s32 floor_number = 0; floor_number < FLOOR_COUNT; ++floor_number)
        {
            seen_count += structure_grid_find(
                &population->structure_grid,
                floor_number,
                sight,
                seen + seen_count,
                STRUCTURE_CAPACITY - seen_count
            );
        }

        // Each floor's are in ascending order; together they must be too.
        for (s32 index = 1; index < seen_count; ++index)
        {
            const s32 row = seen[index];
            s32 at = index;

            while (at > 0 && seen[at - 1] > row)
            {
                seen[at] = seen[at - 1];
                --at;
            }

            seen[at] = row;
        }
    }

    for (s32 pass = sees_all ? 1 : 0; pass < 2; ++pass)
    {
        s32 count = 0;
        // Out of sight, the agent knows of all its tribe's rooms.
        const s32 listed = pass == 0 ? seen_count : table->row_count;

        for (s32 index = 0; index < listed && count < PLAN_ANCHOR_CAPACITY; ++index)
        {
            const s32 row = pass == 0 ? seen[index] : index;

            if (
                table->nation_type[row] != (u8)nation ||
                table->kind[row] != (u8)STRUCTURE_KIND_ROOM ||
                !table->is_complete[row]
            )
            {
                continue;
            }

            const f32 dx = (f32)(table->top_min_x[row] + table->top_max_x[row]) * 0.5f - x;
            const f32 dy = (f32)(table->top_min_y[row] + table->top_max_y[row]) * 0.5f - y;

            if (pass == 1 || dx * dx + dy * dy <= (f32)(CONSTRUCTION_SIGHT * CONSTRUCTION_SIGHT))
            {
                anchor[count++] = row;
            }
        }

        if (count > 0)
        {
            return count;
        }
    }

    return 0;
}

// ----------------------------------------------------------------------------
// Function: construction_try_growth
// Purpose:  Tries a number of times to lay out one way of growing, from the rooms the
//           agent has in sight.
// Params:   world      - the world to read
//           population - population database
//           nation     - nation building
//           growth     - way of growing
//           anchor     - rows of the rooms to grow from
//           anchor_count - number of them
//           layout     - receives the layout
// Returns:  true when one fits.
// Reads:    see the construction_try_* functions
// Writes:   layout, population.random
// ----------------------------------------------------------------------------
static int
construction_try_growth(const World *world,
                        Population *population,
                        const NationType nation,
                        const PlanGrowth growth,
                        const s32 anchor[PLAN_ANCHOR_CAPACITY],
                        const s32 anchor_count,
                        PlanLayout *layout)
{
    const StructureTable *table = &population->structure;

    // A hallway is looked for from every room in sight, from a random one on.
    if (growth == PLAN_GROWTH_HALLWAY)
    {
        const s32 first = anchor_count > 0
            ? random_uniform_s32(&population->random, 0, anchor_count - 1)
            : 0;

        for (s32 turn = 0; turn < anchor_count; ++turn)
        {
            if (
                construction_try_hallway(
                    world,
                    population,
                    nation,
                    anchor[(first + turn) % anchor_count],
                    layout
                )
            )
            {
                return true;
            }
        }

        return false;
    }

    for (s32 attempt = 0; attempt < CONSTRUCTION_ATTEMPTS; ++attempt)
    {
        if (growth == PLAN_GROWTH_NEW_BUILDING)
        {
            if (construction_try_new_building(world, population, nation, layout))
            {
                return true;
            }

            continue;
        }

        if (anchor_count == 0)
        {
            return false;
        }

        const s32 from = anchor[random_uniform_s32(&population->random, 0, anchor_count - 1)];

        if (
            (
                growth == PLAN_GROWTH_GROUND_ROOM &&
                table->floor_number[from] == ROOF_FLOOR_NUMBER &&
                construction_try_ground_room(world, population, nation, from, layout)
            ) ||
            (
                growth == PLAN_GROWTH_UPPER_ROOM &&
                construction_try_upper_room(world, population, nation, from, layout)
            ) ||
            (
                growth == PLAN_GROWTH_HALLWAY &&
                construction_try_hallway(world, population, nation, from, layout)
            )
        )
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_find_lone_wing
// Purpose:  Finds a finished wing of one of a nation's buildings that no hallway joins
//           yet: a room on the roof of the building's but standing apart from it.
// Params:   population - population database
//           nation     - nation to query
// Returns:  The row of the wing, or TABLE_ROW_NONE.
// Reads:    population.structure
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_find_lone_wing(const Population *population,
                            const NationType nation)
{
    const StructureTable *table = &population->structure;

    for (s32 row = 0; row < table->row_count; ++row)
    {
        // A wing is a room on the roof that was built on to nothing, in a building that
        // another room founded.
        if (
            table->nation_type[row] != (u8)nation ||
            table->kind[row] != (u8)STRUCTURE_KIND_ROOM ||
            !table->is_complete[row] ||
            table->floor_number[row] != ROOF_FLOOR_NUMBER ||
            table->parent[row] != TABLE_ROW_NONE ||
            table->cluster[row] == table->structure_id[row]
        )
        {
            continue;
        }

        int is_joined = false;

        for (s32 other = 0; other < table->row_count && !is_joined; ++other)
        {
            is_joined = (
                table->kind[other] == (u8)STRUCTURE_KIND_HALLWAY &&
                (table->parent[other] == row || table->other[other] == row)
            );
        }

        if (!is_joined)
        {
            return row;
        }
    }

    return TABLE_ROW_NONE;
}

// ----------------------------------------------------------------------------
// Function: construction_find_unfinished
// Purpose:  Finds the project a nation is working on.
// Params:   population - population database
//           nation     - nation to query
// Returns:  The row of the project, or TABLE_ROW_NONE when it has none unfinished.
// Reads:    population.structure
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_find_unfinished(const Population *population,
                             const NationType nation)
{
    const StructureTable *structure = &population->structure;

    for (s32 row = 0; row < structure->row_count; ++row)
    {
        if (structure->nation_type[row] == (u8)nation && !structure->is_complete[row])
        {
            return row;
        }
    }

    return TABLE_ROW_NONE;
}

// ----------------------------------------------------------------------------
// Function: construction_get_carried_plating
// Purpose:  Tells how much plating an agent carries.
// Params:   population - population database
//           row        - row of the agent in the task table
// Returns:  The plating in its inventory.
// Reads:    population.inventory
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_get_carried_plating(const Population *population,
                                 const s32 row)
{
    const InventoryTable *inventory = &population->inventory;
    const s32 inventory_row = inventory_table_find_row(inventory, population->tasks.actor_id[row]);

    if (inventory_row == TABLE_ROW_NONE)
    {
        return 0;
    }

    const s32 index = inventory_table_find_type(inventory, inventory_row, ITEM_TYPE_PLATING);

    return index == TABLE_ROW_NONE
        ? 0
        : inventory->item[inventory_row * INVENTORY_CAPACITY + index].quantity;
}

// Documented in src/app/construction.h.
void
construction_return_load(Population *population,
                         const s32 row,
                         const s32 actor_row)
{
    InventoryTable *inventory = &population->inventory;
    const s32 inventory_row = inventory_table_find_row(inventory, population->tasks.actor_id[row]);
    if (inventory_row == TABLE_ROW_NONE)
    {
        return;
    }

    const s32 index = inventory_table_find_type(inventory, inventory_row, ITEM_TYPE_PLATING);

    if (index != TABLE_ROW_NONE)
    {
        population->nation_plating[population->actor.nation_type[actor_row]] += (
            inventory->item[inventory_row * INVENTORY_CAPACITY + index].quantity
        );

        inventory_table_remove(inventory, inventory_row, index);
    }
}

// Documented in src/app/construction.h.
int
construction_nation_has_work(const Population *population,
                             const NationType nation)
{
    return construction_find_unfinished(population, nation) != TABLE_ROW_NONE ||
        (population->nation_construction_wait[nation] <= 0 && construction_may_start(
            population,
            nation
        ));
}

// Documented in src/app/construction.h.
int
construction_block_is_built(const Population *population,
                            const BlockType block_type)
{
    const StructureSliceTable *slice = &population->structure_slice;

    for (s32 row = 0; row < slice->row_count; ++row)
    {
        if (slice->insignia_block[row] == block_type)
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_station_stands
// Purpose:  Tests whether a nation's plating station stands.
// Params:   world  - the world to read
//           nation - nation to query
// Returns:  true when it does.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_station_stands(const World *world,
                            const NationType nation)
{
    const IVec3 cell = nation_get_plating_station_cell(nation);

    return world_get_block_type(world, cell.x, cell.y, cell.z) == BLOCK_TYPE_PLATING_STATION;
}

// ----------------------------------------------------------------------------
// Function: construction_try_finish_station
// Purpose:  Stands a nation's plating station once it has taken all of its parts and
//           nobody is in the way.
// Params:   world      - the world to edit
//           population - population database
//           nation     - nation to query
// Returns:  nothing
// Reads:    population.nation_station_parts, actor.position, actor.collider_radius
// Writes:   population.nation_station_parts, world blocks
// ----------------------------------------------------------------------------
static void
construction_try_finish_station(World *world,
                                Population *population,
                                const NationType nation)
{
    const IVec3 cell = nation_get_plating_station_cell(nation);

    if (
        population->nation_station_parts[nation] >= PLATING_STATION_PARTS &&
        !world_is_solid(world, cell.x, cell.y, cell.z) &&
        !held_block_cell_is_occupied(
            &population->actor,
            &population->actor_grid,
            cell.x,
            cell.y,
            cell.z
        )
    )
    {
        world_edit_block(world, cell.x, cell.y, cell.z, (BlockType)BLOCK_TYPE_PLATING_STATION);

        population->nation_station_parts[nation] = 0;
    }
}

// ----------------------------------------------------------------------------
// Function: construction_slice_parts
// Purpose:  Tells how much plating a slice takes: a cell of plating for each of its
//           cells, but nothing for a doorway, which only takes wall away.
// Params:   population - population database
//           slice      - row of the slice
// Returns:  The plating.
// Reads:    population.structure_slice
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_slice_parts(const Population *population,
                         const s32 slice)
{
    const StructureSliceTable *table = &population->structure_slice;

    return table->kind[slice] == SLICE_KIND_OPENING ? 0 : table->height[slice] * PLATING_PER_BLOCK;
}

// ----------------------------------------------------------------------------
// Function: construction_slice_is_chosen
// Purpose:  Tests whether another agent has taken on a slice.
// Params:   population - population database
//           row        - row of the asking agent in the task table
//           slice      - row of the slice
// Returns:  true when another agent's task is about the slice.
// Reads:    population.tasks
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_slice_is_chosen(const Population *population,
                             const s32 row,
                             const s32 slice)
{
    const TaskTable *tasks = &population->tasks;

    for (s32 other = 0; other < tasks->row_count; ++other)
    {
        for (s32 index = 0; other != row && index < tasks->task_count[other]; ++index)
        {
            const s32 offset = other * TASK_CAPACITY + index;

            if (
                (
                    tasks->type[offset] == TASK_TYPE_BUILD_SLICE ||
                    tasks->type[offset] == TASK_TYPE_FORM_SLICE
                ) &&
                tasks->x[offset] == slice
            )
            {
                return true;
            }
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_find_current_stage
// Purpose:  Finds the stage of a building whose slices can be started now: the first
//           with any still to build.
// Params:   population - population database
//           structure  - row of the building
// Returns:  The stage, or TABLE_ROW_NONE when every slice is built.
// Reads:    population.structure, population.structure_slice
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_find_current_stage(const Population *population,
                                const s32 structure)
{
    const StructureSliceTable *slice = &population->structure_slice;
    const s32 first = population->structure.first_slice[structure];
    const s32 count = population->structure.slice_count[structure];
    s32 stage = TABLE_ROW_NONE;

    for (s32 row = first; row < first + count; ++row)
    {
        if (!slice->is_built[row] && (stage == TABLE_ROW_NONE || slice->stage[row] < stage))
        {
            stage = slice->stage[row];
        }
    }

    return stage;
}

// ----------------------------------------------------------------------------
// Function: construction_column_is_needed
// Purpose:  Tests whether the building's current stage needs a wall where an agent on a
//           floor would stand in a column. An agent there is in the way and, once the
//           walls either side of it are up, walled in. The walls of later stages are
//           no concern yet: the floor under them has to be walked on to be finished.
// Params:   population - population database
//           structure  - row of the building
//           x          - column along X
//           y          - column along Y
//           floor      - floor of the agent
// Returns:  true when a slice not yet built would fill the space there.
// Reads:    population.structure, population.structure_slice
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_column_is_needed(const Population *population,
                              const s32 structure,
                              const s32 x,
                              const s32 y,
                              const s32 floor)
{
    const StructureSliceTable *slice = &population->structure_slice;
    const s32 first = population->structure.first_slice[structure];
    const s32 count = population->structure.slice_count[structure];
    const s32 feet = world_get_height(floor) + 1;
    const s32 stage = construction_find_current_stage(population, structure);

    for (s32 row = first; row < first + count; ++row)
    {
        if (
            !slice->is_built[row] &&
            slice->stage[row] == stage &&
            slice->kind[row] == SLICE_KIND_WALL &&
            slice->x[row] == x &&
            slice->y[row] == y &&
            slice->stand_floor[row] == floor &&
            slice->z_min[row] < feet + WALK_CLEARANCE_Z
        )
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_hallway_reaches
// Purpose:  Tests whether a column inside a hallway being built can be walked to: its
//           doorway into the room it starts from can be walked through, and a walk
//           across the hallway's floor from there reaches the column. Until a hallway
//           is finished, that is its only way in.
// Params:   world      - the world to read
//           population - population database
//           structure  - row of the hallway
//           x          - column along X
//           y          - column along Y
// Returns:  true when it can.
// Reads:    world.cell.block_type, population.structure
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_hallway_reaches(const World *world,
                             const Population *population,
                             const s32 structure,
                             const s32 x,
                             const s32 y)
{
    static u8 seen[CONSTRUCTION_HALLWAY_MAX + CONSTRUCTION_HALLWAY_WIDTH]
                  [CONSTRUCTION_HALLWAY_MAX + CONSTRUCTION_HALLWAY_WIDTH];
    static s32 queue[
        (CONSTRUCTION_HALLWAY_MAX + CONSTRUCTION_HALLWAY_WIDTH) *
        (CONSTRUCTION_HALLWAY_MAX + CONSTRUCTION_HALLWAY_WIDTH)
    ];
    const StructureTable *table = &population->structure;
    const IBounds2 b = construction_get_bounds(table, structure);
    const IVec2 size = ibounds2_size(b);
    const s32 floor = table->floor_number[structure];
    const s32 door = structure * STRUCTURE_DOOR_COUNT;
    const s32 door_x = table->door_x[door];
    const s32 door_y = table->door_y[door];
    const s32 axis = table->door_axis[door];
    s32 head = 0;
    s32 tail = 0;

    if (!world_crossing_is_walkable(world, door_x, door_y, axis, floor))
    {
        return false;
    }

    memset(seen, 0, sizeof(seen));

    // The walk starts from the hallway's cell of the doorway's crossing.
    const s32 across = axis == AXIS_X ? AXIS_Y : AXIS_X;
    s32 start[AXIS_COUNT] = { door_x, door_y, 0 };

    start[across] += construction_contains(b, start[AXIS_X], start[AXIS_Y]) ? 0 : 1;

    if (!construction_contains(b, start[AXIS_X], start[AXIS_Y]))
    {
        return false;
    }

    seen[start[AXIS_Y] - b.min.y][start[AXIS_X] - b.min.x] = 1;
    queue[tail++] = (start[AXIS_Y] - b.min.y) * size.x + start[AXIS_X] - b.min.x;

    while (head < tail)
    {
        const s32 here = queue[head++];
        const s32 cx = here % size.x;
        const s32 cy = here / size.x;

        if (b.min.x + cx == x && b.min.y + cy == y)
        {
            return true;
        }

        for (s32 direction = 0; direction < DIRECTION_UP; ++direction)
        {
            const s32 nx = cx + DIRECTION_NORMAL[direction][AXIS_X];
            const s32 ny = cy + DIRECTION_NORMAL[direction][AXIS_Y];

            if (nx >= 0 && ny >= 0 && nx < size.x && ny < size.y && !seen[ny][nx] &&
                world_is_standable(world, b.min.x + nx, b.min.y + ny, floor))
            {
                seen[ny][nx] = 1;
                queue[tail++] = ny * size.x + nx;
            }
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_find_stand
// Purpose:  Finds where an agent can stand to build a slice: the nearest standable
//           column around it, on the slice's floor, where the building does not still
//           need a wall. A block of floor is laid straight on from what already stands.
// Params:   world      - the world to read
//           population - population database
//           actor_row  - row of the agent
//           slice      - row of the slice
//           found_x    - receives the column along X
//           found_y    - receives the column along Y
// Returns:  false when there is nowhere to stand yet.
// Reads:    world.cell.block_type, population.structure_slice, actor.position
// Writes:   found_x, found_y
// ----------------------------------------------------------------------------
static int
construction_find_stand(const World *world,
                        const Population *population,
                        const s32 actor_row,
                        const s32 slice,
                        s32 *found_x,
                        s32 *found_y)
{
    const StructureSliceTable *table = &population->structure_slice;
    const ActorTable *actor = &population->actor;
    const s32 structure = table->structure[slice];
    const s32 x = table->x[slice];
    const s32 y = table->y[slice];
    const s32 floor = table->stand_floor[slice];
    const int is_floor = table->kind[slice] == SLICE_KIND_FLOOR;
    const s32 reach_max = is_floor ? 2 : PLAN_REACH;

    // A block of a roof is laid by an agent standing on that roof, so that it grows out
    // from the ladder that reaches it, all of it joined, and never from the roof next
    // door, which a gap would keep apart from it. The floor of a room or a hallway reaches
    // out over the air from the floor it starts from.
    const s32 found_area = is_floor ? world_find_area(world, x, y, floor) : (s32)TABLE_ROW_NONE;
    const s32 floor_area = found_area != TABLE_ROW_NONE &&
    world->area.area_type[found_area] == AREA_TYPE_FREE
        ? found_area
        : (s32)TABLE_ROW_NONE;

    for (s32 reach = 1; reach <= reach_max; ++reach)
    {
        f32 best = f32_infinity();

        for (s32 cell_y = y - reach; cell_y <= y + reach; ++cell_y)
        {
            for (s32 cell_x = x - reach; cell_x <= x + reach; ++cell_x)
            {
                const s32 far_x = s32_max(x - cell_x, cell_x - x);
                const s32 far_y = s32_max(y - cell_y, cell_y - y);

                // Routes do not cut corners, so a diagonal block of floor could be left
                // with no way on to it. A block of floor is laid from next to it, or reached
                // across a block already laid, in a straight line, so that a walkway can be
                // laid out over the air from where an agent can stand.
                if (
                    s32_max(far_x, far_y) != reach ||
                    (is_floor && far_x + far_y != reach) ||
                    (is_floor && far_x != 0 && far_y != 0) ||
                    (
                        is_floor &&
                        reach == 2 &&
                        !world_is_solid(
                            world,
                            (x + cell_x) / 2,
                            (y + cell_y) / 2,
                            table->z_min[slice]
                        )
                    ) ||
                    !world_is_standable(world, cell_x, cell_y, floor) ||
                    world_find_area(world, cell_x, cell_y, floor) == TABLE_ROW_NONE ||
                    (
                        floor_area != TABLE_ROW_NONE &&
                        world_find_area(world, cell_x, cell_y, floor) != floor_area
                    ) ||
                    (
                        population->structure.kind[structure] == (u8)STRUCTURE_KIND_HALLWAY &&
                        !population->structure.is_joined[structure] &&
                        construction_contains(
                            construction_get_bounds(&population->structure, structure),
                            cell_x,
                            cell_y
                        ) &&
                        !construction_hallway_reaches(world, population, structure, cell_x, cell_y)
                    ) ||
                    construction_column_is_needed(population, structure, cell_x, cell_y, floor)
                )
                {
                    continue;
                }

                const f32 dx = (f32)cell_x + 0.5f - actor->position[AXIS_X][actor_row];
                const f32 dy = (f32)cell_y + 0.5f - actor->position[AXIS_Y][actor_row];
                const f32 distance = dx * dx + dy * dy;

                if (distance < best)
                {
                    best = distance;
                    *found_x = cell_x;
                    *found_y = cell_y;
                }
            }
        }

        if (best < f32_infinity())
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_choose_slice
// Purpose:  Chooses the slice an agent takes on next: of the current stage's slices that
//           nobody else has taken, that can be reached and that take no more than
//           the plating allowed, the nearest.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
//           structure  - row of the project
//           parts_max  - most plating the slice may take
// Returns:  The row of the slice, or TABLE_ROW_NONE when none can be started.
// Reads:    population.structure_slice, population.tasks, world.cell.block_type,
//           actor.position
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_choose_slice(const World *world,
                          const Population *population,
                          const s32 row,
                          const s32 actor_row,
                          const s32 structure,
                          const s32 parts_max)
{
    const StructureSliceTable *slice = &population->structure_slice;
    const ActorTable *actor = &population->actor;
    const s32 first = population->structure.first_slice[structure];
    const s32 count = population->structure.slice_count[structure];
    const s32 stage = construction_find_current_stage(population, structure);
    s32 best = TABLE_ROW_NONE;
    f32 best_distance = f32_infinity();

    if (stage == TABLE_ROW_NONE)
    {
        return TABLE_ROW_NONE;
    }

    for (s32 slice_row = first; slice_row < first + count; ++slice_row)
    {
        if (
            slice->stage[slice_row] != stage ||
            slice->is_built[slice_row] ||
            construction_slice_parts(population, slice_row) > parts_max
        )
        {
            continue;
        }

        const f32 dx = (f32)slice->x[slice_row] + 0.5f - actor->position[AXIS_X][actor_row];
        const f32 dy = (f32)slice->y[slice_row] + 0.5f - actor->position[AXIS_Y][actor_row];
        const f32 distance = dx * dx + dy * dy;
        s32 x;
        s32 y;

        if (distance < best_distance &&
            !construction_slice_is_chosen(population, row, slice_row) &&
            construction_find_stand(world, population, actor_row, slice_row, &x, &y))
        {
            best = slice_row;
            best_distance = distance;
        }
    }

    return best;
}

// ----------------------------------------------------------------------------
// Function: construction_get_building
// Purpose:  Finds the project a nation is working on, starting the next if it has
//           none under way. The agent choosing grows the nation's buildings from the
//           rooms it has in sight: a nation's first room starts a building, its next
//           few are built on to it, and after that it tries one way of growing, chosen
//           at random by PLAN_GROWTH_WEIGHT, then the others, and a new building last.
//           A wing that stands apart from its building is usually joined to it by a
//           hallway first. If nothing fits from
//           what it sees, it tries again from every room of the nation; if nothing fits
//           at all, the nation waits CONSTRUCTION_RETRY_STEPS before it looks again.
// Params:   world      - the world to edit
//           population - population database
//           nation     - nation to query
//           actor_row  - row of the agent choosing
// Returns:  The row of the project, or TABLE_ROW_NONE when there is nothing left to
//           build.
// Reads:    population.structure, actor.position
// Writes:   population.random, population.nation_construction_wait; see
//           construction_start
// ----------------------------------------------------------------------------
static s32
construction_get_building(World *world,
                          Population *population,
                          const NationType nation,
                          const s32 actor_row)
{
    static s32 anchor[PLAN_ANCHOR_CAPACITY];
    static PlanLayout layout;

    const s32 unfinished = construction_find_unfinished(population, nation);

    if (unfinished != TABLE_ROW_NONE)
    {
        return unfinished;
    }

    if (
        population->nation_construction_wait[nation] > 0 ||
        !construction_may_start(population, nation)
    )
    {
        return TABLE_ROW_NONE;
    }

    const s32 rooms = construction_count_rooms(population, nation);
    s32 total = 0;

    for (s32 growth = 0; growth < PLAN_GROWTH_COUNT; ++growth)
    {
        total += PLAN_GROWTH_WEIGHT[growth];
    }

    s32 pick = random_uniform_s32(&population->random, 0, total - 1);
    s32 first = 0;

    while (pick >= PLAN_GROWTH_WEIGHT[first])
    {
        pick -= PLAN_GROWTH_WEIGHT[first];
        ++first;
    }

    // The first room starts a building and the next few are built on to it.
    if (rooms == 0)
    {
        first = PLAN_GROWTH_NEW_BUILDING;
    }
    else if (rooms < CONSTRUCTION_CORE_ROOMS)
    {
        first = PLAN_GROWTH_GROUND_ROOM;
    }

    // A wing standing apart is soon joined to its building by a hallway.
    const s32 wing = construction_find_lone_wing(population, nation);

    if (
        wing != TABLE_ROW_NONE &&
        random_uniform_s32(&population->random, 0, 99) < CONSTRUCTION_WING_JOIN_PERCENT
    )
    {
        for (s32 turn = 0; turn < PLAN_SIDE_COUNT; ++turn)
        {
            if (construction_try_hallway(world, population, nation, wing, &layout))
            {
                return construction_start(world, population, nation, &layout);
            }
        }
    }

    for (s32 sight = 0; sight < 2; ++sight)
    {
        const s32 anchor_count = sight == 0
            ? construction_list_anchors(population, nation, actor_row, anchor)
            : construction_list_anchors(population, nation, TABLE_ROW_NONE, anchor);

        // The way chosen first, then the others; a new building is tried last of all,
        // when what stands will take nothing more.
        for (s32 turn = 0; turn < PLAN_GROWTH_COUNT + 1; ++turn)
        {
            const PlanGrowth growth = turn == 0
                ? (PlanGrowth)first
                : (turn == PLAN_GROWTH_COUNT ? PLAN_GROWTH_NEW_BUILDING : (PlanGrowth)(turn - 1));

            if (
                (turn > 0 && growth == (PlanGrowth)first) ||
                (turn > 0 && turn < PLAN_GROWTH_COUNT && growth == PLAN_GROWTH_NEW_BUILDING)
            )
            {
                continue;
            }

            if (
                construction_try_growth(
                    world,
                    population,
                    nation,
                    growth,
                    anchor,
                    anchor_count,
                    &layout
                )
            )
            {
                return construction_start(world, population, nation, &layout);
            }
        }
    }

    population->nation_construction_wait[nation] = CONSTRUCTION_RETRY_STEPS;

    return TABLE_ROW_NONE;
}

// ----------------------------------------------------------------------------
// Function: construction_count_fetchers
// Purpose:  Counts the other agents of a nation already on their way with a server
//           block, or to fetch one.
// Params:   population - population database
//           row        - row of the asking agent in the task table
//           nation     - nation to count
// Returns:  The number of agents.
// Reads:    population.tasks, actor.held_block, actor.nation_type
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_count_fetchers(const Population *population,
                            const s32 row,
                            const NationType nation)
{
    const TaskTable *tasks = &population->tasks;
    const ActorTable *actor = &population->actor;
    s32 count = 0;

    for (s32 other = 0; other < tasks->row_count; ++other)
    {
        const s32 actor_row = actor_table_find_row(actor, tasks->actor_id[other]);
        int is_fetching = block_get_components(actor->held_block[actor_row]) > 0;

        for (s32 index = 0; index < tasks->task_count[other]; ++index)
        {
            is_fetching = (
                is_fetching || tasks->type[other * TASK_CAPACITY + index] == TASK_TYPE_TAKE_BLOCK
            );
        }

        count += other != row && actor->nation_type[actor_row] == (u8)nation && is_fetching;
    }

    return count;
}

// ----------------------------------------------------------------------------
// Function: construction_append_pause
// Purpose:  Has an agent wait a little before it looks again for something to do.
// Params:   population - population database
//           row        - row of the agent in the task table
// Returns:  nothing
// Reads:    nothing
// Writes:   population.tasks
// ----------------------------------------------------------------------------
static void
construction_append_pause(Population *population,
                          const s32 row)
{
    task_table_append(
        &population->tasks,
        row,
        TASK_TYPE_PAUSE,
        0,
        0,
        ROOF_FLOOR_NUMBER,
        CONSTRUCTION_IDLE_STEPS
    );
}

// ----------------------------------------------------------------------------
// Function: construction_find_cheapest_pile
// Purpose:  Finds the stash pile of a nation whose top block is worth the least. Even
//           the cheapest block gives plenty of plating, and the dear ones buy far more
//           at the trader.
// Params:   world   - the world to read
//           nation  - nation whose temple is meant
//           found_x - receives the spot along X
//           found_y - receives the spot along Y
// Returns:  false when the nation has no server blocks in its piles.
// Reads:    world.cell.block_type
// Writes:   found_x, found_y
// ----------------------------------------------------------------------------
static int
construction_find_cheapest_pile(const World *world,
                                const NationType nation,
                                s32 *found_x,
                                s32 *found_y)
{
    s32 best = 0;

    for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
    {
        s32 x;
        s32 y;

        if (!scavenge_get_stash_spot(nation, spot, &x, &y))
        {
            continue;
        }

        const s32 z = scavenge_find_top_resource(world, x, y, ROOF_FLOOR_NUMBER);

        if (z >= 0)
        {
            const s32 components = block_get_components(world_get_block_type(world, x, y, z));

            if (best == 0 || components < best)
            {
                best = components;
                *found_x = x;
                *found_y = y;
            }
        }
    }

    return best > 0;
}

// ----------------------------------------------------------------------------
// Function: construction_append_fetch
// Purpose:  Has an agent get a server block: from the platform or a pile when there is
//           one and not too many others are at it already, and otherwise by scavenging
//           for one on the floor just below the roof.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    world.cell.block_type, actor.position
// Writes:   population.tasks
// ----------------------------------------------------------------------------
static void
construction_append_fetch(const World *world,
                          Population *population,
                          const s32 row,
                          const s32 actor_row)
{
    const ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];
    s32 x;
    s32 y;

    if (
        !trade_find_platform_stock(world, nation, &x, &y) &&
        !construction_find_cheapest_pile(world, nation, &x, &y)
    )
    {
        // The floor just below the roof holds the basic server blocks, and is the nearest.
        const s32 floor_number = ROOF_FLOOR_NUMBER - 1;

        if (world_get_floor((s32)f32_floor(actor->position[AXIS_Z][actor_row])) != floor_number)
        {
            const IVec2 rim = world_get_elevator_rim(
                world_find_nearest_elevator_access(
                    actor->position[AXIS_X][actor_row],
                    actor->position[AXIS_Y][actor_row]
                )
            );

            task_table_append(
                &population->tasks,
                row,
                TASK_TYPE_WALK,
                rim.x,
                rim.y,
                floor_number,
                0
            );
        }

        task_table_append(
            &population->tasks,
            row,
            TASK_TYPE_SEARCH_RESOURCE,
            0,
            0,
            floor_number,
            0
        );

        return;
    }

    if (construction_count_fetchers(population, row, nation) >= CONSTRUCTION_FETCHERS_MAX)
    {
        construction_append_pause(population, row);
        return;
    }

    s32 beside_x;
    s32 beside_y;

    if (
        !scavenge_find_beside(
            world,
            actor,
            actor_row,
            x,
            y,
            ROOF_FLOOR_NUMBER,
            &beside_x,
            &beside_y
        )
    )
    {
        construction_append_pause(population, row);
        return;
    }

    task_table_append(
        &population->tasks,
        row,
        TASK_TYPE_WALK,
        beside_x,
        beside_y,
        ROOF_FLOOR_NUMBER,
        0
    );
    task_table_append(&population->tasks, row, TASK_TYPE_TAKE_BLOCK, x, y, ROOF_FLOOR_NUMBER, 0);
}

// ----------------------------------------------------------------------------
// Function: construction_append_station_task
// Purpose:  Has an agent go beside its nation's plating station, or where it is to
//           stand, and do a task there.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
//           type       - task to do there
// Returns:  nothing
// Reads:    world.cell.block_type, actor.position, actor.nation_type
// Writes:   population.tasks
// ----------------------------------------------------------------------------
static void
construction_append_station_task(const World *world,
                                 Population *population,
                                 const s32 row,
                                 const s32 actor_row,
                                 const TaskType type)
{
    const ActorTable *actor = &population->actor;
    const IVec3 cell = nation_get_plating_station_cell(actor->nation_type[actor_row]);
    s32 beside_x;
    s32 beside_y;

    if (
        !scavenge_find_beside(
            world,
            actor,
            actor_row,
            cell.x,
            cell.y,
            ROOF_FLOOR_NUMBER,
            &beside_x,
            &beside_y
        )
    )
    {
        construction_append_pause(population, row);
        return;
    }

    task_table_append(
        &population->tasks,
        row,
        TASK_TYPE_WALK,
        beside_x,
        beside_y,
        ROOF_FLOOR_NUMBER,
        0
    );
    task_table_append(&population->tasks, row, type, 0, 0, ROOF_FLOOR_NUMBER, 0);
}

// Documented in src/app/construction.h.
int
construction_plan(World *world,
                  Population *population,
                  const s32 row,
                  const s32 actor_row)
{
    const ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];
    const BlockType held_block = actor->held_block[actor_row];

    construction_try_finish_station(world, population, nation);

    const int station_stands = construction_station_stands(world, nation);

    if (held_block != BLOCK_TYPE_NONE)
    {
        if (
            block_get_components(held_block) > 0 &&
            construction_nation_has_work(population, nation)
        )
        {
            // The station has all its parts and only waits for someone to move off its cell.
            if (
                !station_stands &&
                population->nation_station_parts[nation] >= PLATING_STATION_PARTS
            )
            {
                construction_append_pause(population, row);
            }
            else
            {
                construction_append_station_task(
                    world,
                    population,
                    row,
                    actor_row,
                    station_stands ? TASK_TYPE_RECOVER_PLATING : TASK_TYPE_RAISE_STATION
                );
            }
        }
        else if (!scavenge_append_stash_tasks(world, population, row, actor_row))
        {
            construction_append_pause(population, row);
        }

        return true;
    }

    if (trade_agent_carries_provisions(population, actor->actor_id[actor_row]))
    {
        trade_append_store_tasks(world, population, row, actor_row);
        return true;
    }

    if (need_append_consume_tasks(world, population, row, actor_row))
    {
        return true;
    }

    // Plating left over from the last trip goes into the next slice it is enough for,
    // straight from the agent's hands; what no slice can use goes back to the nation.
    const s32 carried = construction_get_carried_plating(population, row);

    if (carried > 0)
    {
        const s32 building = station_stands
            ? construction_get_building(world, population, nation, actor_row)
            : (s32)TABLE_ROW_NONE;
        const s32 next = building == TABLE_ROW_NONE
            ? (s32)TABLE_ROW_NONE
            : construction_choose_slice(world, population, row, actor_row, building, carried);

        if (next != TABLE_ROW_NONE)
        {
            task_table_append(
                &population->tasks,
                row,
                TASK_TYPE_BUILD_SLICE,
                next,
                0,
                ROOF_FLOOR_NUMBER,
                0
            );
            return true;
        }

        construction_return_load(population, row, actor_row);
    }

    if (!construction_nation_has_work(population, nation))
    {
        return false;
    }

    if (!station_stands)
    {
        // Parts already delivered may be waiting on someone standing in the way.
        if (population->nation_station_parts[nation] >= PLATING_STATION_PARTS)
        {
            construction_append_pause(population, row);
        }
        else
        {
            construction_append_fetch(world, population, row, actor_row);
        }

        return true;
    }

    if (population->nation_plating[nation] < PLATING_PER_BLOCK)
    {
        construction_append_fetch(world, population, row, actor_row);
        return true;
    }

    const s32 structure = construction_get_building(world, population, nation, actor_row);

    // The parts of a whole slice first: a slice is never begun without them.
    const s32 slice = structure == TABLE_ROW_NONE
        ? (s32)TABLE_ROW_NONE
        : construction_choose_slice(world, population, row, actor_row, structure, PLAN_PARTS_ANY);

    if (slice == TABLE_ROW_NONE)
    {
        construction_append_pause(population, row);
        return true;
    }

    // A doorway takes nothing from the station: the agent goes straight to it.
    if (construction_slice_parts(population, slice) == 0)
    {
        task_table_append(
            &population->tasks,
            row,
            TASK_TYPE_BUILD_SLICE,
            slice,
            0,
            ROOF_FLOOR_NUMBER,
            0
        );
        return true;
    }

    if (population->nation_plating[nation] < construction_slice_parts(population, slice))
    {
        construction_append_fetch(world, population, row, actor_row);
        return true;
    }

    construction_append_station_task(world, population, row, actor_row, TASK_TYPE_FORM_SLICE);

    // The slice is the agent's from here on, so that no two take the same one.
    if (
        population->tasks.type[row * TASK_CAPACITY + population->tasks.task_count[row] - 1] ==
        TASK_TYPE_FORM_SLICE
    )
    {
        population->tasks.x[row * TASK_CAPACITY + population->tasks.task_count[row] - 1] = slice;
    }

    return true;
}

// Documented in src/app/construction.h.
const char *
construction_describe_work(const Population *population,
                           const s32 actor_id)
{
    const TaskTable *tasks = &population->tasks;
    const s32 row = task_table_find_row(tasks, actor_id);

    if (row == TABLE_ROW_NONE)
    {
        return NULL;
    }

    for (s32 index = 0; index < tasks->task_count[row]; ++index)
    {
        switch (tasks->type[row * TASK_CAPACITY + index])
        {
            case TASK_TYPE_RAISE_STATION:
                return "I'm working this server block into our plating station.";

            case TASK_TYPE_RECOVER_PLATING:
                return "I'm taking this server block to be broken down into plating.";

            case TASK_TYPE_FORM_SLICE:
                return "I'm off to get the parts for the next piece of the building.";

            case TASK_TYPE_BUILD_SLICE:
                return "I'm building up this piece of our new building.";

            default:
                break;
        }
    }

    return NULL;
}

// Documented in src/app/construction.h.
TaskStatus
construction_update_raise(World *world,
                          Population *population,
                          const s32 row,
                          const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];

    // A station with all its parts needs no more, and this block can go to plating once it
    // stands.
    if (construction_station_stands(world, nation) ||
        block_get_components(actor->held_block[actor_row]) == 0 ||
        population->nation_station_parts[nation] >= PLATING_STATION_PARTS)
    {
        return TASK_STATUS_DONE;
    }

    if (++tasks->counter[row * TASK_CAPACITY] < CONSTRUCTION_RAISE_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    actor->held_block[actor_row] = (BlockType)BLOCK_TYPE_NONE;
    population->nation_station_parts[nation] += 1;

    construction_try_finish_station(world, population, nation);

    return TASK_STATUS_DONE;
}

// Documented in src/app/construction.h.
TaskStatus
construction_update_recover(World *world,
                            Population *population,
                            const s32 row,
                            const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];
    const s32 components = block_get_components(actor->held_block[actor_row]);

    if (!construction_station_stands(world, nation))
    {
        return TASK_STATUS_FAILED;
    }

    if (components == 0)
    {
        return TASK_STATUS_DONE;
    }

    if (++tasks->counter[row * TASK_CAPACITY] < CONSTRUCTION_RECOVER_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    actor->held_block[actor_row] = (BlockType)BLOCK_TYPE_NONE;
    population->nation_plating[nation] += components * PLATING_PER_COMPONENT;

    return TASK_STATUS_DONE;
}

// Documented in src/app/construction.h.
TaskStatus
construction_update_form(World *world,
                         Population *population,
                         const s32 row,
                         const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];
    const s32 offset = row * TASK_CAPACITY;
    const s32 slice = tasks->x[offset];
    const s32 parts = construction_slice_parts(population, slice);

    // A block of floor is soon laid, so the agent takes enough for the blocks around it
    // too, as much as the nation has.
    const s32 taken = population->structure_slice.kind[slice] == SLICE_KIND_FLOOR
        ? s32_max(
              parts,
              s32_min(
                  population->nation_plating[nation],
                  CONSTRUCTION_FLOOR_BATCH * PLATING_PER_BLOCK
              )
          )
        : parts;

    // Someone else used the plating on the way here: there is no starting without it.
    if (!construction_station_stands(world, nation) || population->nation_plating[nation] < parts)
    {
        return TASK_STATUS_DONE;
    }

    if (++tasks->counter[offset] < CONSTRUCTION_FORM_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    Item plating = item_make(ITEM_TYPE_PLATING, ITEM_AMOUNT_START, ITEM_QUALITY_START);

    plating.quantity = taken;

    if (
        !inventory_table_add(
            &population->inventory,
            inventory_table_find_row(&population->inventory, tasks->actor_id[row]),
            plating
        )
    )
    {
        return TASK_STATUS_DONE;
    }

    population->nation_plating[nation] -= taken;

    // Forming is over: this task becomes the one that builds the slice.
    task_table_pop_front(tasks, row);
    task_table_push_front(tasks, row, TASK_TYPE_BUILD_SLICE, slice, 0, ROOF_FLOOR_NUMBER, 0);

    return TASK_STATUS_RUNNING;
}

// ----------------------------------------------------------------------------
// Function: construction_finish_slice
// Purpose:  Marks a slice built and moves its project on: a finished ladder makes a
//           room's roof part of the world; a finished hallway is joined to the room it
//           reaches, which makes the two buildings it joins one. When every slice is
//           built the project is finished.
// Params:   world      - the world to edit
//           population - population database
//           slice      - row of the slice
// Returns:  nothing
// Reads:    population.structure, population.structure_slice
// Writes:   population.structure, population.structure_slice; see
//           world_carve_area, world_add_door_link and world_add_floor_above
// ----------------------------------------------------------------------------
static void
construction_finish_slice(World *world,
                          Population *population,
                          const s32 slice)
{
    StructureSliceTable *table = &population->structure_slice;
    StructureTable *structures = &population->structure;
    const s32 structure = table->structure[slice];
    const IBounds2 bounds = construction_get_bounds(structures, structure);

    table->is_built[slice] = 1;

    if (table->kind[slice] == SLICE_KIND_LADDER)
    {
        world_add_floor_above(
            world,
            bounds,
            table->x[slice],
            table->y[slice],
            table->stand_floor[slice],
            table->ladder_direction[slice]
        );
    }

    const s32 stage = construction_find_current_stage(population, structure);

    if (
        structures->kind[structure] == (u8)STRUCTURE_KIND_HALLWAY &&
        stage == TABLE_ROW_NONE &&
        !structures->is_joined[structure]
    )
    {
        const s32 other = structures->other[structure];
        const s32 own_cluster = structures->cluster[structure];
        const s32 other_cluster = structures->cluster[other];

        const s32 index = structure * STRUCTURE_DOOR_COUNT + 1;
        const s32 own = area_table_find_row(&world->area, structures->area_id[structure]);
        const s32 reached = area_table_find_row(&world->area, structures->area_id[other]);

        if (own != TABLE_ROW_NONE && reached != TABLE_ROW_NONE)
        {
            world_add_door_link(
                world,
                own,
                reached,
                structures->door_x[index],
                structures->door_y[index],
                structures->door_axis[index]
            );
        }

        structures->is_joined[structure] = 1;

        // The two buildings are one from now on.
        for (s32 row = 0; row < structures->row_count; ++row)
        {
            if (structures->cluster[row] == other_cluster)
            {
                structures->cluster[row] = own_cluster;
            }
        }
    }

    if (stage == TABLE_ROW_NONE)
    {
        structures->is_complete[structure] = 1;

        // A room's roof is joined to the roofs beside it once it is all laid, so that no
        // route is planned across it before it can be walked.
        if (structures->kind[structure] == (u8)STRUCTURE_KIND_ROOM)
        {
            const s32 roof = world_find_area(
                world,
                structures->ladder_x[structure],
                structures->ladder_y[structure],
                structures->floor_number[structure] + 1
            );

            if (roof != TABLE_ROW_NONE)
            {
                world_join_neighbors(world, roof);
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Function: construction_use_plating
// Purpose:  Uses up what one cell of a slice takes of the plating an agent carries.
// Params:   population - population database
//           row        - row of the agent in the task table
// Returns:  nothing
// Reads:    population.inventory
// Writes:   population.inventory
// ----------------------------------------------------------------------------
static void
construction_use_plating(Population *population,
                         const s32 row)
{
    InventoryTable *inventory = &population->inventory;
    const s32 inventory_row = inventory_table_find_row(inventory, population->tasks.actor_id[row]);
    const s32 index = inventory_table_find_type(inventory, inventory_row, ITEM_TYPE_PLATING);

    if (index != TABLE_ROW_NONE)
    {
        Item *plating = &inventory->item[inventory_row * INVENTORY_CAPACITY + index];

        plating->quantity -= PLATING_PER_BLOCK;

        if (plating->quantity <= 0)
        {
            inventory_table_remove(inventory, inventory_row, index);
        }
    }
}

// ----------------------------------------------------------------------------
// Function: construction_block_would_box_in
// Purpose:  Tests whether a block in a cell would leave an actor next to it with no way to
//           walk off. Routes do not cut corners, so an actor at the corner of a wall going
//           up can be shut in by the two cells either side of it.
// Params:   world      - the world to read
//           population - population database
//           x          - cell along X
//           y          - cell along Y
//           z          - cell along Z
// Returns:  true when the block would shut an actor in.
// Reads:    world.cell.block_type, actor.position; population.actor_grid
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_block_would_box_in(const World *world,
                                const Population *population,
                                const s32 x,
                                const s32 y,
                                const s32 z)
{
    const ActorTable *actor = &population->actor;
    const s32 floor = world_get_floor(z);

    // Above an actor's head the block changes nothing about where it can walk.
    if (
        z >= world_get_height(floor) + 1 + WALK_CLEARANCE_Z ||
        !world_is_standable(world, x, y, floor)
    )
    {
        return false;
    }

    s32 near[ACTOR_CAPACITY];
    const s32 near_count = actor_grid_find(
        &population->actor_grid,
        floor,
        (f32)(x - 1),
        (f32)(y - 1),
        (f32)(x + 2),
        (f32)(y + 2),
        near,
        ACTOR_CAPACITY
    );

    for (s32 index = 0; index < near_count; ++index)
    {
        const s32 row = near[index];
        const s32 actor_x = (s32)f32_floor(actor->position[AXIS_X][row]);
        const s32 actor_y = (s32)f32_floor(actor->position[AXIS_Y][row]);

        // The dead need no way out.
        if (
            actor->condition[row] != ACTOR_CONDITION_ALIVE ||
            world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row])) != floor ||
            s32_max(actor_x - x, x - actor_x) + s32_max(actor_y - y, y - actor_y) != 1
        )
        {
            continue;
        }

        // A ladder is a way out in itself.
        int has_exit = world_is_ladder(world, actor_x, actor_y, world_get_height(floor) + 1);

        for (s32 direction = 0; direction < DIRECTION_UP && !has_exit; ++direction)
        {
            const s32 next_x = actor_x + DIRECTION_NORMAL[direction][AXIS_X];
            const s32 next_y = actor_y + DIRECTION_NORMAL[direction][AXIS_Y];

            has_exit = (
                (next_x != x || next_y != y) && world_is_standable(world, next_x, next_y, floor)
            );
        }

        if (!has_exit)
        {
            return true;
        }
    }

    return false;
}

// Documented in src/app/construction.h.
TaskStatus
construction_update_build(World *world,
                          Population *population,
                          const s32 row,
                          const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    ActorTable *actor = &population->actor;
    StructureSliceTable *table = &population->structure_slice;
    const NationType nation = actor->nation_type[actor_row];
    const s32 offset = row * TASK_CAPACITY;
    const s32 slice = tasks->x[offset];

    if (tasks->phase[offset] == 0)
    {
        s32 stand_x;
        s32 stand_y;

        // No way to it after all: nothing is started, and the parts go back.
        if (!construction_find_stand(world, population, actor_row, slice, &stand_x, &stand_y))
        {
            construction_return_load(population, row, actor_row);

            return TASK_STATUS_DONE;
        }

        tasks->phase[offset] = 1;

        task_table_push_front(
            tasks,
            row,
            TASK_TYPE_WALK,
            stand_x,
            stand_y,
            table->stand_floor[slice],
            0
        );

        return TASK_STATUS_RUNNING;
    }

    const s32 x = table->x[slice];
    const s32 y = table->y[slice];
    const s32 z = table->z_min[slice] + tasks->counter[offset];

    if (table->kind[slice] == SLICE_KIND_LADDER)
    {
        ladder_table_add_span(&world->ladder, x, y, z, z + 1, table->ladder_direction[slice]);
    }
    else if (table->kind[slice] == SLICE_KIND_OPENING)
    {
        world_edit_block(world, x, y, z, (BlockType)BLOCK_TYPE_NONE);
    }
    else
    {
        // Someone is standing in the cell, or would be shut in by the block, which is only for
        // a moment: wait for them. Until the first block is down there is still time to
        // choose another slice.
        if (
            held_block_cell_is_occupied(actor, &population->actor_grid, x, y, z) ||
            construction_block_would_box_in(world, population, x, y, z)
        )
        {
            if (tasks->counter[offset] == 0 && ++tasks->y[offset] > CONSTRUCTION_WAIT_MAX)
            {
                construction_return_load(population, row, actor_row);

                return TASK_STATUS_DONE;
            }

            task_table_push_front(
                tasks,
                row,
                TASK_TYPE_PAUSE,
                0,
                0,
                ROOF_FLOOR_NUMBER,
                CONSTRUCTION_WAIT_STEPS
            );

            return TASK_STATUS_RUNNING;
        }

        const int is_insignia = table->insignia_z[slice] == z;
        const int is_post = table->is_post[slice];
        const BlockType block_type =
            is_post ? population->nation_corner_post_block[nation] :
            is_insignia ? population->nation_insignia_block[nation] :
            tasks->counter[offset] == 0 ? table->base_block[slice] :
            table->block_type[slice];

        world_edit_block(world, x, y, z, block_type);

        // The generation of the design set here is kept: a later design does not
        // change what was built with this one.
        if (is_insignia || is_post)
        {
            table->insignia_block[slice] = block_type;
        }
    }

    if (table->kind[slice] != SLICE_KIND_OPENING)
    {
        construction_use_plating(population, row);
    }

    if (++tasks->counter[offset] >= table->height[slice])
    {
        construction_finish_slice(world, population, slice);

        return TASK_STATUS_DONE;
    }

    task_table_push_front(
        tasks,
        row,
        TASK_TYPE_PAUSE,
        0,
        0,
        ROOF_FLOOR_NUMBER,
        CONSTRUCTION_SET_STEPS
    );

    return TASK_STATUS_RUNNING;
}
