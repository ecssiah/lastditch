#include "app/world.h"

#include <assert.h>
#include <float.h>
#include <string.h>

#include "app/direction.h"
#include "app/nation.h"
#include "app/production.h"
#include "app/scavenge.h"

#include "core/log.h"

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

static const s32 STRUCTURE_SHAPE_BOUNDARY_COUNT[STRUCTURE_SHAPE_COUNT] =
{
    0,
    1,
    1,
    2,
    0
};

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

int
world_sector_coordinate_is_valid(const s32 x,
                                 const s32 y)
{
    return
        x >= 0 && x < WORLD_SIZE_IN_SECTORS &&
        y >= 0 && y < WORLD_SIZE_IN_SECTORS;
}

s32
world_sector_coordinate_to_index(const IVec2 sector_coordinate)
{
    return sector_coordinate.x + sector_coordinate.y * WORLD_SIZE_IN_SECTORS;
}

IVec2
world_sector_index_to_coordinate(const s32 sector_index)
{
    return ivec2_make(
        sector_index % WORLD_SIZE_IN_SECTORS,
        sector_index / WORLD_SIZE_IN_SECTORS
    );
}

s32
world_cell_coordinate_to_index(const s32 x,
                               const s32 y,
                               const s32 z)
{
    return x * WORLD_STRIDE_X + y * WORLD_STRIDE_Y + z * WORLD_STRIDE_Z;
}

IVec3
world_cell_index_to_coordinate(const s32 cell_index)
{
    const s32 z = cell_index / WORLD_STRIDE_Z;
    const s32 y = (cell_index - z * WORLD_STRIDE_Z) / WORLD_STRIDE_Y;
    const s32 x = cell_index - z * WORLD_STRIDE_Z - y * WORLD_STRIDE_Y;

    return ivec3_make(x, y, z);
}

IVec2
world_cell_coordinate_to_sector_coordinate(const s32 x,
                                           const s32 y)
{
    return ivec2_make(
        x >> SECTOR_SIZE_IN_CELLS_LOG2,
        y >> SECTOR_SIZE_IN_CELLS_LOG2
    );
}

s32
world_cell_coordinate_to_sector_index(const s32 x,
                                      const s32 y)
{
    return world_sector_coordinate_to_index(world_cell_coordinate_to_sector_coordinate(x, y));
}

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

Vec3
world_cell_coordinate_to_position(const s32 x,
                                  const s32 y,
                                  const s32 z)
{
    return vec3_make((f32)x, (f32)y, (f32)z);
}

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

s32
world_get_floor(const s32 z)
{
    return z / FLOOR_SIZE_Z;
}

s32
world_get_height(const s32 floor_number)
{
    return floor_number * FLOOR_SIZE_Z;
}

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

BlockType
world_get_block_type(const World *world,
                     const s32 x,
                     const s32 y,
                     const s32 z)
{
    assert(world_cell_coordinate_is_valid(x, y, z));

    return world->cell[world_cell_coordinate_to_index(x, y, z)].block_type;
}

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
    f32 next[3];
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

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const IBounds2 platform = nation_get_platform_bounds((NationType)nation);

        if (x >= platform.min.x && x < platform.max.x && y >= platform.min.y && y < platform.max.y)
        {
            return true;
        }
    }

    return false;
}

int
world_is_ladder(const World *world,
                const s32 x,
                const s32 y,
                const s32 z)
{
    return ladder_list_find_at(&world->ladder, x, y, z) != NULL;
}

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

int
world_crossing_is_walkable(const World *world,
                           const s32 x,
                           const s32 y,
                           const s32 axis,
                           const s32 floor_number)
{
    const s32 step_x = axis == AXIS_Y ? 1 : 0;
    const s32 step_y = axis == AXIS_X ? 1 : 0;

    for (s32 step = -1; step <= 2; ++step)
    {
        if (!world_is_standable(world, x + step * step_x, y + step * step_y, floor_number))
        {
            return false;
        }
    }

    return true;
}

Area *
world_find_area(const World *world,
                const s32 x,
                const s32 y,
                const s32 floor_number)
{
    return area_floor_index_find(&world->area_floor_index, &world->area, x, y, floor_number);
}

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

