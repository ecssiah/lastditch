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

// Takes the cells from the world's arena and makes every cell empty.
static void
world_init_cells(World *world)
{
    world->cell = (Cell *)memory_arena_push(
        &world->memory,
        sizeof(Cell),
        WORLD_VOLUME_IN_CELLS
    );

    for (s32 cell_index = 0; cell_index < WORLD_VOLUME_IN_CELLS; ++cell_index)
    {
        world->cell[cell_index].block_type = BLOCK_TYPE_NONE;
        world->cell[cell_index].direction_mask = DIRECTION_MASK_NONE;
    }
}

// How a StructureShape selects cells of a region: a cell is written when it lies on the region's
// boundary along at least this many axes. 0 selects every cell, 1 the faces, 2 the edges.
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

// Writes the shell of a pyramid: each layer is the ring of cells one and two in from the edge of
// the layer below, starting from the region's edge, and the last layer is the whole square left,
// its flat top. A layer's outer cells stand on the inner cells of the one below, so the shell is
// closed and hollow within.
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

// Tests whether a cell coordinate lies inside the world.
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

// Tests whether a sector coordinate lies inside the world.
int
world_sector_coordinate_is_valid(const s32 x,
                                 const s32 y)
{
    return
        x >= 0 && x < WORLD_SIZE_IN_SECTORS &&
        y >= 0 && y < WORLD_SIZE_IN_SECTORS;
}

// Converts a sector coordinate to a sector index, the key of the per-sector render tables. Returns
// the sector index, 0 <= index < WORLD_AREA_IN_SECTORS.
s32
world_sector_coordinate_to_index(const IVec2 sector_coordinate)
{
    return sector_coordinate.x + sector_coordinate.y * WORLD_SIZE_IN_SECTORS;
}

// Converts a sector index back to a sector coordinate.
IVec2
world_sector_index_to_coordinate(const s32 sector_index)
{
    return ivec2_make(
        sector_index % WORLD_SIZE_IN_SECTORS,
        sector_index / WORLD_SIZE_IN_SECTORS
    );
}

// Converts a cell coordinate to a cell index, the index into World.cell.
s32
world_cell_coordinate_to_index(const s32 x,
                               const s32 y,
                               const s32 z)
{
    return x * WORLD_STRIDE_X + y * WORLD_STRIDE_Y + z * WORLD_STRIDE_Z;
}

// Converts a cell index back to a cell coordinate.
IVec3
world_cell_index_to_coordinate(const s32 cell_index)
{
    const s32 z = cell_index / WORLD_STRIDE_Z;
    const s32 y = (cell_index - z * WORLD_STRIDE_Z) / WORLD_STRIDE_Y;
    const s32 x = cell_index - z * WORLD_STRIDE_Z - y * WORLD_STRIDE_Y;

    return ivec3_make(x, y, z);
}

// Finds the sector that contains a cell column.
IVec2
world_cell_coordinate_to_sector_coordinate(const s32 x,
                                           const s32 y)
{
    return ivec2_make(
        x >> SECTOR_SIZE_IN_CELLS_LOG2,
        y >> SECTOR_SIZE_IN_CELLS_LOG2
    );
}

// Finds the index of the sector that contains a cell column.
s32
world_cell_coordinate_to_sector_index(const s32 x,
                                      const s32 y)
{
    return world_sector_coordinate_to_index(world_cell_coordinate_to_sector_coordinate(x, y));
}

// Expresses a cell coordinate relative to its sector's origin. Returns the coordinate within the
// sector; z is unchanged.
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

// Computes the index of a cell within its sector. Returns the local index, 0 <= index <
// SECTOR_VOLUME_IN_CELLS.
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

// Converts a cell coordinate to the world-space position of the cell's lower corner.
Vec3
world_cell_coordinate_to_position(const s32 x,
                                  const s32 y,
                                  const s32 z)
{
    return vec3_make((f32)x, (f32)y, (f32)z);
}

// Finds the cell that contains a world-space position. Returns the cell coordinate; may lie outside
// the world.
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

// Finds the floor that contains a height.
s32
world_get_floor(const s32 z)
{
    return z / FLOOR_SIZE_Z;
}

// Finds the height at which a floor starts.
s32
world_get_height(const s32 floor_number)
{
    return floor_number * FLOOR_SIZE_Z;
}

// Determines how valuable the room content at a height is. Lower tower floors hold higher levels;
// the roof holds none. Returns the content level: 0 for none, otherwise a level that appears in
// CONTENT_BLOCK_TABLE.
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

// Looks up a face type by name. Returns the face type whose FACE_TYPE_NAME equals the string, or
// -1.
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

// Reads the block occupying a cell. The coordinate must be valid.
BlockType
world_get_block_type(const World *world,
                     const s32 x,
                     const s32 y,
                     const s32 z)
{
    assert(world_cell_coordinate_is_valid(x, y, z));

    return world->cell[world_cell_coordinate_to_index(x, y, z)].block_type;
}

