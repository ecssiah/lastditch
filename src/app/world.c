// ============================================================================
// File:    src/app/world.c
// Layer:   app
// Purpose: Implementation of the world database declared in app/world.h:
//          coordinate conversions, cell queries and writers, area and link
//          maintenance, and the world generation passes.
// ============================================================================

#include "app/world.h"

#include <assert.h>
#include <float.h>
#include <string.h>

#include "app/direction.h"
#include "app/nation.h"
#include "app/scavenge.h"

#include "core/log.h"
#include "core/table.h"

// Documented in src/app/world.h.
void
cell_table_init(CellTable *table,
                MemoryArena *arena)
{
    table->block_type = (BlockType *)column_reserve(
        arena,
        sizeof(BlockType),
        WORLD_VOLUME_IN_CELLS
    );
    table->direction_mask = (u8 *)column_reserve(arena, sizeof(u8), WORLD_VOLUME_IN_CELLS);

    for (s32 cell_index = 0; cell_index < WORLD_VOLUME_IN_CELLS; ++cell_index)
    {
        table->block_type[cell_index] = BLOCK_TYPE_NONE;
    }

    memset(table->direction_mask, DIRECTION_MASK_NONE, (size_t)WORLD_VOLUME_IN_CELLS * sizeof(u8));
}

// ----------------------------------------------------------------------------
// Reference: STRUCTURE_SHAPE_BOUNDARY_COUNT
// Purpose:   How a StructureShape selects cells of a region: a cell is
//            written when it lies on the region's boundary along at least
//            this many axes. 0 selects every cell, 1 the faces, 2 the edges.
// Key:       StructureShape
// Order:     rows in StructureShape order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const s32 STRUCTURE_SHAPE_BOUNDARY_COUNT[STRUCTURE_SHAPE_COUNT] =
{
    0,
    1,
    // Only the upright faces count for this shape: see world_set_shape.
    1,
    2,
    // Not used: a pyramid chooses its cells itself; see world_set_pyramid.
    0
};

// ----------------------------------------------------------------------------
// Function: world_set_pyramid
// Purpose:  Writes the shell of a pyramid: each layer is the ring of cells one and two
//           in from the edge of the layer below, starting from the region's edge, and
//           the last layer is the whole square left, its flat top. A layer's outer
//           cells stand on the inner cells of the one below, so the shell is closed
//           and hollow within.
// Params:   world      - world to edit
//           origin     - lower corner of the region
//           size       - extent of the region; its height is the pyramid's layers
//           block_type - block to store; BLOCK_TYPE_NONE carves
// Returns:  nothing
// Reads:    arguments only
// Writes:   world.cell.block_type
// ----------------------------------------------------------------------------
static void
world_set_pyramid(World *world,
                  const IVec3 origin,
                  const IVec3 size,
                  const BlockType block_type)
{
    for (s32 layer = 0; layer < size.z; ++layer)
    {
        const int is_top = layer == size.z - 1;

        for (s32 y = origin.y + layer; y < origin.y + size.y - layer; ++y)
        {
            for (s32 x = origin.x + layer; x < origin.x + size.x - layer; ++x)
            {
                // How far in from the region's edge the cell is.
                const s32 inset = s32_min(
                    s32_min(x - origin.x, origin.x + size.x - 1 - x),
                    s32_min(y - origin.y, origin.y + size.y - 1 - y)
                );

                if (is_top || inset <= layer + 1)
                {
                    world_set_block(world, x, y, origin.z + layer, block_type);
                }
            }
        }
    }
}

// Documented in src/app/world.h.
int
world_cell_coordinate_is_valid(const s32 x,
                               const s32 y,
                               const s32 z)
{
    return
        x >= 0 && x < WORLD_SIZE_IN_CELLS &&
        y >= 0 && y < WORLD_SIZE_IN_CELLS &&
        z >= 0 && z < SECTOR_HEIGHT_IN_CELLS;
}

// Documented in src/app/world.h.
int
world_sector_coordinate_is_valid(const s32 x,
                                 const s32 y)
{
    return
        x >= 0 && x < WORLD_SIZE_IN_SECTORS &&
        y >= 0 && y < WORLD_SIZE_IN_SECTORS;
}

// Documented in src/app/world.h.
s32
world_sector_coordinate_to_index(const IVec2 sector_coordinate)
{
    return sector_coordinate.x + sector_coordinate.y * WORLD_SIZE_IN_SECTORS;
}

// Documented in src/app/world.h.
IVec2
world_sector_index_to_coordinate(const s32 sector_index)
{
    return ivec2_make(
        sector_index % WORLD_SIZE_IN_SECTORS,
        sector_index / WORLD_SIZE_IN_SECTORS
    );
}

// Documented in src/app/world.h.
s32
world_cell_coordinate_to_index(const s32 x,
                               const s32 y,
                               const s32 z)
{
    return x * WORLD_STRIDE_X + y * WORLD_STRIDE_Y + z * WORLD_STRIDE_Z;
}

// Documented in src/app/world.h.
IVec3
world_cell_index_to_coordinate(const s32 cell_index)
{
    const s32 z = cell_index / WORLD_STRIDE_Z;
    const s32 y = (cell_index - z * WORLD_STRIDE_Z) / WORLD_STRIDE_Y;
    const s32 x = cell_index - z * WORLD_STRIDE_Z - y * WORLD_STRIDE_Y;

    return ivec3_make(x, y, z);
}

// Documented in src/app/world.h.
IVec2
world_cell_coordinate_to_sector_coordinate(const s32 x,
                                           const s32 y)
{
    return ivec2_make(
        x >> SECTOR_SIZE_IN_CELLS_LOG2,
        y >> SECTOR_SIZE_IN_CELLS_LOG2
    );
}

// Documented in src/app/world.h.
s32
world_cell_coordinate_to_sector_index(const s32 x,
                                      const s32 y)
{
    return world_sector_coordinate_to_index(world_cell_coordinate_to_sector_coordinate(x, y));
}

// Documented in src/app/world.h.
IVec3
world_cell_coordinate_to_local_coordinate(const s32 x,
                                          const s32 y,
                                          const s32 z)
{
    return ivec3_make(
        x & (SECTOR_SIZE_IN_CELLS - 1),
        y & (SECTOR_SIZE_IN_CELLS - 1),
        z
    );
}

// Documented in src/app/world.h.
s32
world_cell_coordinate_to_local_index(const s32 x,
                                     const s32 y,
                                     const s32 z)
{
    const IVec3 local_coordinate = world_cell_coordinate_to_local_coordinate(x, y, z);

    return
        (local_coordinate.x << (0 * SECTOR_SIZE_IN_CELLS_LOG2)) +
        (local_coordinate.y << (1 * SECTOR_SIZE_IN_CELLS_LOG2)) +
        (local_coordinate.z << (2 * SECTOR_SIZE_IN_CELLS_LOG2));
}

// Documented in src/app/world.h.
Vec3
world_cell_coordinate_to_position(const s32 x,
                                  const s32 y,
                                  const s32 z)
{
    return vec3_make((f32)x, (f32)y, (f32)z);
}

// Documented in src/app/world.h.
IVec3
world_position_to_cell_coordinate(const f32 x,
                                  const f32 y,
                                  const f32 z)
{
    return ivec3_make(
        (s32)f32_floor(x),
        (s32)f32_floor(y),
        (s32)f32_floor(z)
    );
}

// Documented in src/app/world.h.
s32
world_get_floor(const s32 z)
{
    return z / FLOOR_SIZE_Z;
}

// Documented in src/app/world.h.
s32
world_get_height(const s32 floor_number)
{
    return floor_number * FLOOR_SIZE_Z;
}

// Documented in src/app/world.h.
s32
world_get_content_level(const s32 z)
{
    if (z >= ROOF_Z)
    {
        return 0;
    }

    s32 floor_number = z / FLOOR_SIZE_Z;

    return (TOWER_FLOOR_COUNT - 1 - floor_number) * CONTENT_LEVEL_COUNT / TOWER_FLOOR_COUNT + 1;
}

// Documented in src/app/world.h.
s32
world_face_type_index_from_string(const char *face_type_string)
{
    for (s32 face_type_index = 0; face_type_index < FACE_TYPE_COUNT; ++face_type_index)
    {
        if (strcmp(face_type_string, FACE_TYPE_NAME[face_type_index]) == 0)
        {
            return face_type_index;
        }
    }

    return -1;
}

// Documented in src/app/world.h.
BlockType
world_get_block_type(const World *world,
                     const s32 x,
                     const s32 y,
                     const s32 z)
{
    assert(world_cell_coordinate_is_valid(x, y, z));

    return world->cell.block_type[world_cell_coordinate_to_index(x, y, z)];
}

// Documented in src/app/world.h.
int
world_is_solid(const World *world,
               const s32 x,
               const s32 y,
               const s32 z)
{
    if (!world_cell_coordinate_is_valid(x, y, z))
    {
        return false;
    }

    return world->cell.block_type[world_cell_coordinate_to_index(x, y, z)] != BLOCK_TYPE_NONE;
}