void
world_edit_block(World *world,
                 const s32 x,
                 const s32 y,
                 const s32 z,
                 const BlockType block_type)
{
    world_set_block(world, x, y, z, block_type);

    world_update_cell_mask(world, x, y, z);

    for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
    {
        const s32 *normal = DIRECTION_NORMAL[direction];

        world_update_cell_mask(world, x + normal[AXIS_X], y + normal[AXIS_Y], z + normal[AXIS_Z]);
    }
}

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

#define WORLD_CARVE_AREA_MAX 16
#define WORLD_CARVE_PIECE_MAX (WORLD_CARVE_AREA_MAX * IBOUNDS2_LIST_CAPACITY)
#define WORLD_CARVE_LINK_MAX 4096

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

    for (s32 moved = 0; moved < moved_link_count; ++moved)
    {
        Link *changed = &link->link[moved_link[moved]];
        int is_lost = false;

        for (s32 end = 0; end < 2; ++end)
        {
            s32 *end_id = end == 0 ? &changed->area_1_id : &changed->area_2_id;

            for (s32 old = 0; old < old_count; ++old)
            {
                if (*end_id != old_id[old])
                {
                    continue;
                }

                s32 cell[AXIS_COUNT] = { changed->position.x, changed->position.y, 0 };

                if (changed->link_type == LINK_TYPE_WALK)
                {
                    const s32 across = changed->axis == AXIS_X ? AXIS_Y : AXIS_X;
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

                if (
                    moved_to == INDEX_NONE &&
                    changed->link_type == LINK_TYPE_VERTICAL &&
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
            link_list_delete(link, changed->link_id);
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

IVec2
world_get_elevator_rim(const s32 access)
{
    const ElevatorAccessRecord *record = &ELEVATOR_ACCESS_RECORD[access];
    const s32 *normal = DIRECTION_NORMAL[record->direction];

    return ivec2_make(record->x + normal[AXIS_X], record->y + normal[AXIS_Y]);
}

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

void
world_place_content(World *world,
                    const s32 floor_number)
{
    const AreaList *area = &world->area;
    const s32 floor_z = world_get_height(floor_number);
    const s32 content_level = world_get_content_level(floor_z);
    s32 content_first = 0;
    s32 content_count = 0;

    for (s32 content_index = 0; content_index < CONTENT_BLOCK_COUNT; ++content_index)
    {
        if (CONTENT_BLOCK_RECORD[content_index].content_level == content_level)
        {
            if (content_count == 0)
            {
                content_first = content_index;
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

        const s32 inside_x = size.x - 4;
        const s32 inside_y = size.y - 4;

        if (inside_x < 1 || inside_y < 1)
        {
            continue;
        }

        const int rows_run_along_x = inside_x >= inside_y;
        const s32 inside_along = rows_run_along_x ? inside_x : inside_y;
        const s32 inside_across = rows_run_along_x ? inside_y : inside_x;
        const s32 row_pitch = 1 + ROOM_RACK_AISLE_WIDTH;
        const s32 row_count = (inside_across + ROOM_RACK_AISLE_WIDTH) / row_pitch;
        const s32 across_start = (
            (inside_across - (row_count * row_pitch - ROOM_RACK_AISLE_WIDTH)) / 2
        );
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
                    CONTENT_BLOCK_RECORD[content_first + block_index].block_type
                );
            }
        }
    }
}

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

static void
world_construct_ceilings(World *world)
{
    const s32 floor_max = ROOF_FLOOR_NUMBER + TEMPLE_FLOOR_COUNT;

    for (s32 floor_number = 0; floor_number < floor_max; ++floor_number)
    {
        const s32 ceiling_z = world_get_height(floor_number) + FLOOR_CEILING_Z;

        for (s32 y = 0; y < WORLD_SIZE_IN_CELLS; ++y)
        {
            for (s32 x = 0; x < WORLD_SIZE_IN_CELLS; ++x)
            {
                const int is_in_elevator = (
                    floor_number >= ROOF_FLOOR_NUMBER &&
                    x >= WORLD_CENTER_S32 - ELEVATOR_SIZE / 2 &&
                    x < WORLD_CENTER_S32 + ELEVATOR_SIZE / 2 &&
                    y >= WORLD_CENTER_S32 - ELEVATOR_SIZE / 2 &&
                    y < WORLD_CENTER_S32 + ELEVATOR_SIZE / 2
                );

                if (
                    !is_in_elevator &&
                    world_is_solid(world, x, y, ceiling_z + 1) &&
                    !world_is_solid(world, x, y, ceiling_z)
                )
                {
                    world_set_block(world, x, y, ceiling_z, BLOCK_TYPE_SMOOTH2);
                }
            }
        }
    }
}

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

static void
world_layout_sections(World *world,
                      const s32 floor_number,
                      const int include_room)
{
    for (s32 section_index = 0; section_index < SECTION_TYPE_COUNT; ++section_index)
    {
        const SectionRecord *section = &SECTION_RECORD[section_index];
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

    const IVec3 salvage = nation_get_salvage_cell(territory->nation_type);

    world_set_cube(world, salvage.x, salvage.y, salvage.z, 1, 1, 1, BLOCK_TYPE_SALVAGE_STATION);

    for (s32 provision = 0; provision < PROVISION_COUNT; ++provision)
    {
        const IVec3 station = nation_get_provision_cell(territory->nation_type, provision);

        world_set_cube(
            world,
            station.x,
            station.y,
            station.z,
            1,
            1,
            1,
            PROVISION_RECORD[provision].block_type
        );
    }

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

    for (s32 index = 0; index < PLATFORM_STAMP_COUNT; ++index)
    {
        const PlatformStampRecord *stamp = &PLATFORM_STAMP_RECORD[index];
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

static void
world_construct_areas(World *world)
{
    const AreaList *area = &world->area;

    for (s32 index = 0; index < area->count; ++index)
    {
        const IBounds2 bounds = area->area[index].bounds;
        const IVec2 size = ibounds2_size(bounds);
        const s32 floor_z = world_get_height(area->area[index].floor_number);

        for (s32 structure_index = 0; structure_index < AREA_STRUCTURE_COUNT; ++structure_index)
        {
            const AreaStructureRecord *structure = &AREA_STRUCTURE_RECORD[structure_index];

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

static void
world_calculate_elevator_links(World *world)
{
    for (s32 access = 0; access < ELEVATOR_ACCESS_COUNT; ++access)
    {
        const ElevatorAccessRecord *record = &ELEVATOR_ACCESS_RECORD[access];

        for (s32 floor_number = 0; floor_number < ROOF_FLOOR_NUMBER; ++floor_number)
        {
            world_add_vertical_link(world, record->x, record->y, floor_number, record->direction);
        }
    }
}

static void
world_calculate_temple_links(World *world)
{
    for (s32 territory_index = 0; territory_index < TERRITORY_COUNT; ++territory_index)
    {
        for (s32 level = 0; level + 1 < TEMPLE_FLOOR_COUNT; ++level)
        {
            for (s32 index = 0; index < TEMPLE_LADDERS_PER_FLOOR; ++index)
            {
                s32 x;
                s32 y;
                u8 direction;

                nation_get_temple_ladder(
                    TERRITORY_RECORD[territory_index].nation_type,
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

void
world_init_lists(World *world)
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

void
world_init(World *world)
{
    random_seed(&world->random, WORLD_SEED);
    clock_init(&world->clock);

    const MemoryArena *memory = &world->memory;

    world_init_lists(world);

    world_construct_tower_frame(world);
    world_construct_breaches(world);

    world_layout_tower_areas(world);
    world_layout_roof_areas(world);

    world_layout_elevator_areas(world);

    for (s32 territory_index = 0; territory_index < TERRITORY_COUNT; ++territory_index)
    {
        world_layout_territory(world, &TERRITORY_RECORD[territory_index]);
        world_stock_yard(world, TERRITORY_RECORD[territory_index].nation_type);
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

    world_construct_ceilings(world);

    world_calculate_direction_masks(world);

    LOG_INFO(
        "WORLD INIT: %.1f MB of %.1f MB",
        (double)memory->used / (1024.0 * 1024.0),
        (double)memory->capacity / (1024.0 * 1024.0)
    );
}

void
world_quit(World *world)
{
    memory_arena_quit(&world->memory);

    memset(world, 0, sizeof(*world));
}