// Tests whether a cell holds a block.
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

    return world->cell[world_cell_coordinate_to_index(x, y, z)].block_type != BLOCK_TYPE_NONE;
}

// Finds how far a ray runs before it meets a block, walking the cells it passes through one by one.
// Returns the distance to the face of the first solid cell the ray enters, 0.0 when origin is in a
// solid cell, or max_distance when it meets none that near. Cells outside the world are empty, as
// for world_is_solid.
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

// Tests whether the neighbours of a cell in a set of directions are all free of blocks.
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

// Tests whether a cell column lies where navigation may go on a floor. This is the rule that makes
// every step off the tower blocked: on tower floors the outer wall line is excluded, whatever gaps
// its panels leave, and on the roof the walkable region is the tower's footprint plus the trading
// platforms.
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

// Tests whether a cell is part of a ladder.
int
world_is_ladder(const World *world,
                const s32 x,
                const s32 y,
                const s32 z)
{
    return ladder_list_find_at(&world->ladder, x, y, z) != NULL;
}

// Tests whether a cell lies where agents cross between two areas of a floor: on the line of a
// walking link, from the cell before its border to the cell after it, or within
// NAVIGATION_CROSSING_CLEARANCE of that line along the border. Routes between the two areas pass
// there, so a block placed there can cut one area off from the other.
int
world_is_on_crossing(const World *world,
                     const s32 x,
                     const s32 y,
                     const s32 floor_number)
{
    const LinkList *link_list = &world->link;
    const s32 cell[AXIS_COUNT] = { x, y, 0 };
    const Area *area = world_find_area(world, x, y, floor_number);

    if (area == NULL)
    {
        return false;
    }

    // A crossing lies within the two areas its link joins, so the links of the
    // cell's own area are the only ones it can lie on.
    s32 link_count;
    const s32 *link_indices = area_link_index_get_indices(
        &world->area_link_index,
        &world->area,
        link_list,
        area,
        &link_count
    );

    for (s32 index = 0; index < link_count; ++index)
    {
        const Link *link = &link_list->link[link_indices[index]];

        if (link->link_type != LINK_TYPE_WALK)
        {
            continue;
        }

        const s32 along = link->axis;
        const s32 across = along == AXIS_X ? AXIS_Y : AXIS_X;
        const s32 position[AXIS_COUNT] = { link->position.x, link->position.y, 0 };
        const s32 offset_across = cell[across] - position[across];
        const s32 offset_along = cell[along] - position[along];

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

// Tests whether an agent can stand in a cell column on a floor's level: the column is on the tower,
// the floor below it is solid or a ladder holds it there, and the cells above that are clear.
// Agents only ever stand at the level of a floor, so this is the single definition of walkable
// ground used by every path query.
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

// Tests whether an agent can use a link. A walk link through a room's door must satisfy
// world_crossing_is_walkable; one across an open border between two open floors needs only the
// cells either side of the border to be standable; a vertical link's column must be standable on
// the floors of both its areas.
int
world_link_is_walkable(const World *world,
                       const Link *link)
{
    const Area *area = area_list_find(&world->area, link->area_1_id);
    const s32 floor_number = area->floor_number;
    const s32 x = link->position.x;
    const s32 y = link->position.y;
    const Area *other_area = area_list_find(&world->area, link->area_2_id);

    if (link->link_type == LINK_TYPE_VERTICAL)
    {
        return
            world_is_standable(world, x, y, floor_number) &&
            world_is_standable(world, x, y, other_area->floor_number);
    }

    // A door is walked through from a cell before it to a cell after it; an open border
    // between two open floors only needs a cell to stand on either side of it.
    if (area->area_type != AREA_TYPE_ROOM && other_area->area_type != AREA_TYPE_ROOM)
    {
        const s32 step_x = link->axis == AXIS_Y ? 1 : 0;
        const s32 step_y = link->axis == AXIS_X ? 1 : 0;

        return (
            world_is_standable(world, x, y, floor_number) &&
            world_is_standable(world, x + step_x, y + step_y, floor_number)
        );
    }

    return world_crossing_is_walkable(world, x, y, link->axis, floor_number);
}

// Tests whether an agent can walk straight across a border at one place: the two cells across the
// border and the cell beyond each of them must all be standable.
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

// Finds the area that contains a cell column on a floor. Returns NULL when there is none.
Area *
world_find_area(const World *world,
                const s32 x,
                const s32 y,
                const s32 floor_number)
{
    return area_floor_index_find(&world->area_floor_index, &world->area, x, y, floor_number);
}

// Writes the block of one cell. The coordinate must be valid, and BLOCK_TYPE_NONE empties the cell.
// Does not update direction_mask; world generation recomputes all masks in its final pass.
void
world_set_block(World *world,
                const s32 x,
                const s32 y,
                const s32 z,
                const BlockType block_type)
{
    assert(world_cell_coordinate_is_valid(x, y, z));

    world->cell[world_cell_coordinate_to_index(x, y, z)].block_type = block_type;
}

// Recomputes the direction mask of one cell and flags the sector that contains it. Coordinates
// outside the world are ignored.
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

    world->cell[world_cell_coordinate_to_index(x, y, z)].direction_mask = mask;
    world->sector_dirty[world_cell_coordinate_to_sector_index(x, y)] = 1;
}

// Changes one block of the running world: writes the block, updates the direction masks it affects
// and flags the sectors to re-mesh. Everything that changes a block after world_init goes through
// here. The coordinate must be valid, and BLOCK_TYPE_NONE empties the cell.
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

// Writes one block type into the cells of a box-shaped region that a shape selects: all of them,
// the faces, the edges, or a stepped pyramid standing on its footprint. Nothing is written when any
// component of the size is not positive, and BLOCK_TYPE_NONE carves.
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

// Fills a solid box of cells with one block type; shorthand for world_set_shape with
// STRUCTURE_SHAPE_CUBE and scalar arguments.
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

// Computes the strip of cells along which two areas of one floor touch. Returns the border between
// the areas. Its bounds are empty when the areas do not share an edge of positive length.
Border
world_calculate_border(const Area *area_left,
                       const Area *area_right)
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

// Turns a border into the link that marks its middle, issuing a new link key. Returns the values of
// the link; not yet inserted. The border must not be empty.
static Link
world_calculate_link(World *world,
                     const Border *border)
{
    const IVec2 size = ibounds2_size(border->bounds);
    Link record;

    record.link_id = link_list_issue_id(&world->link);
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

// Inserts a link after checking its foreign keys: both areas must exist and differ, on the same
// floor for a walk link and on adjacent floors for a vertical link.
void
world_add_link(World *world,
               const Link *link)
{
    const Area *area_1 = area_list_find(&world->area, link->area_1_id);
    const Area *area_2 = area_list_find(&world->area, link->area_2_id);

    assert(area_1 != NULL);
    assert(area_2 != NULL);
    assert(area_1 != area_2);
    assert(
        area_2->floor_number - area_1->floor_number ==
        (link->link_type == LINK_TYPE_VERTICAL ? 1 : 0)
    );

    (void)area_1;
    (void)area_2;

    link_list_insert(&world->link, link);
}

// Joins a floor directly to the one above it at one cell column, and gives the link a ladder along
// its whole stretch, reaching far enough above the upper floor for an actor walking in there to
// touch it. This is how every vertical access point enters the graph. The column must lie in an
// area on both floors. Invalidates the area link index.
void
world_add_vertical_link(World *world,
                        const s32 x,
                        const s32 y,
                        const s32 lower_floor,
                        const u8 direction)
{
    const Area *lower_area = world_find_area(world, x, y, lower_floor);
    const Area *upper_area = world_find_area(world, x, y, lower_floor + 1);

    assert(lower_area != NULL);
    assert(upper_area != NULL);

    Link record;
    record.link_id = link_list_issue_id(&world->link);
    record.area_1_id = lower_area->area_id;
    record.area_2_id = upper_area->area_id;
    record.link_type = LINK_TYPE_VERTICAL;
    record.axis = AXIS_Z;
    record.position = ivec2_make(x, y);

    world_add_link(world, &record);

    ladder_list_add_span(
        &world->ladder,
        x,
        y,
        world_get_height(lower_floor) + 1,
        world_get_height(lower_floor + 1) + 1 + WALK_CLEARANCE_Z,
        direction
    );
}

// Makes the floor above part of a building walkable in the running world, once a ladder has gone up
// to it: gives it an area, and joins that to the floor below by the ladder's vertical link. It is
// joined to the open areas beside it by world_join_neighbors, once there is floor to cross to them.
void
world_add_floor_above(World *world,
                      const IBounds2 bounds,
                      const s32 x,
                      const s32 y,
                      const s32 lower_floor,
                      const u8 direction)
{
    Area record;

    record.area_id = area_list_issue_id(&world->area);
    record.area_type = AREA_TYPE_FREE;
    record.floor_number = lower_floor + 1;
    record.bounds = bounds;

    area_list_insert(&world->area, &record);

    area_floor_index_build(&world->area_floor_index, &world->area);

    world_add_vertical_link(world, x, y, lower_floor, direction);

    area_link_index_build(&world->area_link_index, &world->area, &world->link);
}

// Joins two areas of one floor that share a border by a walking link across the middle of it.
// Returns false, joining nothing, when they share no border.
int
world_join_areas(World *world,
                 const Area *area_1,
                 const Area *area_2)
{
    assert(area_1->floor_number == area_2->floor_number);

    const Border border = world_calculate_border(area_1, area_2);
    const IVec2 border_size = ibounds2_size(border.bounds);

    if (border_size.x <= 0 || border_size.y <= 0)
    {
        return false;
    }

    const Link link = world_calculate_link(world, &border);

    world_add_link(world, &link);

    area_link_index_build(&world->area_link_index, &world->area, &world->link);

    return true;
}

// Tests whether two areas are joined by a link already.
static int
world_areas_are_linked(const World *world,
                       const Area *area_1,
                       const Area *area_2)
{
    const s32 id_2 = area_2->area_id;
    s32 link_count;
    const s32 *link_indices = area_link_index_get_indices(
        &world->area_link_index,
        &world->area,
        &world->link,
        area_1,
        &link_count
    );

    for (s32 index = 0; index < link_count; ++index)
    {
        const Link *link = &world->link.link[link_indices[index]];

        if (link->area_1_id == id_2 || link->area_2_id == id_2)
        {
            return true;
        }
    }

    return false;
}

// Joins an open area to every open area of its floor that it shares a border with and is not yet
// joined to, by a walking link across the middle of the border.
void
world_join_neighbors(World *world,
                     Area *area)
{
    const s32 floor_number = area->floor_number;

    if (area->area_type != AREA_TYPE_FREE)
    {
        return;
    }

    s32 index_count;
    const s32 *index_array = area_floor_index_get_indices(
        &world->area_floor_index,
        &world->area,
        floor_number,
        &index_count
    );

    for (s32 index = 0; index < index_count; ++index)
    {
        Area *other = &world->area.area[index_array[index]];

        if (
            other == area ||
            other->area_type != AREA_TYPE_FREE ||
            world_areas_are_linked(world, area, other)
        )
        {
            continue;
        }

        world_join_areas(world, area, other);
    }
}

// Joins two areas of one floor by a door in the wall between them.
void
world_add_door_link(World *world,
                    const Area *area_1,
                    const Area *area_2,
                    const s32 x,
                    const s32 y,
                    const s32 axis)
{
    Link record;
    record.link_id = link_list_issue_id(&world->link);
    record.area_1_id = area_1->area_id;
    record.area_2_id = area_2->area_id;
    record.link_type = LINK_TYPE_WALK;
    record.axis = (Axis)axis;
    record.position = ivec2_make(x, y);

    world_add_link(world, &record);

    area_link_index_build(&world->area_link_index, &world->area, &world->link);
}

// Room the carving of an area keeps for what it cuts.

// Most open areas one new area can cover.
#define WORLD_CARVE_AREA_MAX 16
// Most pieces left of them.
#define WORLD_CARVE_PIECE_MAX (WORLD_CARVE_AREA_MAX * IBOUNDS2_LIST_CAPACITY)
// Most links of the areas it covers, together.
#define WORLD_CARVE_LINK_MAX 4096

// Gives a room or hallway being built an area of its own in the running world, cut out of the open
// areas of its floor that it covers. What is left of each of those becomes areas of its own,
// keeping their links, and is joined to the open areas around it. A ladder that comes up inside the
// new area comes up into it; it is joined to nothing else: its doors are joined by
// world_add_door_link. Every area it covers must be open floor, and no walking link of theirs may
// lie inside bounds.
Area *
world_carve_area(World *world,
                 const IBounds2 bounds,
                 const s32 floor_number,
                 const AreaType area_type)
{
    AreaList *area = &world->area;
    LinkList *link = &world->link;
    s32 old_id[WORLD_CARVE_AREA_MAX];
    IBounds2 old_bounds[WORLD_CARVE_AREA_MAX];
    s32 old_count = 0;
    s32 piece_id[WORLD_CARVE_PIECE_MAX];
    IBounds2 piece_bounds[WORLD_CARVE_PIECE_MAX];
    s32 piece_old[WORLD_CARVE_PIECE_MAX];
    s32 piece_count = 0;
    Area *old_area[WORLD_CARVE_AREA_MAX];
    const s32 overlap_count = area_floor_index_find_overlapping(
        &world->area_floor_index,
        area,
        bounds,
        floor_number,
        old_area,
        WORLD_CARVE_AREA_MAX
    );

    for (s32 index = 0; index < overlap_count; ++index)
    {
        assert(old_area[index]->area_type != AREA_TYPE_ROOM);

        old_id[old_count] = old_area[index]->area_id;
        old_bounds[old_count] = old_area[index]->bounds;
        ++old_count;
    }

    // The links of the covered areas, taken from the index while it still holds, each
    // once, in descending order, so that deleting one leaves the indices of the rest.
    s32 moved_link[WORLD_CARVE_LINK_MAX];
    s32 moved_link_count = 0;

    for (s32 index = 0; index < overlap_count; ++index)
    {
        s32 touching_count = 0;
        const s32 *touching = area_link_index_get_indices(
            &world->area_link_index,
            area,
            link,
            old_area[index],
            &touching_count
        );

        for (s32 entry = 0; entry < touching_count; ++entry)
        {
            const s32 link_index = touching[entry];
            s32 at = moved_link_count;

            while (at > 0 && moved_link[at - 1] < link_index)
            {
                --at;
            }

            if (at > 0 && moved_link[at - 1] == link_index)
            {
                continue;
            }

            memory_require_room("carved links", moved_link_count + 1, WORLD_CARVE_LINK_MAX);

            for (s32 move = moved_link_count; move > at; --move)
            {
                moved_link[move] = moved_link[move - 1];
            }

            moved_link[at] = link_index;
            ++moved_link_count;
        }
    }

    for (s32 old = 0; old < old_count; ++old)
    {
        const IBounds2List list = ibounds2_subtract(old_bounds[old], bounds);
        const AreaType old_type = area_list_find(area, old_id[old])->area_type;

        for (s32 index = 0; index < list.count; ++index)
        {
            Area record;

            assert(piece_count < WORLD_CARVE_PIECE_MAX);

            record.area_id = area_list_issue_id(area);
            record.area_type = old_type;
            record.floor_number = floor_number;
            record.bounds = list.values[index];

            area_list_insert(area, &record);

            piece_id[piece_count] = record.area_id;
            piece_bounds[piece_count] = record.bounds;
            piece_old[piece_count] = old;
            ++piece_count;
        }
    }

    Area record;
    record.area_id = area_list_issue_id(area);
    record.area_type = area_type;
    record.floor_number = floor_number;
    record.bounds = bounds;

    area_list_insert(area, &record);

    // Each link of a covered area moves to the piece its own side of the crossing is in.
    for (s32 moved = 0; moved < moved_link_count; ++moved)
    {
        Link *moved_row = &link->link[moved_link[moved]];
        int is_lost = false;

        for (s32 end = 0; end < 2; ++end)
        {
            s32 *end_id = end == 0 ? &moved_row->area_1_id : &moved_row->area_2_id;

            for (s32 old = 0; old < old_count; ++old)
            {
                if (*end_id != old_id[old])
                {
                    continue;
                }

                s32 cell[AXIS_COUNT] = { moved_row->position.x, moved_row->position.y, 0 };

                if (moved_row->link_type == LINK_TYPE_WALK)
                {
                    const s32 across = moved_row->axis == AXIS_X ? AXIS_Y : AXIS_X;
                    const IBounds2 own = old_bounds[old];
                    const s32 low = across == AXIS_X ? own.min.x : own.min.y;
                    const s32 high = across == AXIS_X ? own.max.x : own.max.y;

                    cell[across] += cell[across] >= low && cell[across] < high ? 0 : 1;
                }

                s32 moved_to = INDEX_NONE;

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
                    moved_to == INDEX_NONE &&
                    moved_row->link_type == LINK_TYPE_VERTICAL &&
                    cell[AXIS_X] >= bounds.min.x &&
                    cell[AXIS_X] < bounds.max.x &&
                    cell[AXIS_Y] >= bounds.min.y &&
                    cell[AXIS_Y] < bounds.max.y
                )
                {
                    moved_to = record.area_id;
                }

                if (moved_to == INDEX_NONE)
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
            link_list_delete(link, moved_row->link_id);
        }
    }

    for (s32 old = 0; old < old_count; ++old)
    {
        area_list_delete(area, old_id[old]);
    }

    area_floor_index_build(&world->area_floor_index, area);
    area_link_index_build(&world->area_link_index, area, link);

    for (s32 piece = 0; piece < piece_count; ++piece)
    {
        world_join_neighbors(world, area_list_find(area, piece_id[piece]));
    }

    return area_list_find(area, record.area_id);
}

// Finds the cell of the rim next to an access point of the elevator, where an actor steps on and
// off its ladder. It is walkable on every floor.
IVec2
world_get_elevator_rim(const s32 access)
{
    const ElevatorAccessRecord *record = &ELEVATOR_ACCESS_TABLE[access];
    const s32 *normal = DIRECTION_NORMAL[record->direction];

    return ivec2_make(record->x + normal[AXIS_X], record->y + normal[AXIS_Y]);
}

// Finds the access point of the elevator nearest to a position. Returns the row of
// ELEVATOR_ACCESS_TABLE; the first of those equally near.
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

// Inserts an area and keeps the floor partitioned: every existing area of the same floor that the
// new area overlaps is replaced by the pieces of it that remain outside the new area. The record's
// area_id must already have been issued by area_list_issue_id. The remaining pieces keep
// the type of the area they came from and receive new keys. Invalidates both area indexes.
void
world_place_area(World *world,
                 const Area *record)
{
    const AreaList *area = &world->area;
    AreaChangeSet *change_set = &world->area_change_set;

    for (s32 index = 0; index < area->count; ++index)
    {
        const Area *test_area = &area->area[index];
        const IBounds2 test_bounds = test_area->bounds;

        if (
            test_area->floor_number != record->floor_number ||
            !ibounds2_overlaps(test_bounds, record->bounds)
        )
        {
            continue;
        }

        IBounds2List piece_list = ibounds2_subtract(test_bounds, record->bounds);

        for (s32 piece_index = 0; piece_index < piece_list.count; ++piece_index)
        {
            Area piece;

            piece.area_id = area_list_issue_id(&world->area);
            piece.area_type = test_area->area_type;
            piece.floor_number = test_area->floor_number;
            piece.bounds = piece_list.values[piece_index];

            area_change_set_stage_insert(change_set, &piece);
        }

        area_change_set_stage_delete(change_set, test_area->area_id);
    }

    area_change_set_stage_insert(change_set, record);
    area_change_set_apply(change_set, &world->area);
}

// Fills the rooms of one floor with rows of server racks, as in a data hall: the rows run the long
// way of each room, ROOM_RACK_AISLE_WIDTH apart, centered in it, and each is broken into racks of
// ROOM_RACK_LENGTH with a gap of ROOM_RACK_GAP between them to cross from aisle to aisle. Every
// rack is ROOM_CONTENT_HEIGHT_MAX high and of one block type, drawn from CONTENT_BLOCK_TABLE by the
// floor's content level, so deeper floors hold better servers. The racks stand at least two cells
// from the walls, so the lane along each wall stays clear: no rack can block a door or seal off
// part of a room.
void
world_place_content(World *world,
                    const s32 floor_number)
{
    const AreaList *area = &world->area;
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

    for (s32 index = 0; index < area->count; ++index)
    {
        const IBounds2 bounds = area->area[index].bounds;
        const IVec2 size = ibounds2_size(bounds);

        if (
            area->area[index].floor_number != floor_number ||
            area->area[index].area_type != AREA_TYPE_ROOM
        )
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

// Builds one column of the tower's outer wall panelling: a run of panel blocks of random length
// that hangs either from the bottom or from the top of the floor.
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

// Builds the fixed skeleton of the tower: the slab, edge frame, hall flooring and randomly panelled
// outer walls of every tower floor, and the roof slab with its two crossing paths. A floor's slab
// is also the ceiling of the floor below it.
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

// Breaks BREACHES_PER_FLOOR gaps through the outer walls of every tower floor, each in a different
// side, BREACH_WIDTH cells wide and open from the floor up to the beam under the floor above, and
// keeps where each is. They are where hoverbikes put raiders in, so every floor always has some.
// Draws from a stream of its own, seeded with BREACH_SEED, so the rest of the world is laid out as
// it would be without them.
static void
world_construct_breaches(World *world)
{
    const s32 wall_min = TOWER_BORDER;
    const s32 wall_max = TOWER_BORDER + TOWER_SIZE - 1;
    Random random;

    random_seed(&random, BREACH_SEED);

    world->breach_count = 0;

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
            Breach *breach = &world->breach[world->breach_count++];

            for (s32 width = 0; width < BREACH_WIDTH; ++width)
            {
                const s32 x = runs_y ? wall : along + width;
                const s32 y = runs_y ? along + width : wall;

                for (s32 z = floor_z + 1; z < floor_z + FLOOR_HEIGHT; ++z)
                {
                    world_set_block(world, x, y, z, BLOCK_TYPE_NONE);
                }
            }

            breach->floor_number = floor_number;
            breach->direction = direction;
            breach->x = runs_y ? wall - normal[AXIS_X] : along;
            breach->y = runs_y ? along : wall - normal[AXIS_Y];
        }
    }
}

// Inserts one area for every row of SECTION_TABLE that has a given area type, on one floor.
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

        Area record;
        record.area_id = area_list_issue_id(&world->area);
        record.area_type = section->area_type;
        record.floor_number = floor_number;
        record.bounds = ibounds2_make(
            section->origin.x,
            section->origin.y,
            section->origin.x + section->size.x,
            section->origin.y + section->size.y
        );

        area_list_insert(&world->area, &record);
    }
}

