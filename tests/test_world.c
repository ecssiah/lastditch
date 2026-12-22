#include "test.h"

#include "app/scavenge.h"

#include <string.h>

#include "app/agent.h"
#include "app/direction.h"
#include "app/nation.h"
#include "app/physics.h"
#include "app/world.h"

#define TEST_WORLD_AREA_COUNT 2549
#define TEST_WORLD_LINK_COUNT 6557
#define TEST_WORLD_BLOCK_HASH 0x376A93B3873D5AABULL
#define TEST_WORLD_MASK_HASH 0x0982534888A149EEULL

static void
test_world_coordinates(void)
{
    const s32 cell_index = world_cell_coordinate_to_index(200, 33, 97);
    const IVec3 cell_coordinate = world_cell_index_to_coordinate(cell_index);
    const IVec3 local_coordinate = world_cell_coordinate_to_local_coordinate(200, 33, 97);
    const IVec3 from_position = world_position_to_cell_coordinate(128.9f, -0.1f, 98.6f);

    TEST_CHECK(world_cell_coordinate_is_valid(0, 0, 0));
    TEST_CHECK(
        world_cell_coordinate_is_valid(
            WORLD_SIZE_IN_CELLS - 1,
            WORLD_SIZE_IN_CELLS - 1,
            SECTOR_HEIGHT_IN_CELLS - 1));
    TEST_CHECK(!world_cell_coordinate_is_valid(-1, 0, 0));
    TEST_CHECK(!world_cell_coordinate_is_valid(0, WORLD_SIZE_IN_CELLS, 0));
    TEST_CHECK(!world_cell_coordinate_is_valid(0, 0, SECTOR_HEIGHT_IN_CELLS));
    TEST_CHECK(world_sector_coordinate_is_valid(WORLD_SIZE_IN_SECTORS - 1, 0));
    TEST_CHECK(!world_sector_coordinate_is_valid(WORLD_SIZE_IN_SECTORS, 0));

    TEST_CHECK_S32(cell_index, 200 + 33 * WORLD_SIZE_IN_CELLS + 97 * WORLD_AREA_IN_CELLS);
    TEST_CHECK_S32(cell_coordinate.x, 200);
    TEST_CHECK_S32(cell_coordinate.y, 33);
    TEST_CHECK_S32(cell_coordinate.z, 97);
    TEST_CHECK_S32(
        world_cell_index_to_coordinate(WORLD_VOLUME_IN_CELLS - 1).z,
        SECTOR_HEIGHT_IN_CELLS - 1);

    TEST_CHECK_S32(world_cell_coordinate_to_sector_coordinate(200, 33).x, 6);
    TEST_CHECK_S32(world_cell_coordinate_to_sector_coordinate(200, 33).y, 1);
    TEST_CHECK_S32(world_cell_coordinate_to_sector_index(200, 33), 6 + 1 * WORLD_SIZE_IN_SECTORS);
    TEST_CHECK_S32(world_sector_index_to_coordinate(14).x, 6);
    TEST_CHECK_S32(world_sector_index_to_coordinate(14).y, 1);
    TEST_CHECK_S32(world_sector_coordinate_to_index(ivec2_make(6, 1)), 14);
    TEST_CHECK_S32(local_coordinate.x, 8);
    TEST_CHECK_S32(local_coordinate.y, 1);
    TEST_CHECK_S32(local_coordinate.z, 97);
    TEST_CHECK_S32(
        world_cell_coordinate_to_local_index(200, 33, 97),
        8 + 1 * SECTOR_SIZE_IN_CELLS + 97 * SECTOR_AREA_IN_CELLS);

    TEST_CHECK_S32(from_position.x, 128);
    TEST_CHECK_S32(from_position.y, -1);
    TEST_CHECK_S32(from_position.z, 98);
    TEST_CHECK_F32(world_cell_coordinate_to_position(3, 4, 5).y, 4.0f, 0.0f);

    TEST_CHECK_S32(world_get_floor(0), 0);
    TEST_CHECK_S32(world_get_floor(ROOF_Z - 1), TOWER_FLOOR_COUNT - 1);
    TEST_CHECK_S32(world_get_floor(ROOF_Z), ROOF_FLOOR_NUMBER);
    TEST_CHECK_S32(world_get_height(ROOF_FLOOR_NUMBER), ROOF_Z);

    TEST_CHECK_S32(world_get_content_level(0), 3);
    TEST_CHECK_S32(world_get_content_level(8 * FLOOR_SIZE_Z), 2);
    TEST_CHECK_S32(world_get_content_level(ROOF_Z - 1), 1);
    TEST_CHECK_S32(world_get_content_level(ROOF_Z), 0);
}

static s32
test_world_count_blocks(const World *world,
                        const IVec3 origin,
                        const IVec3 size,
                        const BlockType block_type)
{
    s32 count = 0;

    s32 x;
    s32 y;
    s32 z;
    for (z = origin.z; z < origin.z + size.z; ++z)
    {
        for (y = origin.y; y < origin.y + size.y; ++y)
        {
            for (x = origin.x; x < origin.x + size.x; ++x)
            {
                count += world_get_block_type(world, x, y, z) == block_type;
            }
        }
    }

    return count;
}