// Documented in src/app/world.h.
f32
world_cast_ray(const World *world,
               const Vec3 origin,
               const Vec3 direction,
               const f32 max_distance)
{
    const f32 start[3] = { origin.x, origin.y, origin.z };
    const f32 heading[3] = { direction.x, direction.y, direction.z };
    s32 cell[3];
    s32 step[3];
    // Distance along the ray at which it next crosses into a new cell on each axis.
    f32 next[3];
    // Distance along the ray between two crossings on each axis.
    f32 span[3];

    for (s32 axis = 0; axis < 3; ++axis)
    {
        cell[axis] = (s32)f32_floor(start[axis]);

        if (heading[axis] > 0.0f)
        {
            step[axis] = 1;
            span[axis] = 1.0f / heading[axis];
            next[axis] = ((f32)cell[axis] + 1.0f - start[axis]) * span[axis];
        }
        else if (heading[axis] < 0.0f)
        {
            step[axis] = -1;
            span[axis] = -1.0f / heading[axis];
            next[axis] = (start[axis] - (f32)cell[axis]) * span[axis];
        }
        else
        {
            step[axis] = 0;
            span[axis] = FLT_MAX;
            next[axis] = FLT_MAX;
        }
    }

    if (world_is_solid(world, cell[0], cell[1], cell[2]))
    {
        return 0.0f;
    }

    for (;;)
    {
        s32 axis = 0;

        if (next[1] < next[axis])
        {
            axis = 1;
        }

        if (next[2] < next[axis])
        {
            axis = 2;
        }

        const f32 distance = next[axis];

        if (distance > max_distance)
        {
            return max_distance;
        }

        cell[axis] += step[axis];
        next[axis] += span[axis];

        if (world_is_solid(world, cell[0], cell[1], cell[2]))
        {
            return distance;
        }
    }
}

// Documented in src/app/world.h.
int
world_is_clear(const World *world,
               const s32 x,
               const s32 y,
               const s32 z,
               const u8 direction_mask)
{
    for (s32 direction_index = 0; direction_index < DIRECTION_COUNT; ++direction_index)
    {
        if ((direction_mask & (1u << direction_index)) != 0)
        {
            const s32 *normal = DIRECTION_NORMAL[direction_index];

            if (world_is_solid(world, x + normal[AXIS_X], y + normal[AXIS_Y], z + normal[AXIS_Z]))
            {
                return false;
            }
        }
    }

    return true;
}

// Documented in src/app/world.h.
int
world_is_on_tower(const s32 x,
                  const s32 y,
                  const s32 floor_number)
{
    const s32 tower_max = TOWER_BORDER + TOWER_SIZE;

    if (floor_number < TOWER_FLOOR_COUNT)
    {
        return x > TOWER_BORDER && x < tower_max - 1 && y > TOWER_BORDER && y < tower_max - 1;
    }

    if (x >= TOWER_BORDER && x < tower_max && y >= TOWER_BORDER && y < tower_max)
    {
        return true;
    }

    if (floor_number != ROOF_FLOOR_NUMBER)
    {
        return false;
    }

    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        const IBounds2 platform = nation_get_platform_bounds((NationType)row);

        if (x >= platform.min.x && x < platform.max.x && y >= platform.min.y && y < platform.max.y)
        {
            return true;
        }
    }

    return false;
}

// Documented in src/app/world.h.
int
world_is_ladder(const World *world,
                const s32 x,
                const s32 y,
                const s32 z)
{
    return ladder_table_find_at(&world->ladder, x, y, z) != TABLE_ROW_NONE;
}

// Documented in src/app/world.h.
int
world_is_on_crossing(const World *world,
                     const s32 x,
                     const s32 y,
                     const s32 floor_number)
{
    const LinkTable *link = &world->link;
    const s32 cell[AXIS_COUNT] = { x, y, 0 };
    const s32 area_row = world_find_area(world, x, y, floor_number);

    if (area_row == TABLE_ROW_NONE)
    {
        return false;
    }

    // A crossing lies within the two areas its link joins, so the links of the
    // cell's own area are the only ones it can lie on.
    s32 link_count;
    const s32 *link_rows = area_link_index_get_rows(
        &world->area_link_index,
        &world->area,
        link,
        area_row,
        &link_count
    );

    for (s32 index = 0; index < link_count; ++index)
    {
        const s32 row = link_rows[index];

        if (link->link_type[row] != LINK_TYPE_WALK)
        {
            continue;
        }

        const s32 along = link->axis[row];
        const s32 across = along == AXIS_X ? AXIS_Y : AXIS_X;
        const s32 offset_across = cell[across] - link->position[across][row];
        const s32 offset_along = cell[along] - link->position[along][row];

        // The crossing runs from the cell before the border to the cell after it:
        // the lower cell across is the one at the link's position.
        if (
            offset_across >= -1 &&
            offset_across <= 2 &&
            offset_along >= -NAVIGATION_CROSSING_CLEARANCE &&
            offset_along <= NAVIGATION_CROSSING_CLEARANCE
        )
        {
            return true;
        }
    }

    return false;
}

// Documented in src/app/world.h.
int
world_is_standable(const World *world,
                   const s32 x,
                   const s32 y,
                   const s32 floor_number)
{
    const s32 z = world_get_height(floor_number) + 1;

    if (
        !world_is_on_tower(x, y, floor_number) ||
        (!world_is_solid(world, x, y, z - 1) && !world_is_ladder(world, x, y, z))
    )
    {
        return false;
    }

    for (s32 clearance = 0; clearance < WALK_CLEARANCE_Z; ++clearance)
    {
        if (world_is_solid(world, x, y, z + clearance))
        {
            return false;
        }
    }

    return true;
}

// Documented in src/app/world.h.
int
world_link_is_walkable(const World *world,
                       const s32 link_row)
{
    const LinkTable *link = &world->link;
    const s32 area_row = area_table_find_row(&world->area, link->area_1_id[link_row]);
    const s32 floor_number = world->area.floor_number[area_row];
    const s32 x = link->position[AXIS_X][link_row];
    const s32 y = link->position[AXIS_Y][link_row];

    if (link->link_type[link_row] == LINK_TYPE_VERTICAL)
    {
        const s32 other_row = area_table_find_row(&world->area, link->area_2_id[link_row]);

        return
            world_is_standable(world, x, y, floor_number) &&
            world_is_standable(world, x, y, world->area.floor_number[other_row]);
    }

    // A door is walked through from a cell before it to a cell after it; an open border
    // between two open floors only needs a cell to stand on either side of it.
    const s32 other_row = area_table_find_row(&world->area, link->area_2_id[link_row]);

    if (
        world->area.area_type[area_row] != AREA_TYPE_ROOM &&
        world->area.area_type[other_row] != AREA_TYPE_ROOM
    )
    {
        const s32 step_x = link->axis[link_row] == AXIS_Y ? 1 : 0;
        const s32 step_y = link->axis[link_row] == AXIS_X ? 1 : 0;

        return (
            world_is_standable(world, x, y, floor_number) &&
            world_is_standable(world, x + step_x, y + step_y, floor_number)
        );
    }

    return world_crossing_is_walkable(world, x, y, link->axis[link_row], floor_number);
}

// Documented in src/app/world.h.
int
world_crossing_is_walkable(const World *world,
                           const s32 x,
                           const s32 y,
                           const s32 axis,
                           const s32 floor_number)
{
    const s32 step_x = axis == AXIS_Y ? 1 : 0;
    const s32 step_y = axis == AXIS_X ? 1 : 0;

    // The position is the lower of the two cells across the border, so the
    // crossing runs from one step before it to two steps after it.
    for (s32 step = -1; step <= 2; ++step)
    {
        if (!world_is_standable(world, x + step * step_x, y + step * step_y, floor_number))
        {
            return false;
        }
    }

    return true;
}

// Documented in src/app/world.h.
s32
world_find_area(const World *world,
                const s32 x,
                const s32 y,
                const s32 floor_number)
{
    return area_floor_index_find(&world->area_floor_index, &world->area, x, y, floor_number);
}

// Documented in src/app/world.h.
void
world_set_block(World *world,
                const s32 x,
                const s32 y,
                const s32 z,
                const BlockType block_type)
{
    assert(world_cell_coordinate_is_valid(x, y, z));

    world->cell.block_type[world_cell_coordinate_to_index(x, y, z)] = block_type;
}

// ----------------------------------------------------------------------------
// Function: world_update_cell_mask
// Purpose:  Recomputes the direction mask of one cell and flags the sector that
//           contains it. Coordinates outside the world are ignored.
// Params:   world - world to update
//           x     - cell coordinate along X
//           y     - cell coordinate along Y
//           z     - cell coordinate along Z
// Returns:  nothing
// Reads:    world.cell.block_type, DIRECTION_NORMAL
// Writes:   world.cell.direction_mask, world.sector_dirty
// ----------------------------------------------------------------------------
static void
world_update_cell_mask(World *world,
                       const s32 x,
                       const s32 y,
                       const s32 z)
{
    u8 mask = DIRECTION_MASK_NONE;

    if (!world_cell_coordinate_is_valid(x, y, z))
    {
        return;
    }

    for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
    {
        const s32 *normal = DIRECTION_NORMAL[direction];

        if (!world_is_solid(world, x + normal[AXIS_X], y + normal[AXIS_Y], z + normal[AXIS_Z]))
        {
            mask |= (u8)(1u << direction);
        }
    }

    world->cell.direction_mask[world_cell_coordinate_to_index(x, y, z)] = mask;
    world->sector_dirty[world_cell_coordinate_to_sector_index(x, y)] = 1;
}

// Documented in src/app/world.h.
void
world_edit_block(World *world,
                 const s32 x,
                 const s32 y,
                 const s32 z,
                 const BlockType block_type)
{
    world_set_block(world, x, y, z, block_type);

    world_update_cell_mask(world, x, y, z);

    // A neighbour's mask, and so its visible faces, depends on this cell, and
    // that neighbour may belong to another sector.
    for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
    {
        const s32 *normal = DIRECTION_NORMAL[direction];

        world_update_cell_mask(world, x + normal[AXIS_X], y + normal[AXIS_Y], z + normal[AXIS_Z]);
    }
}