// Runs one round of room subdivision on a floor: every area of the floor that is long enough is
// replaced by two areas, split across its longer axis at a randomly offset midpoint. Areas are
// visited in key order and one random draw is made per split, so the result is deterministic. The
// two halves receive new keys and keep the type of the area they replace.
static void
world_split_areas(World *world,
                  const s32 floor_number)
{
    const AreaList *area = &world->area;
    AreaChangeSet *change_set = &world->area_change_set;

    for (s32 index = 0; index < area->count; ++index)
    {
        const Area *whole = &area->area[index];

        if (whole->floor_number != floor_number)
        {
            continue;
        }

        s32 size_x = whole->bounds.max.x - whole->bounds.min.x;
        s32 size_y = whole->bounds.max.y - whole->bounds.min.y;

        s32 axis = size_x > size_y ? AXIS_X : AXIS_Y;
        s32 axis_size = axis == AXIS_X ? size_x : size_y;

        if (axis_size < AREA_EXPANSION_SIZE_MIN)
        {
            continue;
        }

        s32 split_offset = random_uniform_s32(&world->random, -2, AREA_EXPANSION_SIZE_MIN - 3);
        s32 split_coordinate =
            (axis == AXIS_X ? whole->bounds.min.x : whole->bounds.min.y) +
            axis_size / 2 +
            split_offset;

        Area half = *whole;
        half.area_id = area_list_issue_id(&world->area);

        if (axis == AXIS_X)
        {
            half.bounds.max.x = split_coordinate;
        }
        else
        {
            half.bounds.max.y = split_coordinate;
        }

        area_change_set_stage_insert(change_set, &half);

        half = *whole;
        half.area_id = area_list_issue_id(&world->area);

        if (axis == AXIS_X)
        {
            half.bounds.min.x = split_coordinate;
        }
        else
        {
            half.bounds.min.y = split_coordinate;
        }

        area_change_set_stage_insert(change_set, &half);
        area_change_set_stage_delete(change_set, whole->area_id);
    }

    area_change_set_apply(change_set, &world->area);
}