static void
test_world_shapes_and_queries(void)
{
    static World world;
    const IVec3 origin = ivec3_make(10, 20, 30);
    const IVec3 size = ivec3_make(5, 6, 7);
    const IVec3 around_origin = ivec3_make(9, 19, 29);
    const IVec3 around_size = ivec3_make(7, 8, 9);

    world_quit(&world);
    memset(&world, 0, sizeof(world));
    world_init_lists(&world);

    TEST_CHECK_S32(world_get_block_type(&world, 0, 0, 0), BLOCK_TYPE_NONE);
    TEST_CHECK(!world_is_solid(&world, 0, 0, 0));
    TEST_CHECK(!world_is_solid(&world, -1, 0, 0));

    world_set_shape(&world, STRUCTURE_SHAPE_CUBE, origin, size, BLOCK_TYPE_METAL1);

    TEST_CHECK_S32(
        test_world_count_blocks(&world, around_origin, around_size, BLOCK_TYPE_METAL1),
        5 * 6 * 7);

    world_set_shape(&world, STRUCTURE_SHAPE_CUBE, origin, size, BLOCK_TYPE_NONE);
    world_set_shape(&world, STRUCTURE_SHAPE_BOX, origin, size, BLOCK_TYPE_METAL2);

    TEST_CHECK_S32(
        test_world_count_blocks(&world, around_origin, around_size, BLOCK_TYPE_METAL2),
        5 * 6 * 7 - 3 * 4 * 5);
    TEST_CHECK_S32(world_get_block_type(&world, 12, 23, 33), BLOCK_TYPE_NONE);

    world_set_shape(&world, STRUCTURE_SHAPE_CUBE, origin, size, BLOCK_TYPE_NONE);
    world_set_shape(&world, STRUCTURE_SHAPE_WIREFRAME, origin, size, BLOCK_TYPE_CAUTION1);

    TEST_CHECK_S32(
        test_world_count_blocks(&world, around_origin, around_size, BLOCK_TYPE_CAUTION1),
        4 * (5 + 6 + 7) - 16);
    TEST_CHECK_S32(world_get_block_type(&world, 10, 20, 30), BLOCK_TYPE_CAUTION1);
    TEST_CHECK_S32(world_get_block_type(&world, 12, 20, 33), BLOCK_TYPE_NONE);

    world_set_shape(
        &world,
        STRUCTURE_SHAPE_CUBE,
        ivec3_make(50, 50, 50),
        ivec3_make(3, 0, 3),
        BLOCK_TYPE_METAL1);

    TEST_CHECK_S32(
        test_world_count_blocks(
            &world,
            ivec3_make(49, 49, 49),
            ivec3_make(5, 5, 5),
            BLOCK_TYPE_METAL1),
        0);

    world_set_shape(&world, STRUCTURE_SHAPE_CUBE, origin, size, BLOCK_TYPE_NONE);
    world_set_block(&world, 0, 0, 0, BLOCK_TYPE_SMOOTH1);
    world_set_block(&world, 100, 100, 100, BLOCK_TYPE_SMOOTH1);
    world_set_block(&world, 101, 100, 100, BLOCK_TYPE_SMOOTH2);

    TEST_CHECK(world_is_solid(&world, 100, 100, 100));
    TEST_CHECK(!world_is_solid(&world, 100, 101, 100));
    TEST_CHECK(world_is_clear(&world, 100, 100, 100, (u8)(1u << DIRECTION_WEST)));
    TEST_CHECK(!world_is_clear(&world, 100, 100, 100, (u8)(1u << DIRECTION_EAST)));
    TEST_CHECK(!world_is_clear(&world, 100, 100, 100, DIRECTION_MASK_ALL));
    TEST_CHECK(world_is_clear(&world, 100, 100, 100, DIRECTION_MASK_NONE));

    world_calculate_direction_masks(&world);

    TEST_CHECK_S32(
        world.cell[world_cell_coordinate_to_index(0, 0, 0)].direction_mask,
        DIRECTION_MASK_ALL);
    TEST_CHECK_S32(
        world.cell[world_cell_coordinate_to_index(100, 100, 100)].direction_mask,
        DIRECTION_MASK_ALL & ~(1u << DIRECTION_EAST));
    TEST_CHECK_S32(
        world.cell[world_cell_coordinate_to_index(101, 100, 100)].direction_mask,
        DIRECTION_MASK_ALL & ~(1u << DIRECTION_WEST));
    TEST_CHECK_S32(
        world.cell[world_cell_coordinate_to_index(99, 100, 100)].direction_mask,
        DIRECTION_MASK_ALL & ~(1u << DIRECTION_EAST));
    TEST_CHECK_S32(
        world.cell[world_cell_coordinate_to_index(100, 100, 101)].direction_mask,
        DIRECTION_MASK_ALL & ~(1u << DIRECTION_DOWN));

    Area record;
    s32 area;
    record.area_id = area_list_issue_id(&world.area);
    record.area_type = AREA_TYPE_ROOM;
    record.floor_number = 1;
    record.bounds = ibounds2_make(0, 0, 40, 40);
    world_place_area(&world, &record);

    record.area_id = area_list_issue_id(&world.area);
    record.floor_number = 2;
    world_place_area(&world, &record);

    record.area_id = area_list_issue_id(&world.area);
    record.area_type = AREA_TYPE_ROOM;
    record.floor_number = 1;
    record.bounds = ibounds2_make(10, 10, 30, 30);
    world_place_area(&world, &record);

    TEST_CHECK_S32(world.area.count, 6);
    TEST_CHECK(area_list_find(&world.area, 0) == NULL);
    TEST_CHECK_S32(world.area.area[0].area_id, 1);
    TEST_CHECK_S32(world.area.area[0].floor_number, 2);
    TEST_CHECK_S32(world.area.area[1].area_id, 2);
    TEST_CHECK_S32(world.area.area[1].area_type, AREA_TYPE_ROOM);

    area = 0;

    TEST_TALLY_BEGIN();
    for (s32 i = 2; i < world.area.count; ++i)
    {
        const IVec2 piece_size = ibounds2_size(world.area.area[i].bounds);

        TEST_CHECK_S32(world.area.area[i].area_type, AREA_TYPE_ROOM);
        TEST_CHECK_S32(world.area.area[i].floor_number, 1);
        TEST_CHECK(!ibounds2_overlaps(world.area.area[i].bounds, record.bounds));

        area += piece_size.x * piece_size.y;
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(area, 40 * 40 - 20 * 20);
    TEST_CHECK_S32(world.area_change_set.delete_count, 0);
    TEST_CHECK_S32(world.area_change_set.insert.count, 0);

    world_quit(&world);

    TEST_CHECK(world.cell == NULL);
}

static void
test_world_borders(void)
{
    Area west;
    west.area_id = 1;
    west.area_type = AREA_TYPE_ROOM;
    west.floor_number = 0;
    west.bounds = ibounds2_make(0, 0, 10, 10);

    Area east = west;
    east.area_id = 2;
    east.bounds = ibounds2_make(10, 4, 20, 30);

    Area north = west;
    north.area_id = 3;
    north.bounds = ibounds2_make(2, 10, 8, 20);

    Area far_away = west;
    far_away.area_id = 4;
    far_away.bounds = ibounds2_make(10, 10, 20, 20);

    Border border = world_calculate_border(&west, &east);

    TEST_CHECK_S32(border.area_1_id, 1);
    TEST_CHECK_S32(border.area_2_id, 2);
    TEST_CHECK_S32(border.axis, AXIS_Y);
    TEST_CHECK_S32(border.bounds.min.x, 9);
    TEST_CHECK_S32(border.bounds.max.x, 11);
    TEST_CHECK_S32(border.bounds.min.y, 4);
    TEST_CHECK_S32(border.bounds.max.y, 10);

    border = world_calculate_border(&east, &west);

    TEST_CHECK_S32(border.axis, AXIS_Y);
    TEST_CHECK_S32(border.bounds.min.x, 9);
    TEST_CHECK_S32(border.bounds.max.y, 10);

    border = world_calculate_border(&west, &north);

    TEST_CHECK_S32(border.axis, AXIS_X);
    TEST_CHECK_S32(border.bounds.min.x, 2);
    TEST_CHECK_S32(border.bounds.max.x, 8);
    TEST_CHECK_S32(border.bounds.min.y, 9);
    TEST_CHECK_S32(border.bounds.max.y, 11);

    border = world_calculate_border(&north, &west);

    TEST_CHECK_S32(border.axis, AXIS_X);
    TEST_CHECK_S32(border.bounds.min.y, 9);

    border = world_calculate_border(&west, &far_away);

    TEST_CHECK_S32(ibounds2_size(border.bounds).x, 0);
    TEST_CHECK_S32(ibounds2_size(border.bounds).y, 0);
}

static void
test_world_generated_areas(const World *world)
{
    const AreaList *area = &world->area;
    const LinkList *link = &world->link;
    s32 indexed_area_count = 0;
    s32 indexed_link_count = 0;

    TEST_CHECK_S32(area->count, TEST_WORLD_AREA_COUNT);
    TEST_CHECK_S32(link->count, TEST_WORLD_LINK_COUNT);
    TEST_CHECK_S32(area->next_id > area->area[area->count - 1].area_id, 1);
    TEST_CHECK_S32(link->next_id, link->count);

    TEST_TALLY_BEGIN();
    for (s32 i = 1; i < area->count; ++i)
    {
        TEST_CHECK(area->area[i - 1].area_id < area->area[i].area_id);
    }
    TEST_TALLY_END();

    s32 floor_number;
    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < area->count; ++i)
    {
        TEST_CHECK(area->area[i].bounds.min.x < area->area[i].bounds.max.x);
        TEST_CHECK(area->area[i].bounds.min.y < area->area[i].bounds.max.y);
        TEST_CHECK(area->area[i].area_type < AREA_TYPE_COUNT);
        TEST_CHECK(
            area->area[i].floor_number >= 0 &&
            area->area[i].floor_number < ROOF_FLOOR_NUMBER + TEMPLE_FLOOR_COUNT);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (floor_number = 0; floor_number < FLOOR_COUNT; ++floor_number)
    {
        s32 index_count;
        const s32 *indices = area_floor_index_get_indices(
            &world->area_floor_index,
            area,
            floor_number,
            &index_count);
        s32 floor_area = 0;

        indexed_area_count += index_count;

        for (s32 first = 0; first < index_count; ++first)
        {
            const IBounds2 bounds = area->area[indices[first]].bounds;
            const IVec2 size = ibounds2_size(bounds);

            TEST_CHECK_S32(area->area[indices[first]].floor_number, floor_number);
            TEST_CHECK(first == 0 || indices[first - 1] < indices[first]);

            floor_area += size.x * size.y;

            for (s32 second = first + 1; second < index_count; ++second)
            {
                TEST_CHECK(
                    !ibounds2_overlaps(bounds, area->area[indices[second]].bounds));
            }
        }

        if (floor_number < TOWER_FLOOR_COUNT)
        {
            TEST_CHECK_S32(floor_area, TOWER_SIZE * TOWER_SIZE);
        }
        else if (floor_number == ROOF_FLOOR_NUMBER)
        {
            TEST_CHECK_S32(
                floor_area,
                TOWER_SIZE * TOWER_SIZE + 4 * PLATFORM_SIZE_X * PLATFORM_SIZE_Y);
        }
        else if (floor_number < ROOF_FLOOR_NUMBER + TEMPLE_FLOOR_COUNT)
        {
            TEST_CHECK_S32(index_count, NATION_TYPE_COUNT);
        }
        else
        {
            TEST_CHECK_S32(index_count, 0);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(indexed_area_count, area->count);

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < link->count; ++i)
    {
        const Link *entry = &link->link[i];
        const Area *area_1 = area_list_find(area, entry->area_1_id);
        const Area *area_2 = area_list_find(area, entry->area_2_id);

        TEST_CHECK_S32(entry->link_id, i);
        TEST_CHECK(area_1 != NULL);
        TEST_CHECK(area_2 != NULL);
        TEST_CHECK(area_1 != area_2);

        if (entry->link_type == LINK_TYPE_VERTICAL)
        {
            TEST_CHECK_S32(entry->axis, AXIS_Z);
            {
                int is_access = false;

                for (s32 access = 0; access < ELEVATOR_ACCESS_COUNT; ++access)
                {
                    is_access = is_access ||
                        (entry->position.x == ELEVATOR_ACCESS_RECORD[access].x &&
                         entry->position.y == ELEVATOR_ACCESS_RECORD[access].y);
                }

                TEST_CHECK(is_access || area_1->floor_number >= ROOF_FLOOR_NUMBER);
            }
            TEST_CHECK_S32(area_2->floor_number, area_1->floor_number + 1);
            continue;
        }

        TEST_CHECK(entry->axis == AXIS_X || entry->axis == AXIS_Y);

        if (area_1 != NULL && area_2 != NULL)
        {
            const Border border = world_calculate_border(area_1, area_2);
            const IVec2 border_size = ibounds2_size(border.bounds);

            TEST_CHECK_S32(area_1->floor_number, area_2->floor_number);
            TEST_CHECK(border_size.x > 0 && border_size.y > 0);
            TEST_CHECK_S32(border.axis, entry->axis);
            TEST_CHECK(
                entry->position.x >= border.bounds.min.x &&
                entry->position.x < border.bounds.max.x);
            TEST_CHECK(
                entry->position.y >= border.bounds.min.y &&
                entry->position.y < border.bounds.max.y);
        }
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < area->count; ++i)
    {
        s32 link_count;
        const s32 *link_indices = area_link_index_get_indices(
            &world->area_link_index,
            area,
            link,
            &area->area[i],
            &link_count);

        indexed_link_count += link_count;

        for (s32 index = 0; index < link_count; ++index)
        {
            const s32 entry = link_indices[index];

            TEST_CHECK(
                link->link[entry].area_1_id == area->area[i].area_id ||
                link->link[entry].area_2_id == area->area[i].area_id);
            TEST_CHECK(index == 0 || link_indices[index - 1] < entry);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(indexed_link_count, 2 * link->count);
}

static void
test_world_generated_cells(const World *world)
{
    const Cell *cell = world->cell;
    u64 block_hash = test_hash_begin();
    u64 mask_hash = test_hash_begin();
    const s32 elevator_min = WORLD_CENTER_S32 - ELEVATOR_SIZE / 2;
    s32 mismatch_count = 0;
    s32 door_mismatch_count = 0;

    for (s32 cell_index = 0; cell_index < WORLD_VOLUME_IN_CELLS; ++cell_index)
    {
        block_hash = test_hash_bytes(block_hash, &cell[cell_index].block_type, sizeof(BlockType));
        mask_hash = test_hash_bytes(mask_hash, &cell[cell_index].direction_mask, sizeof(u8));
    }

    TEST_CHECK(sizeof(BlockType) == 1);
    TEST_CHECK(block_hash == TEST_WORLD_BLOCK_HASH);
    TEST_CHECK(mask_hash == TEST_WORLD_MASK_HASH);

    {
        enum
        {
            COMPASS_SIZE = 2,
            TOP_SIZE = 4,
            PYRAMID_LAYERS = (ELEVATOR_SIZE - TOP_SIZE) / 2 + 1
        };

        const s32 base_z = ROOF_Z + FLOOR_CEILING_Z + 1;
        const s32 pyramid_z = base_z + COMPASS_SIZE;
        const s32 top_z = pyramid_z + PYRAMID_LAYERS - 1;
        const s32 elevator_max = elevator_min + ELEVATOR_SIZE - 1;
        const s32 middle = elevator_min + ELEVATOR_SIZE / 2;
        const s32 along = elevator_min + (ELEVATOR_SIZE - COMPASS_SIZE) / 2;
        s32 compass_count = 0;
        s32 open_band_cells = 0;

        TEST_TALLY_BEGIN();
        for (s32 z = base_z; z < base_z + COMPASS_SIZE; ++z)
        {
            for (s32 k = along; k < along + COMPASS_SIZE; ++k)
            {
                TEST_CHECK_S32(world_get_block_type(world, k, elevator_min, z), BLOCK_TYPE_COMPASS);
                TEST_CHECK_S32(world_get_block_type(world, elevator_max, k, z), BLOCK_TYPE_COMPASS);
                TEST_CHECK_S32(world_get_block_type(world, k, elevator_max, z), BLOCK_TYPE_COMPASS);
                TEST_CHECK_S32(world_get_block_type(world, elevator_min, k, z), BLOCK_TYPE_COMPASS);
            }

            for (s32 k = elevator_min; k <= elevator_max; ++k)
            {
                open_band_cells += !world_is_solid(world, k, elevator_min, z) + !world_is_solid(
                    world,
                    k,
                    elevator_max,
                    z);
                open_band_cells += !world_is_solid(world, elevator_min, k, z) + !world_is_solid(
                    world,
                    elevator_max,
                    k,
                    z);
            }
        }
        TEST_TALLY_END();

        TEST_CHECK_S32(open_band_cells, 0);

        TEST_TALLY_BEGIN();
        for (s32 layer = 0; layer < PYRAMID_LAYERS; ++layer)
        {
            const s32 z = pyramid_z + layer;

            TEST_CHECK(!world_is_solid(world, elevator_min + layer - 1, middle, z));
            TEST_CHECK(world_is_solid(world, elevator_min + layer, middle, z));
            TEST_CHECK(world_is_solid(world, elevator_min + layer + 1, middle, z));

            if (layer < PYRAMID_LAYERS - 1)
            {
                TEST_CHECK(!world_is_solid(world, elevator_min + layer + 2, middle, z));
            }
        }
        TEST_TALLY_END();

        TEST_TALLY_BEGIN();
        for (s32 y = middle - TOP_SIZE / 2; y < middle + TOP_SIZE / 2; ++y)
        {
            for (s32 x = middle - TOP_SIZE / 2; x < middle + TOP_SIZE / 2; ++x)
            {
                TEST_CHECK(world_is_solid(world, x, y, top_z));
                TEST_CHECK(!world_is_solid(world, x, y, top_z + 1));
            }
        }
        TEST_TALLY_END();

        for (s32 z = ROOF_Z; z <= top_z + FLOOR_SIZE_Z; ++z)
        {
            for (s32 y = elevator_min - 1; y <= elevator_max + 1; ++y)
            {
                for (s32 x = elevator_min - 1; x <= elevator_max + 1; ++x)
                {
                    compass_count += world_get_block_type(world, x, y, z) == BLOCK_TYPE_COMPASS;
                }
            }
        }

        TEST_CHECK_S32(compass_count, 4 * COMPASS_SIZE * COMPASS_SIZE);
        TEST_CHECK(world_find_area(world, middle, middle, ROOF_FLOOR_NUMBER + 1) == NULL);

        {
            enum
            {
                SPAN = ELEVATOR_SIZE + 2,
                LAYERS = COMPASS_SIZE + PYRAMID_LAYERS + 1
            };

            static u8 reached[LAYERS][SPAN][SPAN];
            static s32 queue[LAYERS * SPAN * SPAN][3];
            s32 head = 0;
            s32 tail = 0;

            memset(reached, 0, sizeof(reached));

            for (s32 layer = 0; layer < LAYERS; ++layer)
            {
                for (s32 y = 0; y < SPAN; ++y)
                {
                    for (s32 x = 0; x < SPAN; ++x)
                    {
                        const int is_border = (
                            x == 0 ||
                            y == 0 ||
                            x == SPAN - 1 ||
                            y == SPAN - 1 ||
                            layer == LAYERS - 1
                        );

                        if (
                            is_border &&
                            !world_is_solid(
                                world,
                                elevator_min - 1 + x,
                                elevator_min - 1 + y,
                                base_z + layer))
                        {
                            reached[layer][y][x] = 1;
                            queue[tail][0] = x;
                            queue[tail][1] = y;
                            queue[tail][2] = layer;
                            ++tail;
                        }
                    }
                }
            }

            while (head < tail)
            {
                static const s32 step[6][3] = {
                    { 1, 0, 0 },
                    { -1, 0, 0 },
                    { 0, 1, 0 },
                    { 0, -1, 0 },
                    { 0, 0, 1 },
                    { 0, 0, -1 }
                };
                const s32 *at = queue[head++];

                for (s32 k = 0; k < 6; ++k)
                {
                    const s32 x = at[0] + step[k][0];
                    const s32 y = at[1] + step[k][1];
                    const s32 layer = at[2] + step[k][2];

                    if (
                        x < 0 ||
                        y < 0 ||
                        layer < 0 ||
                        x >= SPAN ||
                        y >= SPAN ||
                        layer >= LAYERS ||
                        reached[layer][y][x] ||
                        world_is_solid(
                            world,
                            elevator_min - 1 + x,
                            elevator_min - 1 + y,
                            base_z + layer))
                    {
                        continue;
                    }

                    reached[layer][y][x] = 1;
                    queue[tail][0] = x;
                    queue[tail][1] = y;
                    queue[tail][2] = layer;
                    ++tail;
                }
            }

            TEST_CHECK(!world_is_solid(world, middle, middle, base_z + 1));
            TEST_CHECK_S32(reached[1][middle - elevator_min + 1][middle - elevator_min + 1], 0);
        }
    }

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < TERRITORY_COUNT; ++i)
    {
        const TerritoryRecord *territory = &TERRITORY_RECORD[i];
        const IBounds2 temple = nation_get_temple_bounds(territory->nation_type);
        const IBounds2 platform = nation_get_platform_bounds(territory->nation_type);

        for (s32 totem = 0; totem < TOTEM_COUNT; ++totem)
        {
            const IVec3 base = nation_get_totem_cell(territory->nation_type, totem);
            const IVec3 other = nation_get_totem_cell(territory->nation_type, 1 - totem);
            const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[territory->nation_type]];
            const s32 depth = (
                (base.x - WORLD_CENTER_S32) * normal[AXIS_X] +
                (base.y - WORLD_CENTER_S32) * normal[AXIS_Y]
            );
            const s32 temple_depth = TOWER_SIZE / 2 - TEMPLE_BORDER_OFFSET - TEMPLE_SIZE_Y;

            TEST_CHECK(depth < temple_depth && depth >= temple_depth - 4);
            TEST_CHECK(
                base.x < temple.min.x ||
                base.x >= temple.max.x ||
                base.y < temple.min.y ||
                base.y >= temple.max.y);
            TEST_CHECK(base.x != other.x || base.y != other.y);
            TEST_CHECK_S32(base.z, ROOF_Z + 1);
            TEST_CHECK(world_get_block_type(world, base.x, base.y, ROOF_Z) != BLOCK_TYPE_NONE);

            for (s32 level = 0; level < TOTEM_HEIGHT - 1; ++level)
            {
                TEST_CHECK_S32(
                    world_get_block_type(world, base.x, base.y, base.z + level),
                    territory->stone_block_type);
            }

            TEST_CHECK_S32(
                world_get_block_type(world, base.x, base.y, base.z + TOTEM_HEIGHT - 1),
                territory->insignia_block_type);
            TEST_CHECK_S32(
                world_get_block_type(world, base.x, base.y, base.z + TOTEM_HEIGHT),
                BLOCK_TYPE_NONE);
        }

        TEST_CHECK_S32(
            world_get_block_type(world, temple.min.x, temple.min.y, ROOF_Z),
            territory->stone_block_type);
        TEST_CHECK_S32(
            world_get_block_type(world, temple.min.x + 1, temple.min.y + 1, ROOF_Z),
            BLOCK_TYPE_SMOOTH4);
        TEST_CHECK_S32(
            world_get_block_type(world, temple.min.x + 2, temple.min.y + 2, ROOF_Z + 1),
            territory->symbol_block_type);
        TEST_CHECK_S32(
            world_get_block_type(
                world,
                temple.min.x + 2,
                temple.min.y + 2,
                ROOF_Z + FLOOR_HEIGHT),
            territory->symbol_block_type);

        TEST_CHECK_S32(
            world_get_block_type(world, platform.min.x + 1, platform.min.y + 1, ROOF_Z),
            BLOCK_TYPE_SMOOTH2);
    }
    TEST_TALLY_END();

    {
        const IBounds2 east = nation_get_platform_bounds(NATION_TYPE_WOLF);
        s32 platform_mismatch_count = 0;

        s32 x;
        s32 y;
        for (s32 layer = 0; layer < 4; ++layer)
        {
            for (y = east.min.y; y < east.max.y; ++y)
            {
                for (x = east.min.x - 1; x < east.max.x; ++x)
                {
                    const BlockType block = world_get_block_type(world, x, y, ROOF_Z + layer);
                    const s32 last = WORLD_SIZE_IN_CELLS - 1;

                    platform_mismatch_count += (
                        world_get_block_type(world, last - y, x, ROOF_Z + layer) != block
                    );
                    platform_mismatch_count += (
                        world_get_block_type(world, last - x, last - y, ROOF_Z + layer) != block
                    );
                    platform_mismatch_count += (
                        world_get_block_type(world, y, last - x, ROOF_Z + layer) != block
                    );
                }
            }
        }

        TEST_CHECK_S32(platform_mismatch_count, 0);
    }

    TEST_CHECK_S32(world_get_block_type(world, elevator_min, elevator_min, 5), BLOCK_TYPE_METAL2);
    TEST_CHECK_S32(world_get_block_type(world, elevator_min + 5, elevator_min, 2), BLOCK_TYPE_NONE);
    TEST_CHECK_S32(world_get_block_type(world, elevator_min, elevator_min + 5, 2), BLOCK_TYPE_NONE);
    TEST_CHECK_S32(
        world_get_block_type(world, WORLD_CENTER_S32, WORLD_CENTER_S32, FLOOR_SIZE_Z - 1),
        BLOCK_TYPE_NONE);
    TEST_CHECK_S32(
        world_get_block_type(world, WORLD_CENTER_S32, WORLD_CENTER_S32, 3 * FLOOR_SIZE_Z),
        BLOCK_TYPE_NONE);
    TEST_CHECK_S32(
        world_get_block_type(world, WORLD_CENTER_S32, WORLD_CENTER_S32, 0),
        BLOCK_TYPE_METAL2);

    TEST_CHECK_S32(world_get_block_type(world, 0, 0, 0), BLOCK_TYPE_NONE);
    TEST_CHECK_S32(
        world_get_block_type(world, TOWER_BORDER - 1, WORLD_CENTER_S32, ROOF_Z - 2),
        BLOCK_TYPE_NONE);
    TEST_CHECK_S32(world_get_block_type(world, TOWER_BORDER, TOWER_BORDER, 0), BLOCK_TYPE_CAUTION1);

    for (s32 i = 0; i < world->link.count; ++i)
    {
        const Link *link = &world->link.link[i];
        const Area *area_1 = area_list_find(&world->area, link->area_1_id);
        const Area *area_2 = area_list_find(&world->area, link->area_2_id);
        const s32 door_z = world_get_height(area_1->floor_number) + 1;
        const s32 door_x = link->position.x;
        const s32 door_y = link->position.y;

        if (
            area_1->area_type != AREA_TYPE_ROOM &&
            area_2->area_type != AREA_TYPE_ROOM)
        {
            continue;
        }

        door_mismatch_count += (
            world_get_block_type(world, door_x, door_y, door_z) != BLOCK_TYPE_NONE
        );
        door_mismatch_count += (
            world_get_block_type(world, door_x, door_y, door_z + 1) != BLOCK_TYPE_NONE
        );

        if (link->axis == AXIS_X)
        {
            door_mismatch_count += (
                world_get_block_type(world, door_x, door_y + 1, door_z) != BLOCK_TYPE_NONE
            );
        }
        else
        {
            door_mismatch_count += (
                world_get_block_type(world, door_x + 1, door_y, door_z) != BLOCK_TYPE_NONE
            );
        }
    }

    TEST_CHECK_S32(door_mismatch_count, 0);

    for (s32 cell_index = 0; cell_index < WORLD_VOLUME_IN_CELLS; cell_index += 7)
    {
        const IVec3 coordinate = world_cell_index_to_coordinate(cell_index);
        u8 expected = DIRECTION_MASK_NONE;

        for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
        {
            const s32 *normal = DIRECTION_NORMAL[direction];

            if (!world_is_solid(
                world,
                coordinate.x + normal[AXIS_X],
                coordinate.y + normal[AXIS_Y],
                coordinate.z + normal[AXIS_Z]))
            {
                expected |= (u8)(1u << direction);
            }
        }

        mismatch_count += cell[cell_index].direction_mask != expected;
    }

    TEST_CHECK_S32(mismatch_count, 0);
}

static int
test_world_walk_through_link(const World *world,
                             const Link *link)
{
    const s32 axis = link->axis == AXIS_X ? AXIS_Y : AXIS_X;
    const Area *area = area_list_find(&world->area, link->area_1_id);
    const f32 floor_top = (f32)(world_get_height(area->floor_number) + 1);
    const f32 target = (f32)(axis == AXIS_X ? link->position.x : link->position.y) + 2.5f;

    AgentList agents;
    agent_list_init(&agents, test_get_arena(), 64);

    Vec3 position = vec3_make(
        (f32)link->position.x + 0.5f,
        (f32)link->position.y + 0.5f,
        floor_top + 0.95f
    );

    if (axis == AXIS_X)
    {
        position.x -= 1.0f;
    }
    else
    {
        position.y -= 1.0f;
    }

    Agent *agent = agent_list_add(&agents, AGENT_ROLE_NONE, (NationType)0, position, 0.0f);

    for (s32 step = 0; step < STEPS_FROM_SECONDS(5) && vec3_get(agent->position, axis) < target;
         ++step)
    {
        vec3_set(&agent->velocity, axis, 1.0f);
        physics_update_actor(world, agent);
    }

    int passed = vec3_get(agent->position, axis) >= target && agent->position.z >= floor_top;

    return passed;
}

static int
test_world_areas_are_linked(const World *world,
                            const Area *area,
                            const s32 other_area)
{
    s32 link_count;
    const s32 *link_indices = area_link_index_get_indices(
        &world->area_link_index,
        &world->area,
        &world->link,
        area,
        &link_count);

    for (s32 index = 0; index < link_count; ++index)
    {
        if (
            world->link.link[link_indices[index]].area_1_id == other_area ||
            world->link.link[link_indices[index]].area_2_id == other_area)
        {
            return true;
        }
    }

    return false;
}

static void
test_world_walkability(const World *world)
{
    static s32 area_of_cell[WORLD_AREA_IN_CELLS];
    static u8 visited[WORLD_AREA_IN_CELLS];
    static s32 queue[WORLD_AREA_IN_CELLS];
    const s32 tower_max = TOWER_BORDER + TOWER_SIZE;
    const s32 rim = WORLD_CENTER_S32 - ELEVATOR_SIZE / 2 + 1;
    s32 blocked_link_count = 0;
    s32 unwalked_link_count = 0;

    for (s32 i = 0; i < world->link.count; ++i)
    {
        const Link *link = &world->link.link[i];

        blocked_link_count += !world_link_is_walkable(world, link);

        if (link->link_type == LINK_TYPE_WALK)
        {
            unwalked_link_count += !test_world_walk_through_link(world, link);
        }
    }

    TEST_CHECK_S32(blocked_link_count, 0);
    TEST_CHECK_S32(unwalked_link_count, 0);

    TEST_CHECK(!world_is_standable(world, WORLD_CENTER_S32, WORLD_CENTER_S32, 3));
    TEST_CHECK(world_is_standable(world, rim, WORLD_CENTER_S32, 3));
    TEST_CHECK(!world_is_on_tower(TOWER_BORDER - 1, WORLD_CENTER_S32, ROOF_FLOOR_NUMBER + 1));
    s32 x;
    s32 y;
    TEST_CHECK(
        world_is_on_tower(
            nation_get_platform_bounds(NATION_TYPE_EAGLE).min.x,
            nation_get_platform_bounds(NATION_TYPE_EAGLE).min.y,
            ROOF_FLOOR_NUMBER));
    TEST_CHECK(
        !world_is_on_tower(
            nation_get_platform_bounds(NATION_TYPE_EAGLE).min.x,
            nation_get_platform_bounds(NATION_TYPE_EAGLE).min.y,
            ROOF_FLOOR_NUMBER - 1));
    TEST_CHECK(!world_is_on_tower(TOWER_BORDER, WORLD_CENTER_S32, 3));
    TEST_CHECK(!world_is_on_tower(tower_max - 1, WORLD_CENTER_S32, 3));

    TEST_TALLY_BEGIN();
    for (s32 floor_number = 0; floor_number <= ROOF_FLOOR_NUMBER; ++floor_number)
    {
        s32 area_count;
        const s32 *area_indices = area_floor_index_get_indices(
            &world->area_floor_index,
            &world->area,
            floor_number,
            &area_count);
        s32 standable_count = 0;
        s32 reached_count = 0;
        s32 off_tower_count = 0;
        s32 unlinked_step_count = 0;
        s32 stranded_room_count = 0;
        s32 head = 0;
        s32 tail = 0;

        memset(visited, 0, sizeof(visited));

        for (s32 index = 0; index < WORLD_AREA_IN_CELLS; ++index)
        {
            area_of_cell[index] = INDEX_NONE;
        }

        for (s32 index = 0; index < area_count; ++index)
        {
            const IBounds2 bounds = world->area.area[area_indices[index]].bounds;

            for (y = bounds.min.y; y < bounds.max.y; ++y)
            {
                for (x = bounds.min.x; x < bounds.max.x; ++x)
                {
                    area_of_cell[x + y * WORLD_SIZE_IN_CELLS] = area_indices[index];
                }
            }
        }

        for (y = 0; y < WORLD_SIZE_IN_CELLS; ++y)
        {
            for (x = 0; x < WORLD_SIZE_IN_CELLS; ++x)
            {
                if (world_is_standable(world, x, y, floor_number))
                {
                    standable_count++;
                    off_tower_count += area_of_cell[x + y * WORLD_SIZE_IN_CELLS] == INDEX_NONE;
                }
            }
        }

        queue[tail++] = rim + WORLD_CENTER_S32 * WORLD_SIZE_IN_CELLS;
        visited[queue[0]] = 1;

        while (head < tail)
        {
            const s32 cell = queue[head++];
            const s32 cell_x = cell % WORLD_SIZE_IN_CELLS;
            const s32 cell_y = cell / WORLD_SIZE_IN_CELLS;

            reached_count++;

            for (s32 direction = 0; direction < DIRECTION_UP; ++direction)
            {
                const s32 next_x = cell_x + DIRECTION_NORMAL[direction][AXIS_X];
                const s32 next_y = cell_y + DIRECTION_NORMAL[direction][AXIS_Y];

                if (!world_is_standable(world, next_x, next_y, floor_number))
                {
                    continue;
                }

                s32 next = next_x + next_y * WORLD_SIZE_IN_CELLS;

                if (area_of_cell[cell] != area_of_cell[next] &&
                    !test_world_areas_are_linked(
                        world,
                        &world->area.area[area_of_cell[cell]],
                        world->area.area[area_of_cell[next]].area_id))
                {
                    unlinked_step_count++;
                }

                if (!visited[next])
                {
                    visited[next] = 1;
                    queue[tail++] = next;
                }
            }
        }

        for (s32 index = 0; index < area_count; ++index)
        {
            const IBounds2 bounds = world->area.area[area_indices[index]].bounds;
            int is_reached = false;

            if (world->area.area[area_indices[index]].area_type != AREA_TYPE_ROOM)
            {
                continue;
            }

            for (y = bounds.min.y; y < bounds.max.y; ++y)
            {
                for (x = bounds.min.x; x < bounds.max.x; ++x)
                {
                    is_reached = is_reached || visited[x + y * WORLD_SIZE_IN_CELLS];
                }
            }

            stranded_room_count += !is_reached;
        }

        TEST_CHECK_S32(off_tower_count, 0);
        TEST_CHECK_S32(reached_count, standable_count);
        TEST_CHECK_S32(unlinked_step_count, 0);
        TEST_CHECK_S32(stranded_room_count, 0);
    }
    TEST_TALLY_END();
}

static void
test_world_content(void)
{
    static World world;
    const IBounds2 room_bounds = ibounds2_make(40, 50, 70, 90);
    s32 content_count = 0;
    s32 stray_count = 0;

    world_quit(&world);
    memset(&world, 0, sizeof(world));
    random_seed(&world.random, WORLD_SEED);
    world_init_lists(&world);

    Area record;
    record.area_id = area_list_issue_id(&world.area);
    record.area_type = AREA_TYPE_ROOM;
    record.floor_number = 0;
    record.bounds = room_bounds;
    area_list_insert(&world.area, &record);

    record.area_id = area_list_issue_id(&world.area);
    record.bounds = ibounds2_make(100, 100, 102, 140);
    area_list_insert(&world.area, &record);

    record.area_id = area_list_issue_id(&world.area);
    record.area_type = AREA_TYPE_FREE;
    record.bounds = ibounds2_make(120, 100, 160, 140);
    area_list_insert(&world.area, &record);

    record.area_id = area_list_issue_id(&world.area);
    record.area_type = AREA_TYPE_ROOM;
    record.floor_number = 1;
    record.bounds = ibounds2_make(180, 100, 220, 140);
    area_list_insert(&world.area, &record);

    world_place_content(&world, 0);

    for (s32 z = 0; z < 2 * FLOOR_SIZE_Z; ++z)
    {
        for (s32 y = 0; y < WORLD_SIZE_IN_CELLS; ++y)
        {
            for (s32 x = 0; x < WORLD_SIZE_IN_CELLS; ++x)
            {
                const BlockType block_type = world_get_block_type(&world, x, y, z);

                if (block_type == BLOCK_TYPE_NONE)
                {
                    continue;
                }

                int is_inside =
                    x > room_bounds.min.x && x < room_bounds.max.x - 1 &&
                    y > room_bounds.min.y && y < room_bounds.max.y - 1 &&
                    z >= 1 && z <= ROOM_CONTENT_HEIGHT_MAX;

                int is_level_block = (
                    block_type >= BLOCK_TYPE_SERVER3 &&
                    block_type <= BLOCK_TYPE_SERVER7
                );

                content_count++;
                stray_count += !(is_inside && is_level_block);
            }
        }
    }

    TEST_CHECK(content_count > 0);
    TEST_CHECK_S32(stray_count, 0);

    world_place_content(&world, ROOF_FLOOR_NUMBER);

    TEST_CHECK_S32(test_world_count_blocks(
        &world,
        ivec3_make(0, 0, ROOF_Z),
        ivec3_make(WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, FLOOR_SIZE_Z),
        BLOCK_TYPE_NONE),
        WORLD_AREA_IN_CELLS * FLOOR_SIZE_Z);

    world_quit(&world);
}

static void
test_world_crossings(const World *world)
{
    const LinkList *link = &world->link;
    s32 checked_count = 0;
    s32 crossing_count = 0;

    for (s32 i = 0; i < link->count && checked_count < 200; ++i)
    {
        if (link->link[i].link_type != LINK_TYPE_WALK)
        {
            continue;
        }

        const s32 floor_number = area_list_find(&world->area, link->link[i].area_1_id)
            ->floor_number;
        const s32 along = link->link[i].axis;
        const s32 across = along == AXIS_X ? AXIS_Y : AXIS_X;

        for (s32 offset = -1; offset <= 2; ++offset)
        {
            s32 cell[AXIS_COUNT] = { 0, 0, 0 };
            const IVec2 position = link->link[i].position;

            cell[along] = along == AXIS_X ? position.x : position.y;
            cell[across] = (across == AXIS_X ? position.x : position.y) + offset;

            crossing_count += world_is_on_crossing(world, cell[AXIS_X], cell[AXIS_Y], floor_number);

            cell[along] += NAVIGATION_CROSSING_CLEARANCE;
            crossing_count += world_is_on_crossing(world, cell[AXIS_X], cell[AXIS_Y], floor_number);
        }

        ++checked_count;
    }

    TEST_CHECK(checked_count > 0);
    TEST_CHECK_S32(crossing_count, checked_count * 8);

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        s32 clear_count = 0;

        for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
        {
            s32 x;
            s32 y;
            scavenge_get_stash_spot((NationType)nation, spot, &x, &y);
            clear_count += !world_is_on_crossing(world, x, y, ROOF_FLOOR_NUMBER);
        }

        TEST_CHECK(clear_count >= STASH_ROW_COUNT * STASH_COLUMN_COUNT / 2);
    }
    TEST_TALLY_END();
}

static void
test_world_ceiling_layers(const World *world)
{
    s32 slab_count = 0;
    s32 bare_count = 0;
    s32 stray_count = 0;

    TEST_CHECK_S32(FLOOR_CEILING_Z, FLOOR_HEIGHT + 1);
    TEST_CHECK_S32(FLOOR_SIZE_Z, FLOOR_CEILING_Z + 1);

    for (s32 floor_number = 0; floor_number < ROOF_FLOOR_NUMBER; ++floor_number)
    {
        const s32 ceiling_z = world_get_height(floor_number) + FLOOR_CEILING_Z;

        for (s32 y = 0; y < WORLD_SIZE_IN_CELLS; ++y)
        {
            for (s32 x = 0; x < WORLD_SIZE_IN_CELLS; ++x)
            {
                const int has_slab = world_is_solid(world, x, y, ceiling_z + 1);
                const int has_ceiling = world_is_solid(world, x, y, ceiling_z);

                slab_count += has_slab;
                bare_count += has_slab && !has_ceiling;
                stray_count += has_ceiling && !has_slab && x >= TOWER_BORDER;
            }
        }
    }

    TEST_CHECK(slab_count > 0);
    TEST_CHECK_S32(bare_count, 0);
    TEST_CHECK_S32(stray_count, 0);

    TEST_CHECK_S32(
        world_get_block_type(world, TOWER_BORDER + 1, TOWER_BORDER + 1, FLOOR_CEILING_Z),
        BLOCK_TYPE_SMOOTH2);
    TEST_CHECK_S32(
        world_get_block_type(world, TOWER_BORDER + 1, TOWER_BORDER + 1, FLOOR_CEILING_Z + 1),
        BLOCK_TYPE_SMOOTH2);
}

void
test_world_run(void)
{
    const World *world = test_get_world();

    test_world_coordinates();
    test_world_shapes_and_queries();
    test_world_borders();
    test_world_generated_areas(world);
    test_world_generated_cells(world);
    test_world_ceiling_layers(world);
    test_world_walkability(world);
    test_world_crossings(world);
    test_world_content();
}