// Documented in src/app/world.h.
void
world_set_shape(World *world,
                const StructureShape shape,
                const IVec3 origin,
                const IVec3 size,
                const BlockType block_type)
{
    const IVec3 max = ivec3_make(origin.x + size.x, origin.y + size.y, origin.z + size.z);
    const s32 boundary_count_required = STRUCTURE_SHAPE_BOUNDARY_COUNT[shape];

    if (shape == STRUCTURE_SHAPE_PYRAMID)
    {
        world_set_pyramid(world, origin, size, block_type);
        return;
    }

    for (s32 cell_z = origin.z; cell_z < max.z; ++cell_z)
    {
        for (s32 cell_y = origin.y; cell_y < max.y; ++cell_y)
        {
            for (s32 cell_x = origin.x; cell_x < max.x; ++cell_x)
            {
                s32 boundary_count = 0;

                if (cell_x == origin.x || cell_x == max.x - 1)
                {
                    boundary_count++;
                }

                if (cell_y == origin.y || cell_y == max.y - 1)
                {
                    boundary_count++;
                }

                if (shape != STRUCTURE_SHAPE_WALLS && (cell_z == origin.z || cell_z == max.z - 1))
                {
                    boundary_count++;
                }

                if (boundary_count >= boundary_count_required)
                {
                    world_set_block(world, cell_x, cell_y, cell_z, block_type);
                }
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Function: world_set_cube
// Purpose:  Fills a solid box of cells with one block type; shorthand for
//           world_set_shape with STRUCTURE_SHAPE_CUBE and scalar arguments.
// Params:   world      - world to edit
//           x          - lower corner of the box along X
//           y          - lower corner of the box along Y
//           z          - lower corner of the box along Z
//           size_x     - extent of the box along X
//           size_y     - extent of the box along Y
//           size_z     - extent of the box along Z
//           block_type - block to store; BLOCK_TYPE_NONE carves
// Returns:  nothing
// Reads:    arguments only
// Writes:   world.cell.block_type
// ----------------------------------------------------------------------------
static void
world_set_cube(World *world,
               const s32 x,
               const s32 y,
               const s32 z,
               const s32 size_x,
               const s32 size_y,
               const s32 size_z,
               const BlockType block_type)
{
    world_set_shape(
        world,
        STRUCTURE_SHAPE_CUBE,
        ivec3_make(x, y, z),
        ivec3_make(size_x, size_y, size_z),
        block_type
    );
}

// Documented in src/app/world.h.
Border
world_calculate_border(const AreaRecord *area_left,
                       const AreaRecord *area_right)
{
    const IBounds2 left = area_left->bounds;
    const IBounds2 right = area_right->bounds;
    Border border;

    border.area_1_id = area_left->area_id;
    border.area_2_id = area_right->area_id;
    border.axis = AXIS_X;
    border.bounds = ibounds2_make(0, 0, 0, 0);

    if (left.max.x == right.min.x || left.min.x == right.max.x)
    {
        // The areas are side by side along X; the border runs along Y.
        const s32 overlap_y_min = s32_max(left.min.y, right.min.y);
        const s32 overlap_y_max = s32_min(left.max.y, right.max.y);

        if (overlap_y_min < overlap_y_max)
        {
            const s32 boundary_x = left.max.x == right.min.x ? left.max.x : left.min.x;

            border.axis = AXIS_Y;
            border.bounds = ibounds2_make(
                boundary_x - 1,
                overlap_y_min,
                boundary_x + 1,
                overlap_y_max
            );
        }
    }
    else if (left.max.y == right.min.y || left.min.y == right.max.y)
    {
        // The areas are side by side along Y; the border runs along X.
        const s32 overlap_x_min = s32_max(left.min.x, right.min.x);
        const s32 overlap_x_max = s32_min(left.max.x, right.max.x);

        if (overlap_x_min < overlap_x_max)
        {
            const s32 boundary_y = left.max.y == right.min.y ? left.max.y : left.min.y;

            border.axis = AXIS_X;
            border.bounds = ibounds2_make(
                overlap_x_min,
                boundary_y - 1,
                overlap_x_max,
                boundary_y + 1
            );
        }
    }

    return border;
}

// ----------------------------------------------------------------------------
// Function: world_calculate_link
// Purpose:  Turns a border into the link that marks its middle, issuing a
//           new link key.
// Params:   world  - world whose link key sequence is used
//           border - non-empty border between two areas
// Returns:  The values of the link; not yet inserted.
// Reads:    border
// Writes:   world.link.id_sequence
// ----------------------------------------------------------------------------
static LinkRecord
world_calculate_link(World *world,
                     const Border *border)
{
    const IVec2 size = ibounds2_size(border->bounds);
    LinkRecord record;

    record.link_id = sequence_next(&world->link.id_sequence);
    record.area_1_id = border->area_1_id;
    record.area_2_id = border->area_2_id;
    record.link_type = LINK_TYPE_WALK;
    record.axis = border->axis;

    if (border->axis == AXIS_X)
    {
        record.position = ivec2_make(border->bounds.min.x + size.x / 2, border->bounds.min.y);
    }
    else
    {
        assert(border->axis == AXIS_Y && "Invalid border for link calculation");

        record.position = ivec2_make(border->bounds.min.x, border->bounds.min.y + size.y / 2);
    }

    return record;
}

// Documented in src/app/world.h.
void
world_add_link(World *world,
               const LinkRecord *record)
{
    const s32 area_1_row = area_table_find_row(&world->area, record->area_1_id);
    const s32 area_2_row = area_table_find_row(&world->area, record->area_2_id);

    assert(area_1_row != TABLE_ROW_NONE);
    assert(area_2_row != TABLE_ROW_NONE);
    assert(area_1_row != area_2_row);
    assert(
        world->area.floor_number[area_2_row] - world->area.floor_number[area_1_row] ==
        (record->link_type == LINK_TYPE_VERTICAL ? 1 : 0)
    );

    (void)area_1_row;
    (void)area_2_row;

    link_table_insert(&world->link, record);
}

// Documented in src/app/world.h.
void
world_add_vertical_link(World *world,
                        const s32 x,
                        const s32 y,
                        const s32 lower_floor,
                        const u8 direction)
{
    const s32 lower_row = world_find_area(world, x, y, lower_floor);
    const s32 upper_row = world_find_area(world, x, y, lower_floor + 1);

    assert(lower_row != TABLE_ROW_NONE);
    assert(upper_row != TABLE_ROW_NONE);

    LinkRecord record;
    record.link_id = sequence_next(&world->link.id_sequence);
    record.area_1_id = world->area.area_id[lower_row];
    record.area_2_id = world->area.area_id[upper_row];
    record.link_type = LINK_TYPE_VERTICAL;
    record.axis = AXIS_Z;
    record.position = ivec2_make(x, y);

    world_add_link(world, &record);

    ladder_table_add_span(
        &world->ladder,
        x,
        y,
        world_get_height(lower_floor) + 1,
        world_get_height(lower_floor + 1) + 1 + WALK_CLEARANCE_Z,
        direction
    );
}

// Documented in src/app/world.h.
void
world_add_floor_above(World *world,
                      const IBounds2 bounds,
                      const s32 x,
                      const s32 y,
                      const s32 lower_floor,
                      const u8 direction)
{
    AreaRecord record;

    record.area_id = sequence_next(&world->area.id_sequence);
    record.area_type = AREA_TYPE_FREE;
    record.floor_number = lower_floor + 1;
    record.bounds = bounds;

    area_table_insert(&world->area, &record);

    area_floor_index_build(&world->area_floor_index, &world->area);

    world_add_vertical_link(world, x, y, lower_floor, direction);

    area_link_index_build(&world->area_link_index, &world->area, &world->link);
}

// Documented in src/app/world.h.
int
world_join_areas(World *world,
                 const s32 area_1,
                 const s32 area_2)
{
    const AreaRecord record_1 = area_table_get_record(&world->area, area_1);
    const AreaRecord record_2 = area_table_get_record(&world->area, area_2);

    assert(record_1.floor_number == record_2.floor_number);

    const Border border = world_calculate_border(&record_1, &record_2);
    const IVec2 border_size = ibounds2_size(border.bounds);

    if (border_size.x <= 0 || border_size.y <= 0)
    {
        return false;
    }

    const LinkRecord link = world_calculate_link(world, &border);

    world_add_link(world, &link);

    area_link_index_build(&world->area_link_index, &world->area, &world->link);

    return true;
}

// ----------------------------------------------------------------------------
// Function: world_areas_are_linked
// Purpose:  Tests whether two areas are joined by a link already.
// Params:   world   - world to read
//           area_1  - row of one area
//           area_2  - row of the other
// Returns:  true when a link joins them.
// Reads:    world.link, world.area_link_index
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
world_areas_are_linked(const World *world,
                       const s32 area_1,
                       const s32 area_2)
{
    const s32 id_2 = world->area.area_id[area_2];
    s32 link_count;
    const s32 *link_rows = area_link_index_get_rows(
        &world->area_link_index,
        &world->area,
        &world->link,
        area_1,
        &link_count
    );

    for (s32 index = 0; index < link_count; ++index)
    {
        if (
            world->link.area_1_id[link_rows[index]] == id_2 ||
            world->link.area_2_id[link_rows[index]] == id_2
        )
        {
            return true;
        }
    }

    return false;
}

// Documented in src/app/world.h.
void
world_join_neighbors(World *world,
                     const s32 row)
{
    const s32 id = world->area.area_id[row];
    const s32 floor_number = world->area.floor_number[row];

    if (world->area.area_type[row] != AREA_TYPE_FREE)
    {
        return;
    }

    s32 row_count;
    const s32 *row_array = area_floor_index_get_rows(
        &world->area_floor_index,
        &world->area,
        floor_number,
        &row_count
    );

    for (s32 index = 0; index < row_count; ++index)
    {
        const s32 here = area_table_find_row(&world->area, id);
        const s32 other = row_array[index];

        if (
            other == here ||
            world->area.area_type[other] != AREA_TYPE_FREE ||
            world_areas_are_linked(world, here, other)
        )
        {
            continue;
        }

        world_join_areas(world, here, other);
    }
}

// Documented in src/app/world.h.
void
world_add_door_link(World *world,
                    const s32 area_1,
                    const s32 area_2,
                    const s32 x,
                    const s32 y,
                    const s32 axis)
{
    LinkRecord record;
    record.link_id = sequence_next(&world->link.id_sequence);
    record.area_1_id = world->area.area_id[area_1];
    record.area_2_id = world->area.area_id[area_2];
    record.link_type = LINK_TYPE_WALK;
    record.axis = (Axis)axis;
    record.position = ivec2_make(x, y);

    world_add_link(world, &record);

    area_link_index_build(&world->area_link_index, &world->area, &world->link);
}

// ----------------------------------------------------------------------------
// Constants: carving
// Purpose:   Room the carving of an area keeps for what it cuts.
// ----------------------------------------------------------------------------
// Most open areas one new area can cover.
#define WORLD_CARVE_AREA_MAX 16
// Most pieces left of them.
#define WORLD_CARVE_PIECE_MAX (WORLD_CARVE_AREA_MAX * IBOUNDS2_LIST_CAPACITY)
// Most links of the areas it covers, together.
#define WORLD_CARVE_LINK_MAX 4096

// Documented in src/app/world.h.
s32
world_carve_area(World *world,
                 const IBounds2 bounds,
                 const s32 floor_number,
                 const AreaType area_type)
{
    AreaTable *area = &world->area;
    LinkTable *link = &world->link;
    s32 old_id[WORLD_CARVE_AREA_MAX];
    IBounds2 old_bounds[WORLD_CARVE_AREA_MAX];
    s32 old_count = 0;
    s32 piece_id[WORLD_CARVE_PIECE_MAX];
    IBounds2 piece_bounds[WORLD_CARVE_PIECE_MAX];
    s32 piece_old[WORLD_CARVE_PIECE_MAX];
    s32 piece_count = 0;
    s32 old_row[WORLD_CARVE_AREA_MAX];
    const s32 overlap_count = area_floor_index_find_overlapping(
        &world->area_floor_index,
        area,
        bounds,
        floor_number,
        old_row,
        WORLD_CARVE_AREA_MAX
    );

    for (s32 index = 0; index < overlap_count; ++index)
    {
        const s32 row = old_row[index];

        assert(area->area_type[row] != AREA_TYPE_ROOM);

        old_id[old_count] = area->area_id[row];
        old_bounds[old_count] = area_table_get_bounds(area, row);
        ++old_count;
    }

    // The links of the covered areas, taken from the index while it still holds, each
    // once, in descending order, so that deleting one leaves the rows of the rest.
    s32 moved_link[WORLD_CARVE_LINK_MAX];
    s32 moved_link_count = 0;

    for (s32 index = 0; index < overlap_count; ++index)
    {
        s32 touching_count = 0;
        const s32 *touching = area_link_index_get_rows(
            &world->area_link_index,
            area,
            link,
            old_row[index],
            &touching_count
        );

        for (s32 entry = 0; entry < touching_count; ++entry)
        {
            const s32 row = touching[entry];
            s32 at = moved_link_count;

            while (at > 0 && moved_link[at - 1] < row)
            {
                --at;
            }

            if (at > 0 && moved_link[at - 1] == row)
            {
                continue;
            }

            table_require_room("carved links", moved_link_count + 1, WORLD_CARVE_LINK_MAX);

            for (s32 move = moved_link_count; move > at; --move)
            {
                moved_link[move] = moved_link[move - 1];
            }

            moved_link[at] = row;
            ++moved_link_count;
        }
    }

    for (s32 old = 0; old < old_count; ++old)
    {
        const IBounds2List list = ibounds2_subtract(old_bounds[old], bounds);
        const AreaType old_type = (AreaType)area->area_type[area_table_find_row(area, old_id[old])];

        for (s32 index = 0; index < list.count; ++index)
        {
            AreaRecord record;

            assert(piece_count < WORLD_CARVE_PIECE_MAX);

            record.area_id = sequence_next(&area->id_sequence);
            record.area_type = old_type;
            record.floor_number = floor_number;
            record.bounds = list.values[index];

            area_table_insert(area, &record);

            piece_id[piece_count] = record.area_id;
            piece_bounds[piece_count] = record.bounds;
            piece_old[piece_count] = old;
            ++piece_count;
        }
    }

    AreaRecord record;
    record.area_id = sequence_next(&area->id_sequence);
    record.area_type = area_type;
    record.floor_number = floor_number;
    record.bounds = bounds;

    area_table_insert(area, &record);

    // Each link of a covered area moves to the piece its own side of the crossing is in.
    for (s32 moved = 0; moved < moved_link_count; ++moved)
    {
        const s32 row = moved_link[moved];
        int is_lost = false;

        for (s32 end = 0; end < 2; ++end)
        {
            s32 *end_id = end == 0 ? &link->area_1_id[row] : &link->area_2_id[row];

            for (s32 old = 0; old < old_count; ++old)
            {
                if (*end_id != old_id[old])
                {
                    continue;
                }

                s32 cell[AXIS_COUNT] = {
                    link->position[AXIS_X][row],
                    link->position[AXIS_Y][row],
                    0
                };

                if (link->link_type[row] == LINK_TYPE_WALK)
                {
                    const s32 across = link->axis[row] == AXIS_X ? AXIS_Y : AXIS_X;
                    const IBounds2 own = old_bounds[old];
                    const s32 low = across == AXIS_X ? own.min.x : own.min.y;
                    const s32 high = across == AXIS_X ? own.max.x : own.max.y;

                    cell[across] += cell[across] >= low && cell[across] < high ? 0 : 1;
                }

                s32 moved_to = TABLE_ROW_NONE;

                for (s32 piece = 0; piece < piece_count; ++piece)
                {
                    const IBounds2 b = piece_bounds[piece];

                    if (
                        piece_old[piece] == old &&
                        cell[AXIS_X] >= b.min.x &&
                        cell[AXIS_X] < b.max.x &&
                        cell[AXIS_Y] >= b.min.y &&
                        cell[AXIS_Y] < b.max.y
                    )
                    {
                        moved_to = piece_id[piece];
                    }
                }

                // A ladder that comes up inside the new area now comes up into it: a room
                // built right over the room below is reached by that room's ladder.
                if (
                    moved_to == TABLE_ROW_NONE &&
                    link->link_type[row] == LINK_TYPE_VERTICAL &&
                    cell[AXIS_X] >= bounds.min.x &&
                    cell[AXIS_X] < bounds.max.x &&
                    cell[AXIS_Y] >= bounds.min.y &&
                    cell[AXIS_Y] < bounds.max.y
                )
                {
                    moved_to = record.area_id;
                }

                if (moved_to == TABLE_ROW_NONE)
                {
                    is_lost = true;
                }
                else
                {
                    *end_id = moved_to;
                }
            }
        }

        if (is_lost)
        {
            link_table_delete(link, link->link_id[row]);
        }
    }

    for (s32 old = 0; old < old_count; ++old)
    {
        area_table_delete(area, old_id[old]);
    }

    area_floor_index_build(&world->area_floor_index, area);
    area_link_index_build(&world->area_link_index, area, link);

    for (s32 piece = 0; piece < piece_count; ++piece)
    {
        world_join_neighbors(world, area_table_find_row(area, piece_id[piece]));
    }

    return area_table_find_row(area, record.area_id);
}

// Documented in src/app/world.h.
IVec2
world_get_elevator_rim(const s32 access)
{
    const ElevatorAccessRecord *record = &ELEVATOR_ACCESS_TABLE[access];
    const s32 *normal = DIRECTION_NORMAL[record->direction];

    return ivec2_make(record->x + normal[AXIS_X], record->y + normal[AXIS_Y]);
}

// Documented in src/app/world.h.
s32
world_find_nearest_elevator_access(const f32 x,
                                   const f32 y)
{
    s32 nearest = 0;
    f32 nearest_distance = f32_infinity();

    for (s32 access = 0; access < ELEVATOR_ACCESS_COUNT; ++access)
    {
        const IVec2 rim = world_get_elevator_rim(access);
        const f32 dx = (f32)rim.x + 0.5f - x;
        const f32 dy = (f32)rim.y + 0.5f - y;
        const f32 distance = dx * dx + dy * dy;

        if (distance < nearest_distance)
        {
            nearest = access;
            nearest_distance = distance;
        }
    }

    return nearest;
}

// Documented in src/app/world.h.
void
world_place_area(World *world,
                 const AreaRecord *record)
{
    const AreaTable *area = &world->area;
    AreaChangeSet *change_set = &world->area_change_set;

    for (s32 row = 0; row < area->row_count; ++row)
    {
        const IBounds2 test_bounds = area_table_get_bounds(area, row);

        if (
            area->floor_number[row] != record->floor_number ||
            !ibounds2_overlaps(test_bounds, record->bounds)
        )
        {
            continue;
        }

        IBounds2List piece_list = ibounds2_subtract(test_bounds, record->bounds);

        for (s32 piece_index = 0; piece_index < piece_list.count; ++piece_index)
        {
            AreaRecord piece;

            piece.area_id = sequence_next(&world->area.id_sequence);
            piece.area_type = (AreaType)area->area_type[row];
            piece.floor_number = area->floor_number[row];
            piece.bounds = piece_list.values[piece_index];

            area_change_set_stage_insert(change_set, &piece);
        }

        area_change_set_stage_delete(change_set, area->area_id[row]);
    }

    area_change_set_stage_insert(change_set, record);
    area_change_set_apply(change_set, &world->area);
}

// Documented in src/app/world.h.
void
world_place_content(World *world,
                    const s32 floor_number)
{
    const AreaTable *area = &world->area;
    const s32 floor_z = world_get_height(floor_number);
    const s32 content_level = world_get_content_level(floor_z);
    s32 content_first = 0;
    s32 content_count = 0;

    // Select the rows of CONTENT_BLOCK_TABLE for this level; they are
    // contiguous because the table is grouped by level.
    for (s32 content_row = 0; content_row < CONTENT_BLOCK_COUNT; ++content_row)
    {
        if (CONTENT_BLOCK_TABLE[content_row].content_level == content_level)
        {
            if (content_count == 0)
            {
                content_first = content_row;
            }

            content_count++;
        }
    }

    if (content_count == 0)
    {
        return;
    }

    for (s32 row = 0; row < area->row_count; ++row)
    {
        const IBounds2 bounds = area_table_get_bounds(area, row);
        const IVec2 size = ibounds2_size(bounds);

        if (area->floor_number[row] != floor_number || area->area_type[row] != AREA_TYPE_ROOM)
        {
            continue;
        }

        // The walls take one cell and the lane beside them another, on each side;
        // the racks stand in what remains.
        const s32 inside_x = size.x - 4;
        const s32 inside_y = size.y - 4;

        if (inside_x < 1 || inside_y < 1)
        {
            continue;
        }

        // The rows run the long way of the room, an aisle between each two.
        const int rows_run_along_x = inside_x >= inside_y;
        const s32 inside_along = rows_run_along_x ? inside_x : inside_y;
        const s32 inside_across = rows_run_along_x ? inside_y : inside_x;
        const s32 row_pitch = 1 + ROOM_RACK_AISLE_WIDTH;
        const s32 row_count = (inside_across + ROOM_RACK_AISLE_WIDTH) / row_pitch;
        const s32 across_start = (
            (inside_across - (row_count * row_pitch - ROOM_RACK_AISLE_WIDTH)) / 2
        );
        // Each row is broken into racks, with a gap between each two to cross to the
        // next aisle; a room too short for one whole rack gets one as long as it allows.
        const s32 rack_pitch = ROOM_RACK_LENGTH + ROOM_RACK_GAP;
        const s32 rack_count = s32_max(1, (inside_along + ROOM_RACK_GAP) / rack_pitch);
        const s32 rack_length = s32_min(ROOM_RACK_LENGTH, inside_along);
        const s32 along_start = (inside_along - (rack_count * rack_pitch - ROOM_RACK_GAP)) / 2;

        for (s32 rack_row = 0; rack_row < row_count; ++rack_row)
        {
            const s32 across = across_start + rack_row * row_pitch;

            for (s32 rack = 0; rack < rack_count; ++rack)
            {
                const s32 along = s32_max(0, along_start + rack * rack_pitch);
                const s32 block_index = random_uniform_s32(&world->random, 0, content_count - 1);
                const s32 x = bounds.min.x + 2 + (rows_run_along_x ? along : across);
                const s32 y = bounds.min.y + 2 + (rows_run_along_x ? across : along);

                world_set_cube(
                    world,
                    x, y, floor_z + 1,
                    rows_run_along_x ? rack_length : 1,
                    rows_run_along_x ? 1 : rack_length,
                    ROOM_CONTENT_HEIGHT_MAX,
                    CONTENT_BLOCK_TABLE[content_first + block_index].block_type
                );
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Function: world_construct_wall_panel
// Purpose:  Builds one column of the tower's outer wall panelling: a run of
//           panel blocks of random length that hangs either from the bottom
//           or from the top of the floor.
// Params:   world   - world to edit
//           x       - cell coordinate of the column along X
//           y       - cell coordinate of the column along Y
//           floor_z - Z coordinate of the floor's lowest layer
// Returns:  nothing
// Reads:    arguments only
// Writes:   world.cell.block_type, world.random (two draws)
// ----------------------------------------------------------------------------
static void
world_construct_wall_panel(World *world,
                           const s32 x,
                           const s32 y,
                           const s32 floor_z)
{
    const s32 offset = random_uniform_s32(&world->random, 0, FLOOR_HEIGHT - 1);

    s32 position_z;
    s32 size_z;
    if (random_uniform_s32(&world->random, 0, 1) == 0)
    {
        position_z = floor_z + 1;
        size_z = offset;
    }
    else
    {
        position_z = floor_z + 1 + offset;
        size_z = FLOOR_HEIGHT - offset;
    }

    world_set_cube(world, x, y, position_z, 1, 1, size_z, BLOCK_TYPE_PANEL2);
}

// ----------------------------------------------------------------------------
// Function: world_construct_tower_frame
// Purpose:  Builds the fixed skeleton of the tower: the slab, edge frame, hall
//           flooring and randomly panelled outer walls of every tower floor, and
//           the roof slab with its two crossing paths. A floor's slab is also the
//           ceiling of the floor below it.
// Params:   world - world to edit
// Returns:  nothing
// Reads:    nothing
// Writes:   world.cell.block_type, world.random
// ----------------------------------------------------------------------------
static void
world_construct_tower_frame(World *world)
{
    const s32 hall_inset = TOWER_SIZE / 2 - TOWER_CENTER_HALL_SIZE / 2 + 4;
    const s32 wall_min = TOWER_BORDER;
    const s32 wall_max = TOWER_BORDER + TOWER_SIZE - 1;

    for (s32 floor_number = 0; floor_number < TOWER_FLOOR_COUNT; ++floor_number)
    {
        const s32 floor_z = floor_number * FLOOR_SIZE_Z;

        world_set_cube(
            world,
            TOWER_BORDER, TOWER_BORDER, floor_z,
            TOWER_SIZE, TOWER_SIZE, 1,
            BLOCK_TYPE_SMOOTH2
        );

        world_set_shape(
            world,
            STRUCTURE_SHAPE_WIREFRAME,
            ivec3_make(TOWER_BORDER, TOWER_BORDER, floor_z),
            ivec3_make(TOWER_SIZE, TOWER_SIZE, FLOOR_SIZE_Z),
            BLOCK_TYPE_CAUTION1
        );

        world_set_cube(
            world,
            TOWER_BORDER + 1, TOWER_BORDER + hall_inset, floor_z,
            TOWER_SIZE - 2, TOWER_CENTER_HALL_SIZE - 8, 1,
            BLOCK_TYPE_SMOOTH1
        );

        world_set_cube(
            world,
            TOWER_BORDER + hall_inset, TOWER_BORDER + 1, floor_z,
            TOWER_CENTER_HALL_SIZE - 8, TOWER_SIZE - 2, 1,
            BLOCK_TYPE_SMOOTH1
        );

        for (s32 cell_x = wall_min + 1; cell_x < wall_max; ++cell_x)
        {
            world_construct_wall_panel(world, cell_x, wall_max, floor_z);
            world_construct_wall_panel(world, cell_x, wall_min, floor_z);
        }

        for (s32 cell_y = wall_min + 1; cell_y < wall_max; ++cell_y)
        {
            world_construct_wall_panel(world, wall_max, cell_y, floor_z);
            world_construct_wall_panel(world, wall_min, cell_y, floor_z);
        }
    }

    world_set_shape(
        world,
        STRUCTURE_SHAPE_WIREFRAME,
        ivec3_make(TOWER_BORDER, TOWER_BORDER, ROOF_Z),
        ivec3_make(
            WORLD_SIZE_IN_CELLS - 2 * TOWER_BORDER,
            WORLD_SIZE_IN_CELLS - 2 * TOWER_BORDER,
            2
        ),
        BLOCK_TYPE_SMOOTH4
    );

    world_set_cube(
        world,
        TOWER_BORDER, TOWER_BORDER, ROOF_Z,
        WORLD_SIZE_IN_CELLS - 2 * TOWER_BORDER, WORLD_SIZE_IN_CELLS - 2 * TOWER_BORDER, 1,
        BLOCK_TYPE_CARVED3
    );

    world_set_cube(
        world,
        WORLD_CENTER_S32 - ROOF_PATH_WIDTH / 2, TOWER_BORDER + 1, ROOF_Z,
        ROOF_PATH_WIDTH, TOWER_SIZE - 2, 1,
        BLOCK_TYPE_SMOOTH1
    );

    world_set_cube(
        world,
        TOWER_BORDER + 1, WORLD_CENTER_S32 - ROOF_PATH_WIDTH / 2, ROOF_Z,
        TOWER_SIZE - 2, ROOF_PATH_WIDTH, 1,
        BLOCK_TYPE_SMOOTH1
    );
}

// ----------------------------------------------------------------------------
// Function: world_construct_breaches
// Purpose:  Breaks BREACHES_PER_FLOOR gaps through the outer walls of every tower
//           floor, each in a different side, BREACH_WIDTH cells wide and open from the
//           floor up to the beam under the floor above, and keeps where each is. They
//           are where hoverbikes put raiders in, so every floor always has some.
// Params:   world - world to edit
// Returns:  nothing
// Reads:    nothing
// Writes:   world.cell.block_type, world.breach
// Notes:    Draws from a stream of its own, seeded with BREACH_SEED, so the rest of
//           the world is laid out as it would be without them.
// ----------------------------------------------------------------------------
static void
world_construct_breaches(World *world)
{
    BreachTable *breach = &world->breach;
    const s32 wall_min = TOWER_BORDER;
    const s32 wall_max = TOWER_BORDER + TOWER_SIZE - 1;
    Random random;

    random_seed(&random, BREACH_SEED);

    breach->row_count = 0;

    for (s32 floor_number = 0; floor_number < TOWER_FLOOR_COUNT; ++floor_number)
    {
        const s32 floor_z = world_get_height(floor_number);
        const s32 first_side = random_uniform_s32(&random, 0, DIRECTION_UP - 1);

        for (s32 index = 0; index < BREACHES_PER_FLOOR; ++index)
        {
            const u8 direction = (u8)((first_side + index) % DIRECTION_UP);
            const int runs_y = direction == DIRECTION_EAST || direction == DIRECTION_WEST;
            const s32 *normal = DIRECTION_NORMAL[direction];
            const s32 wall = normal[AXIS_X] + normal[AXIS_Y] > 0 ? wall_max : wall_min;
            const s32 along = random_uniform_s32(
                &random,
                wall_min + BREACH_CORNER_MARGIN,
                wall_max - BREACH_CORNER_MARGIN - BREACH_WIDTH
            );
            const s32 row = breach->row_count++;

            for (s32 width = 0; width < BREACH_WIDTH; ++width)
            {
                const s32 x = runs_y ? wall : along + width;
                const s32 y = runs_y ? along + width : wall;

                for (s32 z = floor_z + 1; z < floor_z + FLOOR_HEIGHT; ++z)
                {
                    world_set_block(world, x, y, z, BLOCK_TYPE_NONE);
                }
            }

            breach->floor_number[row] = floor_number;
            breach->direction[row] = direction;
            breach->x[row] = runs_y ? wall - normal[AXIS_X] : along;
            breach->y[row] = runs_y ? along : wall - normal[AXIS_Y];
        }
    }
}

// ----------------------------------------------------------------------------
// Function: world_layout_sections
// Purpose:  Inserts one area for every row of SECTION_TABLE that has a
//           given area type, on one floor.
// Params:   world        - world to edit
//           floor_number - floor the areas are laid out on
//           include_room - true to lay out the AREA_TYPE_ROOM sections,
//                          false to lay out all the other sections
// Returns:  nothing
// Reads:    SECTION_TABLE
// Writes:   world.area
// ----------------------------------------------------------------------------
static void
world_layout_sections(World *world,
                      const s32 floor_number,
                      const int include_room)
{
    for (s32 section_index = 0; section_index < SECTION_TYPE_COUNT; ++section_index)
    {
        const SectionRecord *section = &SECTION_TABLE[section_index];
        const int is_room = section->area_type == AREA_TYPE_ROOM;

        if ((is_room && !include_room) || (!is_room && include_room))
        {
            continue;
        }

        AreaRecord record;
        record.area_id = sequence_next(&world->area.id_sequence);
        record.area_type = section->area_type;
        record.floor_number = floor_number;
        record.bounds = ibounds2_make(
            section->origin.x,
            section->origin.y,
            section->origin.x + section->size.x,
            section->origin.y + section->size.y
        );

        area_table_insert(&world->area, &record);
    }
}

// ----------------------------------------------------------------------------
// Function: world_split_areas
// Purpose:  Runs one round of room subdivision on a floor: every area of
//           the floor that is long enough is replaced by two areas, split
//           across its longer axis at a randomly offset midpoint.
// Params:   world        - world to edit
//           floor_number - floor whose areas are split
// Returns:  nothing
// Reads:    world.area
// Writes:   world.area, world.area_change_set, world.random
// Notes:    Areas are visited in key order and one random draw is made per
//           split, so the result is deterministic. The two halves receive
//           new keys and keep the type of the area they replace.
// ----------------------------------------------------------------------------
static void
world_split_areas(World *world,
                  const s32 floor_number)
{
    const AreaTable *area = &world->area;
    AreaChangeSet *change_set = &world->area_change_set;

    for (s32 row = 0; row < area->row_count; ++row)
    {
        if (area->floor_number[row] != floor_number)
        {
            continue;
        }

        s32 size_x = area->bounds_max[AXIS_X][row] - area->bounds_min[AXIS_X][row];
        s32 size_y = area->bounds_max[AXIS_Y][row] - area->bounds_min[AXIS_Y][row];

        s32 axis = size_x > size_y ? AXIS_X : AXIS_Y;
        s32 axis_size = axis == AXIS_X ? size_x : size_y;

        if (axis_size < AREA_EXPANSION_SIZE_MIN)
        {
            continue;
        }

        s32 split_offset = random_uniform_s32(&world->random, -2, AREA_EXPANSION_SIZE_MIN - 3);
        s32 split_coordinate = area->bounds_min[axis][row] + axis_size / 2 + split_offset;

        AreaRecord half = area_table_get_record(area, row);
        half.area_id = sequence_next(&world->area.id_sequence);

        if (axis == AXIS_X)
        {
            half.bounds.max.x = split_coordinate;
        }
        else
        {
            half.bounds.max.y = split_coordinate;
        }

        area_change_set_stage_insert(change_set, &half);

        half = area_table_get_record(area, row);
        half.area_id = sequence_next(&world->area.id_sequence);

        if (axis == AXIS_X)
        {
            half.bounds.min.x = split_coordinate;
        }
        else
        {
            half.bounds.min.y = split_coordinate;
        }

        area_change_set_stage_insert(change_set, &half);
        area_change_set_stage_delete(change_set, area->area_id[row]);
    }

    area_change_set_apply(change_set, &world->area);
}

// ----------------------------------------------------------------------------
// Function: world_layout_tower_areas
// Purpose:  Lays out the areas of every tower floor: the four room
//           quadrants, subdivided into rooms by repeated splitting, and
//           then the hall sections around them.
// Params:   world - world to edit
// Returns:  nothing
// Reads:    SECTION_TABLE
// Writes:   world.area, world.area_change_set, world.random
// ----------------------------------------------------------------------------
static void
world_layout_tower_areas(World *world)
{
    for (s32 floor_number = 0; floor_number < TOWER_FLOOR_COUNT; ++floor_number)
    {
        world_layout_sections(world, floor_number, true);

        for (s32 iteration = 0; iteration < AREA_EXPANSION_ITERATIONS; ++iteration)
        {
            world_split_areas(world, floor_number);
        }

        world_layout_sections(world, floor_number, false);
    }
}

// ----------------------------------------------------------------------------
// Function: world_layout_roof_areas
// Purpose:  Covers the roof with a regular 8 x 8 grid of free areas.
// Params:   world - world to edit
// Returns:  nothing
// Reads:    nothing
// Writes:   world.area
// ----------------------------------------------------------------------------
static void
world_layout_roof_areas(World *world)
{
    const s32 roof_area_size = TOWER_SIZE / 8;

    for (s32 area_y = TOWER_BORDER; area_y < TOWER_SIZE + TOWER_BORDER; area_y += roof_area_size)
    {
        for (
            s32 area_x = TOWER_BORDER;
            area_x < TOWER_SIZE + TOWER_BORDER;
            area_x += roof_area_size
        )
        {
            AreaRecord record;

            record.area_id = sequence_next(&world->area.id_sequence);
            record.area_type = AREA_TYPE_FREE;
            record.floor_number = ROOF_FLOOR_NUMBER;
            record.bounds = ibounds2_make(
                area_x,
                area_y,
                area_x + roof_area_size,
                area_y + roof_area_size
            );

            area_table_insert(&world->area, &record);
        }
    }
}

// ----------------------------------------------------------------------------
// Function: world_layout_elevator_areas
// Purpose:  Places the elevator shaft: one area at the world center on
//           every tower floor and on the roof.
// Params:   world - world to edit
// Returns:  nothing
// Reads:    world.area
// Writes:   world.area, world.area_change_set
// ----------------------------------------------------------------------------
static void
world_layout_elevator_areas(World *world)
{
    const s32 elevator_min = WORLD_CENTER_S32 - ELEVATOR_SIZE / 2;

    for (s32 floor_number = 0; floor_number < TOWER_FLOOR_COUNT + 1; ++floor_number)
    {
        AreaRecord record;

        record.area_type = AREA_TYPE_ELEVATOR_MID;

        if (floor_number == 0)
        {
            record.area_type = AREA_TYPE_ELEVATOR_BASE;
        }
        else if (floor_number == ROOF_FLOOR_NUMBER)
        {
            record.area_type = AREA_TYPE_ELEVATOR_TOP;
        }

        record.area_id = sequence_next(&world->area.id_sequence);
        record.floor_number = floor_number;
        record.bounds = ibounds2_make(
            elevator_min,
            elevator_min,
            elevator_min + ELEVATOR_SIZE,
            elevator_min + ELEVATOR_SIZE
        );

        world_place_area(world, &record);
    }
}

// ----------------------------------------------------------------------------
// Function: world_layout_territory
// Purpose:  Lays out one nation's territory on the roof, facing the nation's
//           direction: places the temple area and builds the temple (floor,
//           ceiling and four pillars), its storage block and the totems in front
//           of it, then places the platform area and builds the platform.
// Params:   world     - world to edit
//           territory - row of TERRITORY_TABLE to lay out
// Returns:  nothing
// Reads:    territory, NATION_DIRECTION, PLATFORM_STAMP_TABLE, world.area;
//           the totem cells of nation_get_totem_cell
// Writes:   world.area, world.area_change_set, world.cell.block_type
// ----------------------------------------------------------------------------
static void
world_layout_territory(World *world,
                       const TerritoryRecord *territory)
{
    const s32 pillar_offset = 2;
    const IBounds2 temple = nation_get_temple_bounds(territory->nation_type);
    const IBounds2 platform = nation_get_platform_bounds(territory->nation_type);
    const IVec2 temple_origin = temple.min;
    const IVec2 temple_size = ibounds2_size(temple);

    AreaRecord record;
    record.area_id = sequence_next(&world->area.id_sequence);
    record.area_type = AREA_TYPE_FREE;
    record.floor_number = ROOF_FLOOR_NUMBER;
    record.bounds = temple;

    world_place_area(world, &record);

    world_set_cube(
        world,
        temple_origin.x,
        temple_origin.y,
        ROOF_Z,
        temple_size.x,
        temple_size.y,
        1,
        territory->stone_block_type
    );
    world_set_cube(
        world,
        temple_origin.x + 1,
        temple_origin.y + 1,
        ROOF_Z,
        temple_size.x - 2,
        temple_size.y - 2,
        1,
        BLOCK_TYPE_SMOOTH4
    );

    // Each storey is a ceiling of the nation's stone on a pillar in each corner, standing on
    // the ceiling of the storey below. That ceiling reaches beyond it, as a patio.
    for (s32 level = 0; level < TEMPLE_FLOOR_COUNT; ++level)
    {
        const IBounds2 storey = nation_get_temple_floor_bounds(territory->nation_type, level);
        const IVec2 storey_size = ibounds2_size(storey);
        const s32 floor_z = ROOF_Z + level * FLOOR_SIZE_Z;

        world_set_cube(
            world,
            storey.min.x,
            storey.min.y,
            floor_z + FLOOR_SIZE_Z,
            storey_size.x,
            storey_size.y,
            1,
            territory->stone_block_type
        );
        world_set_cube(
            world,
            storey.min.x + 1,
            storey.min.y + 1,
            floor_z + FLOOR_SIZE_Z,
            storey_size.x - 2,
            storey_size.y - 2,
            1,
            BLOCK_TYPE_SMOOTH4
        );

        for (s32 corner = 0; corner < 4; ++corner)
        {
            const s32 pillar_x = (
                (corner & 1) == 0
                ? storey.min.x + pillar_offset
                : storey.max.x - pillar_offset - 1
            );
            const s32 pillar_y = (
                (corner & 2) == 0
                ? storey.min.y + pillar_offset
                : storey.max.y - pillar_offset - 1
            );

            world_set_cube(
                world,
                pillar_x,
                pillar_y,
                floor_z + 1,
                1,
                1,
                FLOOR_HEIGHT,
                territory->symbol_block_type
            );
        }

        // The top of this storey is one area of the floor above, reached by ladders that
        // come up through openings in it.
        if (level + 1 < TEMPLE_FLOOR_COUNT)
        {
            record.area_id = sequence_next(&world->area.id_sequence);
            record.area_type = AREA_TYPE_FREE;
            record.floor_number = ROOF_FLOOR_NUMBER + level + 1;
            record.bounds = storey;

            world_place_area(world, &record);

            for (s32 index = 0; index < TEMPLE_LADDERS_PER_FLOOR; ++index)
            {
                s32 ladder_x;
                s32 ladder_y;
                u8 direction;

                nation_get_temple_ladder(
                    territory->nation_type,
                    level,
                    index,
                    &ladder_x,
                    &ladder_y,
                    &direction
                );

                world_set_cube(
                    world,
                    ladder_x,
                    ladder_y,
                    floor_z + FLOOR_SIZE_Z,
                    1,
                    1,
                    1,
                    BLOCK_TYPE_NONE
                );
            }
        }
    }

    // The nation's food and water are kept in one block on the temple floor.
    const IVec3 storage = nation_get_storage_cell(territory->nation_type);

    world_set_cube(world, storage.x, storage.y, storage.z, 1, 1, 1, BLOCK_TYPE_STORAGE);

    // Two totems before the temple's front: a stone shaft, and on top the block
    // whose four sides show the nation's insignia.
    for (s32 totem = 0; totem < TOTEM_COUNT; ++totem)
    {
        const IVec3 base = nation_get_totem_cell(territory->nation_type, totem);

        world_set_cube(
            world,
            base.x,
            base.y,
            base.z,
            1,
            1,
            TOTEM_HEIGHT - 1,
            territory->stone_block_type
        );
        world_set_cube(
            world,
            base.x,
            base.y,
            base.z + TOTEM_HEIGHT - 1,
            1,
            1,
            1,
            territory->insignia_block_type
        );
    }

    record.area_id = sequence_next(&world->area.id_sequence);
    record.area_type = AREA_TYPE_PLATFORM;
    record.floor_number = ROOF_FLOOR_NUMBER;
    record.bounds = platform;

    world_place_area(world, &record);

    for (s32 row = 0; row < PLATFORM_STAMP_COUNT; ++row)
    {
        const PlatformStampRecord *stamp = &PLATFORM_STAMP_TABLE[row];
        const s32 depth = TOWER_SIZE / 2 + stamp->depth;
        const s32 along = stamp->along - PLATFORM_SIZE_X / 2;
        const IBounds2 box = nation_get_layout_bounds(
            territory->nation_type,
            depth,
            depth + stamp->depth_size,
            along,
            along + stamp->along_size
        );
        const IVec2 box_size = ibounds2_size(box);

        world_set_cube(
            world,
            box.min.x, box.min.y, ROOF_Z + stamp->z,
            box_size.x, box_size.y, stamp->z_size,
            stamp->block_type
        );
    }
}

// ----------------------------------------------------------------------------
// Function: world_stock_yard
// Purpose:  Stacks the server blocks a nation's yard starts with: piles of
//           YARD_STOCK_PILE_HEIGHT on the first YARD_STOCK_PILE_COUNT stash spots,
//           the cheapest and the next by turns, as scavengers would pile them.
// Params:   world       - world to edit
//           nation_type - nation whose yard is stocked
// Returns:  nothing
// Reads:    the stash spots of scavenge_get_stash_spot
// Writes:   world.cell.block_type
// ----------------------------------------------------------------------------
static void
world_stock_yard(World *world,
                 const NationType nation_type)
{
    for (s32 spot = 0; spot < YARD_STOCK_PILE_COUNT; ++spot)
    {
        const BlockType block_type = spot % 2 == 0 ? BLOCK_TYPE_SERVER1 : BLOCK_TYPE_SERVER2;
        s32 x;
        s32 y;

        if (scavenge_get_stash_spot(nation_type, spot, &x, &y))
        {
            world_set_cube(world, x, y, ROOF_Z + 1, 1, 1, YARD_STOCK_PILE_HEIGHT, block_type);
        }
    }
}

// ----------------------------------------------------------------------------
// Function: world_calculate_links
// Purpose:  Fills the link table: for every pair of areas on the same floor
//           that share a border, one link at the middle of that border. A
//           room's walls leave no way through a border shorter than
//           ROOM_LINK_BORDER_MIN, so such a pair is not linked.
// Params:   world - world to edit
// Returns:  nothing
// Reads:    world.area, world.area_floor_index
// Writes:   world.link
// Notes:    Requires an up-to-date floor index. Pairs are visited in key
//           order per floor, which determines the link keys.
// ----------------------------------------------------------------------------
static void
world_calculate_links(World *world)
{
    for (s32 floor_number = 0; floor_number < FLOOR_COUNT; ++floor_number)
    {
        s32 row_count;
        const s32 *row_array =
            area_floor_index_get_rows(
                &world->area_floor_index,
                &world->area,
                floor_number,
                &row_count
            );

        for (s32 first = 0; first < row_count; ++first)
        {
            const AreaRecord area_1 = area_table_get_record(&world->area, row_array[first]);

            for (s32 second = first + 1; second < row_count; ++second)
            {
                const AreaRecord area_2 = area_table_get_record(&world->area, row_array[second]);
                const Border border = world_calculate_border(&area_1, &area_2);
                const IVec2 border_size = ibounds2_size(border.bounds);

                if (border_size.x > 0 && border_size.y > 0)
                {
                    const s32 border_length = border.axis == AXIS_X ? border_size.x : border_size.y;
                    const int touches_room = (
                        area_1.area_type == AREA_TYPE_ROOM ||
                        area_2.area_type == AREA_TYPE_ROOM
                    );

                    if (!touches_room || border_length >= ROOM_LINK_BORDER_MIN)
                    {
                        const LinkRecord link = world_calculate_link(world, &border);

                        world_add_link(world, &link);
                    }
                }
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Function: world_construct_areas
// Purpose:  Builds the structure of every area into the cell table by
//           joining the area table with AREA_STRUCTURE_TABLE on area type.
// Params:   world - world to edit
// Returns:  nothing
// Reads:    world.area, AREA_STRUCTURE_TABLE
// Writes:   world.cell.block_type
// Notes:    Areas are built in key order and, per area, operations are
//           applied in table order.
// ----------------------------------------------------------------------------
static void
world_construct_areas(World *world)
{
    const AreaTable *area = &world->area;

    for (s32 row = 0; row < area->row_count; ++row)
    {
        const IBounds2 bounds = area_table_get_bounds(area, row);
        const IVec2 size = ibounds2_size(bounds);
        const s32 floor_z = world_get_height(area->floor_number[row]);

        for (s32 structure_row = 0; structure_row < AREA_STRUCTURE_COUNT; ++structure_row)
        {
            const AreaStructureRecord *structure = &AREA_STRUCTURE_TABLE[structure_row];

            if ((u8)structure->area_type != area->area_type[row])
            {
                continue;
            }

            world_set_shape(
                world,
                structure->shape,
                ivec3_make(
                    bounds.min.x + structure->offset_x,
                    bounds.min.y + structure->offset_y,
                    floor_z + structure->offset_z
                ),
                ivec3_make(
                    structure->scale_x * size.x + structure->extent_x,
                    structure->scale_y * size.y + structure->extent_y,
                    structure->extent_z
                ),
                structure->block_type
            );
        }
    }
}

// ----------------------------------------------------------------------------
// Function: world_construct_doors
// Purpose:  Cuts a doorway at every link that touches a room: one cell wide
//           along the border, two cells deep through the walls and two cells
//           high.
// Params:   world - world to edit
// Returns:  nothing
// Reads:    world.link, world.area
// Writes:   world.cell.block_type
// ----------------------------------------------------------------------------
static void
world_construct_doors(World *world)
{
    const LinkTable *link = &world->link;
    const AreaTable *area = &world->area;

    for (s32 row = 0; row < link->row_count; ++row)
    {
        const s32 area_1_row = area_table_find_row(area, link->area_1_id[row]);
        const s32 area_2_row = area_table_find_row(area, link->area_2_id[row]);

        if (
            area->area_type[area_1_row] != AREA_TYPE_ROOM &&
            area->area_type[area_2_row] != AREA_TYPE_ROOM
        )
        {
            continue;
        }

        s32 door_z = world_get_height(area->floor_number[area_1_row]) + 1;

        if (link->axis[row] == AXIS_X)
        {
            world_set_cube(
                world,
                link->position[AXIS_X][row], link->position[AXIS_Y][row], door_z,
                1, 2, 2,
                BLOCK_TYPE_NONE
            );
        }
        else if (link->axis[row] == AXIS_Y)
        {
            world_set_cube(
                world,
                link->position[AXIS_X][row], link->position[AXIS_Y][row], door_z,
                2, 1, 2,
                BLOCK_TYPE_NONE
            );
        }
    }
}

// ----------------------------------------------------------------------------
// Function: world_resolve_links
// Purpose:  Makes the link table agree with the built cells. An open link
//           whose middle is obstructed moves to the walkable crossing nearest
//           the middle of its border; a link with no walkable crossing is
//           deleted.
// Params:   world - world to edit
// Returns:  nothing
// Reads:    world.area, world.cell.block_type
// Writes:   world.link
// Notes:    Runs after every construction pass. Rows are visited from last to
//           first so that a delete does not move a row still to be visited.
//           A doorway cannot move, because it has already been cut.
// ----------------------------------------------------------------------------
static void
world_resolve_links(World *world)
{
    LinkTable *link = &world->link;

    for (s32 row = link->row_count - 1; row >= 0; --row)
    {
        const AreaRecord area_1 = area_table_get_record(
            &world->area,
            area_table_find_row(&world->area, link->area_1_id[row])
        );
        const AreaRecord area_2 = area_table_get_record(
            &world->area,
            area_table_find_row(&world->area, link->area_2_id[row])
        );
        const Border border = world_calculate_border(&area_1, &area_2);
        const s32 axis = link->axis[row];
        const s32 middle = link->position[axis][row];
        const s32 border_min = axis == AXIS_X ? border.bounds.min.x : border.bounds.min.y;
        const s32 border_max = axis == AXIS_X ? border.bounds.max.x : border.bounds.max.y;
        const int is_open = (
            area_1.area_type != AREA_TYPE_ROOM &&
            area_2.area_type != AREA_TYPE_ROOM
        );
        int is_walkable = world_link_is_walkable(world, row);
        s32 distance;

        for (
            distance = 1;
            is_open && !is_walkable && distance < border_max - border_min;
            ++distance
        )
        {
            for (s32 side = -1; side <= 1 && !is_walkable; side += 2)
            {
                const s32 candidate = middle + side * distance;

                if (candidate < border_min || candidate >= border_max)
                {
                    continue;
                }

                link->position[axis][row] = candidate;
                is_walkable = world_link_is_walkable(world, row);
            }
        }

        if (!is_walkable)
        {
            link_table_delete(link, link->link_id[row]);
        }
    }
}

// ----------------------------------------------------------------------------
// Function: world_calculate_elevator_links
// Purpose:  Joins every level of the elevator to the next at each of its access
//           points, each of which gets a ladder along the way. These are the only
//           links between the lower floors, and between them and the roof.
// Params:   world - world to edit
// Returns:  nothing
// Reads:    world.area, world.area_floor_index, ELEVATOR_ACCESS_TABLE
// Writes:   world.link, world.ladder
// ----------------------------------------------------------------------------
static void
world_calculate_elevator_links(World *world)
{
    for (s32 access = 0; access < ELEVATOR_ACCESS_COUNT; ++access)
    {
        const ElevatorAccessRecord *record = &ELEVATOR_ACCESS_TABLE[access];

        for (s32 floor_number = 0; floor_number < ROOF_FLOOR_NUMBER; ++floor_number)
        {
            world_add_vertical_link(world, record->x, record->y, floor_number, record->direction);
        }
    }
}

// ----------------------------------------------------------------------------
// Function: world_calculate_temple_links
// Purpose:  Joins the storeys of every temple: each has its ladders up to the next.
// Params:   world - world to edit
// Returns:  nothing
// Reads:    world.area, world.area_floor_index, TERRITORY_TABLE
// Writes:   world.link, world.ladder
// ----------------------------------------------------------------------------
static void
world_calculate_temple_links(World *world)
{
    for (s32 row = 0; row < TERRITORY_COUNT; ++row)
    {
        for (s32 level = 0; level + 1 < TEMPLE_FLOOR_COUNT; ++level)
        {
            for (s32 index = 0; index < TEMPLE_LADDERS_PER_FLOOR; ++index)
            {
                s32 x;
                s32 y;
                u8 direction;

                nation_get_temple_ladder(
                    TERRITORY_TABLE[row].nation_type,
                    level,
                    index,
                    &x,
                    &y,
                    &direction
                );

                world_add_vertical_link(world, x, y, ROOF_FLOOR_NUMBER + level, direction);
            }
        }
    }
}

// Documented in src/app/world.h.
void
world_calculate_direction_masks(World *world)
{
    const BlockType *block_type = world->cell.block_type;
    u8 *direction_mask = world->cell.direction_mask;
    s32 cell_index = 0;

    for (s32 z = 0; z < SECTOR_HEIGHT_IN_CELLS; ++z)
    {
        for (s32 y = 0; y < WORLD_SIZE_IN_CELLS; ++y)
        {
            for (s32 x = 0; x < WORLD_SIZE_IN_CELLS; ++x)
            {
                u8 mask = DIRECTION_MASK_NONE;

                for (s32 direction_index = 0; direction_index < DIRECTION_COUNT; ++direction_index)
                {
                    const s32 *normal = DIRECTION_NORMAL[direction_index];

                    const int neighbor_is_valid = world_cell_coordinate_is_valid(
                        x + normal[AXIS_X],
                        y + normal[AXIS_Y],
                        z + normal[AXIS_Z]
                    );

                    if (
                        !neighbor_is_valid ||
                        block_type[cell_index + DIRECTION_STRIDE[direction_index]] ==
                            BLOCK_TYPE_NONE
                    )
                    {
                        mask |= (u8)(1u << direction_index);
                    }
                }

                direction_mask[cell_index] = mask;

                ++cell_index;
            }
        }
    }
}

// Documented in src/app/world.h.
void
world_init_tables(World *world)
{
    MemoryArena *memory = &world->memory;

    memory_arena_init(memory, "world", WORLD_MEMORY_BYTES);

    cell_table_init(&world->cell, memory);
    area_table_init(&world->area, memory, AREA_CAPACITY);
    link_table_init(&world->link, memory, LINK_CAPACITY);
    area_floor_index_init(&world->area_floor_index, memory, AREA_CAPACITY);
    area_link_index_init(&world->area_link_index, memory, AREA_CAPACITY, LINK_CAPACITY);
    area_change_set_init(&world->area_change_set, memory, AREA_CHANGE_CAPACITY);
    item_table_init(&world->item, memory, ITEM_CAPACITY);
    ladder_table_init(&world->ladder, memory, LADDER_CAPACITY);
}

// Documented in src/app/world.h.
void
world_init(World *world)
{
    random_seed(&world->random, WORLD_SEED);
    clock_init(&world->clock);

    const MemoryArena *memory = &world->memory;

    world_init_tables(world);

    world_construct_tower_frame(world);
    world_construct_breaches(world);

    world_layout_tower_areas(world);
    world_layout_roof_areas(world);

    world_layout_elevator_areas(world);

    for (s32 row = 0; row < TERRITORY_COUNT; ++row)
    {
        world_layout_territory(world, &TERRITORY_TABLE[row]);
        world_stock_yard(world, TERRITORY_TABLE[row].nation_type);
    }

    area_floor_index_build(&world->area_floor_index, &world->area);

    world_calculate_links(world);

    world_construct_areas(world);
    world_construct_doors(world);

    world_resolve_links(world);
    world_calculate_elevator_links(world);
    world_calculate_temple_links(world);

    if (PLACE_ROOM_CONTENT)
    {
        for (s32 floor_number = 0; floor_number < TOWER_FLOOR_COUNT; ++floor_number)
        {
            world_place_content(world, floor_number);
        }
    }

    area_link_index_build(&world->area_link_index, &world->area, &world->link);

    world_calculate_direction_masks(world);

    LOG_INFO(
        "WORLD INIT: %.1f MB of %.1f MB",
        (double)memory->used / (1024.0 * 1024.0),
        (double)memory->capacity / (1024.0 * 1024.0)
    );
}

// Documented in src/app/world.h.
void
world_quit(World *world)
{
    memory_arena_quit(&world->memory);

    memset(world, 0, sizeof(*world));
}