// Lays out the areas of every tower floor: the four room quadrants, subdivided into rooms by
// repeated splitting, and then the hall sections around them.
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

// Covers the roof with a regular 8 x 8 grid of free areas.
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
            Area record;

            record.area_id = area_list_issue_id(&world->area);
            record.area_type = AREA_TYPE_FREE;
            record.floor_number = ROOF_FLOOR_NUMBER;
            record.bounds = ibounds2_make(
                area_x,
                area_y,
                area_x + roof_area_size,
                area_y + roof_area_size
            );

            area_list_insert(&world->area, &record);
        }
    }
}

// Places the elevator shaft: one area at the world center on every tower floor and on the roof.
static void
world_layout_elevator_areas(World *world)
{
    const s32 elevator_min = WORLD_CENTER_S32 - ELEVATOR_SIZE / 2;

    for (s32 floor_number = 0; floor_number < TOWER_FLOOR_COUNT + 1; ++floor_number)
    {
        Area record;

        record.area_type = AREA_TYPE_ELEVATOR_MID;

        if (floor_number == 0)
        {
            record.area_type = AREA_TYPE_ELEVATOR_BASE;
        }
        else if (floor_number == ROOF_FLOOR_NUMBER)
        {
            record.area_type = AREA_TYPE_ELEVATOR_TOP;
        }

        record.area_id = area_list_issue_id(&world->area);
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

// Lays out one nation's territory on the roof, facing the nation's direction: places the temple
// area and builds the temple (floor, ceiling and four pillars), its storage block and the totems in
// front of it, then places the platform area and builds the platform.
static void
world_layout_territory(World *world,
                       const TerritoryRecord *territory)
{
    const s32 pillar_offset = 2;
    const IBounds2 temple = nation_get_temple_bounds(territory->nation_type);
    const IBounds2 platform = nation_get_platform_bounds(territory->nation_type);
    const IVec2 temple_origin = temple.min;
    const IVec2 temple_size = ibounds2_size(temple);

    Area record;
    record.area_id = area_list_issue_id(&world->area);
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
            record.area_id = area_list_issue_id(&world->area);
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

    record.area_id = area_list_issue_id(&world->area);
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

// Stacks the server blocks a nation's yard starts with: piles of YARD_STOCK_PILE_HEIGHT on the
// first YARD_STOCK_PILE_COUNT stash spots, the cheapest and the next by turns, as scavengers would
// pile them.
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

// Fills the link list: for every pair of areas on the same floor that share a border, one link at
// the middle of that border. A room's walls leave no way through a border shorter than
// ROOM_LINK_BORDER_MIN, so such a pair is not linked. Requires an up-to-date floor index. Pairs are
// visited in key order per floor, which determines the link keys.
static void
world_calculate_links(World *world)
{
    for (s32 floor_number = 0; floor_number < FLOOR_COUNT; ++floor_number)
    {
        s32 index_count;
        const s32 *index_array =
            area_floor_index_get_indices(
                &world->area_floor_index,
                &world->area,
                floor_number,
                &index_count
            );

        for (s32 first = 0; first < index_count; ++first)
        {
            const Area *area_1 = &world->area.area[index_array[first]];

            for (s32 second = first + 1; second < index_count; ++second)
            {
                const Area *area_2 = &world->area.area[index_array[second]];
                const Border border = world_calculate_border(area_1, area_2);
                const IVec2 border_size = ibounds2_size(border.bounds);

                if (border_size.x > 0 && border_size.y > 0)
                {
                    const s32 border_length = border.axis == AXIS_X ? border_size.x : border_size.y;
                    const int touches_room = (
                        area_1->area_type == AREA_TYPE_ROOM ||
                        area_2->area_type == AREA_TYPE_ROOM
                    );

                    if (!touches_room || border_length >= ROOM_LINK_BORDER_MIN)
                    {
                        const Link link = world_calculate_link(world, &border);

                        world_add_link(world, &link);
                    }
                }
            }
        }
    }
}

// Builds the structure of every area into the cells by joining the area list with
// AREA_STRUCTURE_TABLE on area type. Areas are built in key order and, per area, operations are
// applied in table order.
static void
world_construct_areas(World *world)
{
    const AreaList *area = &world->area;

    for (s32 index = 0; index < area->count; ++index)
    {
        const IBounds2 bounds = area->area[index].bounds;
        const IVec2 size = ibounds2_size(bounds);
        const s32 floor_z = world_get_height(area->area[index].floor_number);

        for (s32 structure_row = 0; structure_row < AREA_STRUCTURE_COUNT; ++structure_row)
        {
            const AreaStructureRecord *structure = &AREA_STRUCTURE_TABLE[structure_row];

            if (structure->area_type != area->area[index].area_type)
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

// Cuts a doorway at every link that touches a room: one cell wide along the border, two cells deep
// through the walls and two cells high.
static void
world_construct_doors(World *world)
{
    const LinkList *link_list = &world->link;
    const AreaList *area_list = &world->area;

    for (s32 index = 0; index < link_list->count; ++index)
    {
        const Link *link = &link_list->link[index];
        const Area *area_1 = area_list_find(area_list, link->area_1_id);
        const Area *area_2 = area_list_find(area_list, link->area_2_id);

        if (area_1->area_type != AREA_TYPE_ROOM && area_2->area_type != AREA_TYPE_ROOM)
        {
            continue;
        }

        s32 door_z = world_get_height(area_1->floor_number) + 1;

        if (link->axis == AXIS_X)
        {
            world_set_cube(
                world,
                link->position.x, link->position.y, door_z,
                1, 2, 2,
                BLOCK_TYPE_NONE
            );
        }
        else if (link->axis == AXIS_Y)
        {
            world_set_cube(
                world,
                link->position.x, link->position.y, door_z,
                2, 1, 2,
                BLOCK_TYPE_NONE
            );
        }
    }
}

// Makes the link list agree with the built cells. An open link whose middle is obstructed moves to
// the walkable crossing nearest the middle of its border; a link with no walkable crossing is
// deleted. Runs after every construction pass. Links are visited from last to first so that a
// delete does not move one still to be visited. A doorway cannot move, because it has already been
// cut.
static void
world_resolve_links(World *world)
{
    LinkList *link_list = &world->link;

    for (s32 index = link_list->count - 1; index >= 0; --index)
    {
        Link *link = &link_list->link[index];
        const Area *area_1 = area_list_find(&world->area, link->area_1_id);
        const Area *area_2 = area_list_find(&world->area, link->area_2_id);
        const Border border = world_calculate_border(area_1, area_2);
        const s32 axis = link->axis;
        const s32 middle = axis == AXIS_X ? link->position.x : link->position.y;
        const s32 border_min = axis == AXIS_X ? border.bounds.min.x : border.bounds.min.y;
        const s32 border_max = axis == AXIS_X ? border.bounds.max.x : border.bounds.max.y;
        const int is_open = (
            area_1->area_type != AREA_TYPE_ROOM &&
            area_2->area_type != AREA_TYPE_ROOM
        );
        int is_walkable = world_link_is_walkable(world, link);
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

                if (axis == AXIS_X)
                {
                    link->position.x = candidate;
                }
                else
                {
                    link->position.y = candidate;
                }

                is_walkable = world_link_is_walkable(world, link);
            }
        }

        if (!is_walkable)
        {
            link_list_delete(link_list, link->link_id);
        }
    }
}

// Joins every level of the elevator to the next at each of its access points, each of which gets a
// ladder along the way. These are the only links between the lower floors, and between them and the
// roof.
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

// Joins the storeys of every temple: each has its ladders up to the next.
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

// Recomputes the direction mask of every cell from the block types.
void
world_calculate_direction_masks(World *world)
{
    Cell *cell = world->cell;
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
                        cell[cell_index + DIRECTION_STRIDE[direction_index]].block_type ==
                            BLOCK_TYPE_NONE
                    )
                    {
                        mask |= (u8)(1u << direction_index);
                    }
                }

                cell[cell_index].direction_mask = mask;

                ++cell_index;
            }
        }
    }
}

// Takes the world's one block of WORLD_MEMORY_BYTES and sets up every list and index of the world
// from it, empty and with every cell empty, each with the room it will ever need. world_init starts
// with it; a test that builds its own world calls it alone. The world must be zero-initialised.
void
world_init_tables(World *world)
{
    MemoryArena *memory = &world->memory;

    memory_arena_init(memory, "world", WORLD_MEMORY_BYTES);

    world_init_cells(world);
    area_list_init(&world->area, memory, AREA_CAPACITY);
    link_list_init(&world->link, memory, LINK_CAPACITY);
    area_floor_index_init(&world->area_floor_index, memory, AREA_CAPACITY);
    area_link_index_init(&world->area_link_index, memory, AREA_CAPACITY, LINK_CAPACITY);
    area_change_set_init(&world->area_change_set, memory, AREA_CHANGE_CAPACITY);
    world_item_list_init(&world->item, memory, ITEM_CAPACITY);
    ladder_list_init(&world->ladder, memory, LADDER_CAPACITY);
}

// Generates the world: takes one block of WORLD_MEMORY_BYTES for all of its lists, sets each up
// with the room it will ever need, runs every layout and construction pass in order and builds the
// indexes. The world must be zero-initialised. Deterministic: the result depends only on WORLD_SEED
// and the blueprint tables.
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

// Releases every table and index of the world, returning its block.
void
world_quit(World *world)
{
    memory_arena_quit(&world->memory);

    memset(world, 0, sizeof(*world));
}
