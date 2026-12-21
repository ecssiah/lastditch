// ============================================================================
// File:    tests/test_construction.c
// Layer:   test
// Purpose: Tests of the Develop rule: the plating station, the exchange of server
//          blocks for plating and plating for blocks, the buildings nations put up
//          and the generations of the insignia those buildings show.
// ============================================================================

#include <string.h>

#include "app/action.h"
#include "app/construction.h"
#include "app/culture.h"
#include "app/blueprint.h"
#include "app/menu.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/survival.h"
#include "app/world.h"
#include "test.h"

// ----------------------------------------------------------------------------
// Constants: test lengths
// Purpose:   How long the simulated games of this file run, in simulation steps.
// ----------------------------------------------------------------------------
// Longest a nation under Develop is given to raise its plating station: 5 minutes.
#define TEST_CONSTRUCTION_STATION_STEPS STEPS_FROM_SECONDS(300)
// Longest a nation under Develop is given to finish its buildings: 2 hours.
#define TEST_CONSTRUCTION_GAME_STEPS STEPS_FROM_SECONDS(7200)
// Plating the tribe of the Develop test is kept supplied with once its station stands.
#define TEST_CONSTRUCTION_PLATING 100000
// Floors, the roof among them, the highest room of the Develop test reaches, at the least.
#define TEST_CONSTRUCTION_STOREYS_MIN 3
// Rooms above the roof the Develop test raises, at the least.
#define TEST_CONSTRUCTION_UPPER_ROOMS_MIN 4
// How long each judge is given to finish a building of its own: 40 minutes. Most finish
// well inside that, but games vary. This catches a judge that never finishes.
#define TEST_CONSTRUCTION_JUDGE_STEPS STEPS_FROM_SECONDS(2400)
// Most routes that may fail in that time, across every agent of the game.
#define TEST_CONSTRUCTION_FAILED_ROUTES_MAX 20

// ----------------------------------------------------------------------------
// Function: test_construction_reach
// Purpose:  Marks every column of every floor above the tower's floors that can be
//           walked to from the elevator's rim on the roof: across the floor, and up
//           and down ladders from one floor to the next.
// Params:   world - the world to read
//           seen  - receives a mark for each column reached, by floor from the roof,
//                   then Y, then X
// Returns:  nothing
// Reads:    world.cell.block_type, world.ladder
// Writes:   seen
// ----------------------------------------------------------------------------
#define TEST_REACH_FLOORS (FLOOR_COUNT - ROOF_FLOOR_NUMBER)

static void
test_construction_reach(const World *world,
                        u8 seen[TEST_REACH_FLOORS][WORLD_SIZE_IN_CELLS][WORLD_SIZE_IN_CELLS])
{
    static s32 queue[TEST_REACH_FLOORS * WORLD_AREA_IN_CELLS];
    const IVec2 rim = world_get_elevator_rim(0);
    s32 head = 0;
    s32 tail = 0;

    memset(seen, 0, sizeof(u8) * TEST_REACH_FLOORS * WORLD_AREA_IN_CELLS);

    seen[0][rim.y][rim.x] = 1;
    queue[tail++] = rim.y * WORLD_SIZE_IN_CELLS + rim.x;

    while (head < tail)
    {
        const s32 here = queue[head++];
        const s32 level = here / WORLD_AREA_IN_CELLS;
        const s32 x = here % WORLD_SIZE_IN_CELLS;
        const s32 y = here / WORLD_SIZE_IN_CELLS % WORLD_SIZE_IN_CELLS;
        const s32 floor = ROOF_FLOOR_NUMBER + level;

        for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
        {
            const s32 next_x = x + DIRECTION_NORMAL[direction][AXIS_X];
            const s32 next_y = y + DIRECTION_NORMAL[direction][AXIS_Y];
            const s32 next_level = level + DIRECTION_NORMAL[direction][AXIS_Z];

            // Floors are changed only by a ladder that runs through the column between them.
            if (next_level != level)
            {
                const s32 lower = s32_min(level, next_level) + ROOF_FLOOR_NUMBER;

                if (next_level < 0 ||
                    next_level >= TEST_REACH_FLOORS ||
                    !world_is_ladder(world, x, y, world_get_height(lower) + 1) ||
                    !world_is_ladder(world, x, y, world_get_height(lower + 1) + 1))
                {
                    continue;
                }
            }

            if (next_x < 0 ||
                next_y < 0 ||
                next_x >= WORLD_SIZE_IN_CELLS ||
                next_y >= WORLD_SIZE_IN_CELLS ||
                seen[next_level][next_y][next_x] ||
                !world_is_standable(world, next_x, next_y, ROOF_FLOOR_NUMBER + next_level))
            {
                continue;
            }

            seen[next_level][next_y][next_x] = 1;
            queue[tail++] = (
                next_level * WORLD_AREA_IN_CELLS +
                next_y * WORLD_SIZE_IN_CELLS +
                next_x
            );
        }

        (void)floor;
    }
}

// ----------------------------------------------------------------------------
// Function: test_construction_inside_is_reached
// Purpose:  Tests that every standable column inside a finished room or hallway, within
//           its walls, can be walked to from the roof.
// Params:   world      - the world to read
//           population - population database
//           structure  - row of the project
//           seen       - what test_construction_reach marked
// Returns:  true when all of it can.
// Reads:    world.cell.block_type, population.structure
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
test_construction_inside_is_reached(const World *world,
                                    const Population *population,
                                    const s32 structure,
                                    u8 seen[TEST_REACH_FLOORS][WORLD_SIZE_IN_CELLS]
                                           [WORLD_SIZE_IN_CELLS])
{
    const StructureTable *table = &population->structure;
    const s32 floor = table->floor_number[structure];
    const s32 level = floor - ROOF_FLOOR_NUMBER;
    s32 inside = 0;

    for (s32 y = table->top_min_y[structure] + 1; y < table->top_max_y[structure] - 1; ++y)
    {
        for (s32 x = table->top_min_x[structure] + 1; x < table->top_max_x[structure] - 1; ++x)
        {
            if (world_is_standable(world, x, y, floor))
            {
                ++inside;

                if (!seen[level][y][x])
                {
                    return false;
                }
            }
        }
    }

    return inside > 0;
}

// ----------------------------------------------------------------------------
// Function: test_construction_cell_is_opened
// Purpose:  Tests whether a cell of wall is to have a doorway cut through it, for a room
//           built on to it or a hallway, so that it may already be gone.
// Params:   population - population database
//           x          - cell along X
//           y          - cell along Y
//           z          - cell along Z
// Returns:  true when a doorway covers it.
// Reads:    population.structure_slice
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
test_construction_cell_is_opened(const Population *population,
                                 const s32 x,
                                 const s32 y,
                                 const s32 z)
{
    const StructureSliceTable *slice = &population->structure_slice;

    for (s32 row = 0; row < slice->row_count; ++row)
    {
        if (slice->kind[row] == SLICE_KIND_OPENING && slice->x[row] == x && slice->y[row] == y &&
            z >= slice->z_min[row] && z < slice->z_min[row] + slice->height[row])
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: test_construction_structure_keeps_floors
// Purpose:  Tests that a finished building's storeys lie on the floors of the world: its
//           walls fill every cell from one floor's slab up to the next, its doors are the
//           only gaps in them, and the floors it lays are in the world's slab layers.
// Params:   world      - the world to read
//           population - population database
//           structure  - row of the building
// Returns:  true when every storey keeps to its floor.
// Reads:    world.cell.block_type, population.structure, population.structure_slice
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
test_construction_structure_keeps_floors(const World *world,
                                         const Population *population,
                                         const s32 structure)
{
    const StructureSliceTable *slice = &population->structure_slice;
    const s32 first = population->structure.first_slice[structure];
    const s32 count = population->structure.slice_count[structure];

    for (s32 row = first; row < first + count; ++row)
    {
        const s32 floor_z = world_get_height(slice->stand_floor[row]);
        const s32 top = slice->z_min[row] + slice->height[row] - 1;

        if (slice->kind[row] == SLICE_KIND_FLOOR)
        {
            if (slice->height[row] != 1 ||
                slice->z_min[row] != floor_z ||
                slice->z_min[row] % FLOOR_SIZE_Z != 0)
            {
                return false;
            }
        }
        else if (slice->kind[row] == SLICE_KIND_WALL &&
                 population->structure.kind[structure] == STRUCTURE_KIND_HALLWAY)
        {
            // A hallway's walls and its ceiling end a block above a door's height.
            if (top != floor_z + CONSTRUCTION_DOOR_HEIGHT + 1)
            {
                return false;
            }
        }
        else if (slice->kind[row] == SLICE_KIND_WALL && slice->window_part[row] == WINDOW_PART_SILL)
        {
            // The sill of a window rises from the floor to the window.
            if (slice->z_min[row] != floor_z + 1 || slice->height[row] != CONSTRUCTION_WINDOW_SILL)
            {
                return false;
            }
        }
        else if (slice->kind[row] == SLICE_KIND_WALL &&
                 slice->window_part[row] == WINDOW_PART_INFILL)
        {
            // A window filled in is filled from its sill to its head.
            if (slice->z_min[row] != floor_z + 1 + CONSTRUCTION_WINDOW_SILL ||
                slice->height[row] != CONSTRUCTION_WINDOW_HEIGHT)
            {
                return false;
            }
        }
        else if (slice->kind[row] == SLICE_KIND_WALL && slice->window_part[row] == WINDOW_PART_HEAD)
        {
            // The head of a window reaches from the window up to the floor above.
            if (top != floor_z + FLOOR_HEIGHT ||
                slice->height[row] !=
                FLOOR_HEIGHT - CONSTRUCTION_WINDOW_SILL - CONSTRUCTION_WINDOW_HEIGHT)
            {
                return false;
            }
        }
        else if (slice->kind[row] == SLICE_KIND_WALL)
        {
            if (top != floor_z + FLOOR_HEIGHT ||
                (slice->height[row] != FLOOR_HEIGHT &&
                 slice->height[row] != FLOOR_HEIGHT - CONSTRUCTION_DOOR_HEIGHT))
            {
                return false;
            }
        }
        else if (slice->kind[row] == SLICE_KIND_OPENING)
        {
            // A doorway is cut through the whole height of a door.
            for (s32 z = slice->z_min[row]; z <= top; ++z)
            {
                if (world_is_solid(world, slice->x[row], slice->y[row], z))
                {
                    return false;
                }
            }

            if (slice->z_min[row] != floor_z + 1 || slice->height[row] != CONSTRUCTION_DOOR_HEIGHT)
            {
                return false;
            }

            continue;
        }
        else if (slice->height[row] != FLOOR_SIZE_Z + WALK_CLEARANCE_Z)
        {
            return false;
        }

        for (s32 z = slice->z_min[row]; slice->kind[row] != SLICE_KIND_LADDER && z <= top; ++z)
        {
            if (!world_is_solid(world, slice->x[row], slice->y[row], z) &&
                !test_construction_cell_is_opened(population, slice->x[row], slice->y[row], z))
            {
                return false;
            }
        }
    }

    return true;
}

// ----------------------------------------------------------------------------
// Function: test_construction_slices_are_whole
// Purpose:  Tests the rule of the slices at one moment: nothing stands of a slice nobody
//           has started, a slice with blocks in it has an agent at work on it unless it
//           is done, and no later stage is begun before the stages before it are done.
// Params:   world      - the world to read
//           population - population database
// Returns:  true when the rule holds.
// Reads:    world.cell.block_type, population.tasks, population.structure,
//           population.structure_slice
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
test_construction_slices_are_whole(const World *world,
                                   const Population *population)
{
    const StructureSliceTable *slice = &population->structure_slice;
    const TaskTable *tasks = &population->tasks;

    for (s32 row = 0; row < slice->row_count; ++row)
    {
        s32 solid = 0;

        for (s32 cell = 0;
             slice->kind[row] != SLICE_KIND_LADDER && cell < slice->height[row];
             ++cell)
        {
            const s32 z = slice->z_min[row] + cell;
            const int is_solid = (
                world_is_solid(world, slice->x[row], slice->y[row], z) ||
                (slice->kind[row] != SLICE_KIND_OPENING &&
                 test_construction_cell_is_opened(population, slice->x[row], slice->y[row], z))
            );

            // A doorway is done where the wall is gone.
            solid += slice->kind[row] == SLICE_KIND_OPENING ? !is_solid : is_solid;
        }

        if (slice->is_built[row])
        {
            if (slice->kind[row] != SLICE_KIND_LADDER && solid != slice->height[row])
            {
                return false;
            }

            // Every slice of the stages before it is done, and so is every part of those.
            for (s32 other = population->structure.first_slice[slice->structure[row]];
                 other < row;
                 ++other)
            {
                if (slice->stage[other] < slice->stage[row] && !slice->is_built[other])
                {
                    return false;
                }
            }

            continue;
        }

        if (solid > 0)
        {
            int is_worked_on = false;

            for (s32 agent = 0; agent < tasks->row_count && !is_worked_on; ++agent)
            {
                for (s32 index = 0; index < tasks->task_count[agent]; ++index)
                {
                    const s32 offset = agent * TASK_CAPACITY + index;

                    is_worked_on = (
                        is_worked_on ||
                        (tasks->type[offset] == TASK_TYPE_BUILD_SLICE && tasks->x[offset] == row)
                    );
                }
            }

            if (!is_worked_on)
            {
                return false;
            }
        }
    }

    return true;
}

// ----------------------------------------------------------------------------
// Function: test_construction_tables
// Purpose:  Tests the fixed parts of construction: where stations and stores lie, the
//           and what building means to an agent's rest.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_construction_tables(void)
{
    const World *world = test_get_world();

    TEST_CHECK(strcmp(ACTIVITY_TABLE[ACTIVITY_BUILD].name, "Build") == 0);
    TEST_CHECK(ACTIVITY_TABLE[ACTIVITY_BUILD].energy_per_step < 0.0f);

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const IVec3 station = nation_get_plating_station_cell((NationType)nation);
        const IBounds2 temple = nation_get_temple_bounds((NationType)nation);

        // The temple is holy ground: the station and the store stand out of it, on free floor.
        const IVec3 storage = nation_get_storage_cell((NationType)nation);

        TEST_CHECK(station.x < temple.min.x ||
                   station.x >= temple.max.x ||
                   station.y < temple.min.y ||
                   station.y >= temple.max.y);
        TEST_CHECK(storage.x < temple.min.x ||
                   storage.x >= temple.max.x ||
                   storage.y < temple.min.y ||
                   storage.y >= temple.max.y);
        TEST_CHECK(!world_is_solid(world, station.x, station.y, station.z));
        TEST_CHECK_S32(world_get_block_type(world, storage.x, storage.y, storage.z),
                       BLOCK_TYPE_STORAGE);

        for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
        {
            s32 x;
            s32 y;

            scavenge_get_stash_spot((NationType)nation, spot, &x, &y);

            TEST_CHECK(x != station.x || y != station.y);
            TEST_CHECK(x != storage.x || y != storage.y);
            TEST_CHECK(x < temple.min.x ||
                       x >= temple.max.x ||
                       y < temple.min.y ||
                       y >= temple.max.y);

            // Piles stand beside the main path, not on it.
            const IBounds2 path = nation_get_layout_bounds(
                (NationType)nation,
                0,
                TOWER_SIZE / 2,
                -ROOF_PATH_WIDTH / 2,
                ROOF_PATH_WIDTH / 2);

            TEST_CHECK(x < path.min.x || x >= path.max.x || y < path.min.y || y >= path.max.y);
        }

    }
    TEST_TALLY_END();
}

// ----------------------------------------------------------------------------
// Function: test_construction_temples
// Purpose:  Tests the temples and the tower's height: the tower reaches as high as ever on
//           more, lower floors, and each temple has three storeys, each smaller than the
//           last, with a patio around it and two ladders inside it up to the next.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_construction_temples(void)
{
    const World *world = test_get_world();

    TEST_CHECK_S32(ROOF_Z, 96);
    TEST_CHECK_S32(FLOOR_HEIGHT, 5);
    TEST_CHECK_S32(FLOOR_SIZE_Z, FLOOR_HEIGHT + 1);

    TEST_TALLY_BEGIN();
    // Every floor of the tower still holds server blocks somewhere.
    for (s32 floor_number = 0; floor_number < TOWER_FLOOR_COUNT; ++floor_number)
    {
        const s32 level = world_get_content_level(world_get_height(floor_number));

        TEST_CHECK(level >= 1 && level <= CONTENT_LEVEL_COUNT);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        for (s32 level = 0; level < TEMPLE_FLOOR_COUNT; ++level)
        {
            const IBounds2 storey = nation_get_temple_floor_bounds((NationType)nation, level);
            const s32 ceiling_z = ROOF_Z + (level + 1) * FLOOR_SIZE_Z;

            // A ceiling of the storey's own size, on the next floor line, and open height below.
            TEST_CHECK(world_is_solid(world, storey.min.x, storey.min.y, ceiling_z));
            TEST_CHECK(world_is_solid(world, storey.max.x - 1, storey.max.y - 1, ceiling_z));
            TEST_CHECK(!world_is_solid(world, storey.min.x - 1, storey.min.y, ceiling_z));
            TEST_CHECK(!world_is_solid(world, storey.max.x, storey.max.y - 1, ceiling_z));
            TEST_CHECK(!world_is_solid(world, storey.min.x + 5, storey.min.y + 4, ceiling_z - 1));

            if (level > 0)
            {
                // The patio: the floor below reaches out around this storey, open to the sky.
                TEST_CHECK(world_is_standable(world,
                                              storey.min.x - 1,
                                              storey.min.y + 1,
                                              ROOF_FLOOR_NUMBER + level));
                TEST_CHECK(!world_is_solid(world, storey.min.x - 1, storey.min.y + 1, ceiling_z));
            }

            if (level + 1 == TEMPLE_FLOOR_COUNT)
            {
                continue;
            }

            const IBounds2 next = nation_get_temple_floor_bounds((NationType)nation, level + 1);

            for (s32 index = 0; index < TEMPLE_LADDERS_PER_FLOOR; ++index)
            {
                s32 x;
                s32 y;
                u8 direction;

                nation_get_temple_ladder((NationType)nation, level, index, &x, &y, &direction);

                // Inside this storey and the next, through an opening in the ceiling between.
                TEST_CHECK(x > storey.min.x &&
                           x < storey.max.x - 1 &&
                           y > storey.min.y &&
                           y < storey.max.y - 1);
                TEST_CHECK(x > next.min.x &&
                           x < next.max.x - 1 &&
                           y > next.min.y &&
                           y < next.max.y - 1);
                TEST_CHECK(!world_is_solid(world, x, y, ceiling_z));
                TEST_CHECK(world_is_ladder(world,
                                           x,
                                           y,
                                           world_get_height(ROOF_FLOOR_NUMBER + level) + 1));
                TEST_CHECK(world_is_standable(world, x, y, ROOF_FLOOR_NUMBER + level));
                TEST_CHECK(world_is_standable(world, x, y, ROOF_FLOOR_NUMBER + level + 1));

                // It stands clear of the pillars, and of the ladders of the other storey.
                for (s32 z = ceiling_z - FLOOR_HEIGHT; z < ceiling_z; ++z)
                {
                    TEST_CHECK(!world_is_solid(world, x, y, z));
                }

                for (s32 other = 0;
                     other < TEMPLE_LADDERS_PER_FLOOR && level + 2 < TEMPLE_FLOOR_COUNT;
                     ++other)
                {
                    s32 other_x;
                    s32 other_y;
                    u8 other_direction;

                    nation_get_temple_ladder((NationType)nation,
                                             level + 1,
                                             other,
                                             &other_x,
                                             &other_y,
                                             &other_direction);

                    TEST_CHECK(x != other_x || y != other_y);
                }
            }
        }
    }
    TEST_TALLY_END();

    // An agent can really walk up: from the roof to the patio of the top storey.
    static World own_world;
    static Population population;
    static Action action;

    memset(&own_world, 0, sizeof(own_world));
    memset(&population, 0, sizeof(population));

    world_init(&own_world);
    test_init_population(&population);
    action_init(&action);

    test_keep_tribes_home(&population);

    const NationType nation = rule_get_judge_nation(&population);
    const IBounds2 top = nation_get_temple_floor_bounds(nation, TEMPLE_FLOOR_COUNT - 1);
    const s32 goal_x = top.min.x - 1;
    const s32 goal_y = top.min.y + 1;
    const s32 goal_floor = ROOF_FLOOR_NUMBER + TEMPLE_FLOOR_COUNT - 1;
    s32 actor_row = TABLE_ROW_NONE;

    for (s32 row = 0; row < population.tasks.row_count && actor_row == TABLE_ROW_NONE; ++row)
    {
        const s32 candidate = actor_table_find_row(&population.actor,
                                                   population.tasks.actor_id[row]);

        if (population.actor.nation_type[candidate] == nation)
        {
            actor_row = candidate;
            population.tasks.task_count[row] = 0;
            task_table_append(&population.tasks,
                              row,
                              TASK_TYPE_WALK,
                              goal_x,
                              goal_y,
                              goal_floor,
                              0);
        }
    }

    int reached = false;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(200) && !reached; ++step)
    {
        action_update(&action, &own_world, &population);

        reached = (
            (world_get_floor((s32)f32_floor(population.actor.position[AXIS_Z][actor_row])) ==
             goal_floor) &&
            ((s32)f32_floor(population.actor.position[AXIS_X][actor_row]) == goal_x) &&
            ((s32)f32_floor(population.actor.position[AXIS_Y][actor_row]) == goal_y)
        );
    }

    TEST_CHECK(reached);

    population_quit(&population);
    world_quit(&own_world);
}

// ----------------------------------------------------------------------------
// Function: test_construction_generations
// Purpose:  Tests that a tribe's insignia keeps its generations: a new one leaves the
//           older ones as they were, and the blocks of each are their own.
// Params:   none
// Returns:  nothing
// Reads:    the template files
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_construction_generations(void)
{
    static Culture culture;
    static PatternDesign design;
    const NationType nation = NATION_TYPE_LION;
    const s32 slot = DESIGN_TARGET_TABLE[DESIGN_TARGET_INSIGNIA].slot;

    TEST_CHECK(culture_init(&culture, test_get_asset_directory()));
    TEST_CHECK_S32(culture.generation[DESIGN_TARGET_INSIGNIA][nation], 0);
    TEST_CHECK_S32(culture_get_pattern_block(&culture, DESIGN_TARGET_INSIGNIA, nation),
                   BLOCK_TYPE_INSIGNIA_LION_G01);

    const PatternDesign *first = &culture.pattern_generation[slot][nation][0];

    TEST_CHECK(memcmp(first,
                      culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, nation),
                      sizeof(*first)) == 0);

    // Before anything is built with it, a design only replaces the one in use.
    memset(&design, 0x40, sizeof(design));
    culture_adopt(&culture, DESIGN_TARGET_INSIGNIA, nation, NULL, &design);

    TEST_CHECK_S32(culture.generation[DESIGN_TARGET_INSIGNIA][nation], 0);
    TEST_CHECK(memcmp(first, &design, sizeof(design)) == 0);

    // A new generation leaves the old one as it was.
    TEST_CHECK(culture_begin_generation(&culture, DESIGN_TARGET_INSIGNIA, nation));

    memset(&design, 0x80, sizeof(design));
    culture_adopt(&culture, DESIGN_TARGET_INSIGNIA, nation, NULL, &design);

    TEST_CHECK_S32(culture.generation[DESIGN_TARGET_INSIGNIA][nation], 1);
    TEST_CHECK_S32(culture_get_pattern_block(&culture, DESIGN_TARGET_INSIGNIA, nation),
                   BLOCK_TYPE_INSIGNIA_LION_G02);
    TEST_CHECK(first->pixel[0] == 0x40);
    TEST_CHECK(culture.pattern_generation[slot][nation][1].pixel[0] == 0x80);
    TEST_CHECK(memcmp(culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, nation),
                      &design,
                      sizeof(design)) == 0);

    // Other tribes' designs have nothing to do with it.
    TEST_CHECK_S32(culture.generation[DESIGN_TARGET_INSIGNIA][NATION_TYPE_BEAR], 0);

    TEST_TALLY_BEGIN();
    // Each generation shows on a block of its own, with the insignia on its four sides.
    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        for (s32 generation = 0; generation < DESIGN_GENERATION_CAPACITY; ++generation)
        {
            const BlockType block = design_get_generation_block(
                DESIGN_TARGET_INSIGNIA,
                (NationType)row,
                generation);
            const FaceType face = design_get_generation_face(
                DESIGN_TARGET_INSIGNIA,
                (NationType)row,
                generation);

            TEST_CHECK_S32(BLOCK_FACE_TYPE[block][DIRECTION_EAST], face);
            TEST_CHECK_S32(BLOCK_FACE_TYPE[block][DIRECTION_SOUTH], face);
            TEST_CHECK_S32(
                BLOCK_FACE_TYPE[block][DIRECTION_UP],
                BLOCK_FACE_TYPE[culture_get_insignia_block_type((NationType)row)][DIRECTION_UP]);
        }
    }
    TEST_TALLY_END();

    // A nation out of generations stays on its last, and a voxel design has none.
    while (culture_begin_generation(&culture, DESIGN_TARGET_INSIGNIA, nation))
    {
    }

    TEST_CHECK_S32(culture.generation[DESIGN_TARGET_INSIGNIA][nation],
                   DESIGN_GENERATION_CAPACITY - 1);
    TEST_CHECK(!culture_begin_generation(&culture, DESIGN_TARGET_JUDGE_CROWN, nation));
}

// ----------------------------------------------------------------------------
// Function: test_construction_check_windows
// Purpose:  Checks the windows of every finished room: each is two cells of one side,
//           clear of its corners, open from its sill to its head on to nothing built on
//           its floor, or filled in, once it is finished, by the project later built
//           against it.
// Params:   world        - the world to read
//           population   - population database
//           window_cells - receives the cells of window found
//           filled_cells - receives how many of them are filled in
// Returns:  nothing
// Reads:    world.cell.block_type, population.structure, population.structure_slice
// Writes:   window_cells, filled_cells, the check counters
// ----------------------------------------------------------------------------
static void
test_construction_check_windows(const World *world,
                                const Population *population,
                                s32 *window_cells,
                                s32 *filled_cells)
{
    const StructureTable *structure = &population->structure;
    const StructureSliceTable *slice = &population->structure_slice;

    *window_cells = 0;
    *filled_cells = 0;

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < slice->row_count; ++row)
    {
        const s32 owner = slice->structure[row];

        if (slice->window_part[row] != WINDOW_PART_SILL || !structure->is_complete[owner])
        {
            continue;
        }

        const s32 x = slice->x[row];
        const s32 y = slice->y[row];
        const s32 floor = structure->floor_number[owner];
        const s32 gap_z = slice->z_min[row] + CONSTRUCTION_WINDOW_SILL;
        const int on_x_wall = (
            x == structure->top_min_x[owner] ||
            x == structure->top_max_x[owner] - 1
        );
        const int on_y_wall = (
            y == structure->top_min_y[owner] ||
            y == structure->top_max_y[owner] - 1
        );
        const s32 out_x = (
            (x == structure->top_min_x[owner])
            ? x - 1
            : ((x == structure->top_max_x[owner] - 1) ? x + 1 : x)
        );
        const s32 out_y = (
            (y == structure->top_min_y[owner])
            ? y - 1
            : ((y == structure->top_max_y[owner] - 1) ? y + 1 : y)
        );
        s32 infill = TABLE_ROW_NONE;
        s32 cover = TABLE_ROW_NONE;
        int has_neighbor = false;

        TEST_CHECK_S32(structure->kind[owner], STRUCTURE_KIND_ROOM);
        TEST_CHECK(on_x_wall != on_y_wall);

        for (s32 other = 0; other < slice->row_count; ++other)
        {
            // Stacked rooms share their wall columns, so the fill-in is the one at this
            // window's height.
            if (slice->window_part[other] == WINDOW_PART_INFILL &&
                slice->x[other] == x &&
                slice->y[other] == y &&
                slice->z_min[other] == gap_z)
            {
                infill = other;
            }

            has_neighbor = (
                has_neighbor ||
                (slice->window_part[other] == WINDOW_PART_SILL &&
                 slice->structure[other] == owner &&
                 (s32_max(slice->x[other] - x, x - slice->x[other]) +
                  s32_max(slice->y[other] - y, y - slice->y[other])) == 1)
            );
        }

        for (s32 other = 0; other < structure->row_count; ++other)
        {
            if (other != owner && structure->floor_number[other] == floor &&
                out_x >= structure->top_min_x[other] && out_x < structure->top_max_x[other] &&
                out_y >= structure->top_min_y[other] && out_y < structure->top_max_y[other])
            {
                cover = other;
            }
        }

        // A window of two cells side by side.
        TEST_CHECK(has_neighbor);

        // A window is filled in only by the project built against it, and an open window
        // looks out on nothing built.
        TEST_CHECK(
            (infill == TABLE_ROW_NONE)
            ? (cover == TABLE_ROW_NONE)
            : (slice->structure[infill] == cover));

        if (cover == TABLE_ROW_NONE || structure->is_complete[cover])
        {
            for (s32 z = gap_z; z < gap_z + CONSTRUCTION_WINDOW_HEIGHT; ++z)
            {
                TEST_CHECK(world_is_solid(world, x, y, z) == (infill != TABLE_ROW_NONE));
            }
        }

        ++*window_cells;
        *filled_cells += infill != TABLE_ROW_NONE;
    }
    TEST_TALLY_END();
}

// ----------------------------------------------------------------------------
// Function: test_construction_develop
// Purpose:  Lets a nation build as much as it will, and nobody else build at all, and
//           tests what comes of it:
//           the station comes first and is paid for in server blocks, rooms then go up
//           on the roof and on each other's roofs, every one of them reached by doors
//           and ladders, buildings keeping their distance from one another,
//           upper rooms by a ladder agents really climb, and a design saved along the
//           way leaves the blocks already set as they were.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_construction_develop(void)
{
    static World world;
    static Population population;
    static Action action;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));

    world_init(&world);
    test_init_population(&population);
    action_init(&action);

    const NationType nation = rule_get_judge_nation(&population);
    const IVec3 station = nation_get_plating_station_cell(nation);

    // Only the player's tribe builds here, so that every building found is its own, and
    // it is held to no limit, so that it raises a whole complex.
    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        population.nation_structure_limit[row] = row == (s32)nation ? STRUCTURE_CAPACITY : 0;
    }

    // The test is about what the tribe builds, not about the agents it loses below
    // fetching server blocks: no raider gets in the way.
    population.raiders_are_enabled = 0;

    const ActorTable *actor = &population.actor;

    TEST_CHECK(construction_nation_has_work(&population, nation));
    TEST_CHECK(!construction_block_is_built(&population, population.nation_insignia_block[nation]));

    s32 station_step = -1;

    TEST_TALLY_BEGIN();
    // Nothing is built before the station stands.
    for (s32 step = 0; step < TEST_CONSTRUCTION_STATION_STEPS && station_step < 0; ++step)
    {
        action_update(&action, &world, &population);

        if (world_get_block_type(&world, station.x, station.y, station.z) ==
            BLOCK_TYPE_PLATING_STATION)
        {
            station_step = step;
        }
        else
        {
            TEST_CHECK_S32(population.nation_plating[nation], 0);
            TEST_CHECK_S32(population.structure.row_count, 0);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(station_step >= 0);

    // From here the tribe has all the plating it wants, so that the game is about the
    // complex it raises rather than the work of paying for it, which is tested above.
    population.nation_plating[nation] = TEST_CONSTRUCTION_PLATING;

    int saw_upper_floor = false;
    int saw_high_floor = false;
    int slices_stay_whole = true;
    int builder_hands_free = true;
    int nobody_boxed_in = true;
    int plating_is_carried = true;
    int saw_builder = false;
    int saw_second_generation = false;
    s32 first_generation_cell = TABLE_ROW_NONE;
    const BlockType first_block = design_get_generation_block(DESIGN_TARGET_INSIGNIA, nation, 0);
    const BlockType second_block = design_get_generation_block(DESIGN_TARGET_INSIGNIA, nation, 1);

    for (s32 step = 0; step < TEST_CONSTRUCTION_GAME_STEPS; ++step)
    {
        action_update(&action, &world, &population);

        population.nation_plating[nation] = s32_max(population.nation_plating[nation],
                                                    TEST_CONSTRUCTION_PLATING / 2);

        // Agents are fed and rested by hand: this test is about what they build.
        if (step % STEPS_FROM_SECONDS(40) == 0)
        {
            for (s32 row = 0; row < population.need.row_count; ++row)
            {
                population.need.food[row] = 1.0f;
                population.need.water[row] = 1.0f;
                population.need.energy[row] = 1.0f;
            }
        }

        for (s32 row = 0; row < actor->row_count; ++row)
        {
            const int is_builder = (
                actor->actor_type[row] == ACTOR_TYPE_AGENT &&
                actor->nation_type[row] == nation
            );
            const s32 floor = world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row]));

            saw_upper_floor = saw_upper_floor || (is_builder && floor == ROOF_FLOOR_NUMBER + 1);
            saw_high_floor = (
                saw_high_floor ||
                (is_builder && floor >= ROOF_FLOOR_NUMBER + TEST_CONSTRUCTION_STOREYS_MIN - 1)
            );
        }

        // The first time an insignia is set, the player saves a new one.
        if (first_generation_cell == TABLE_ROW_NONE &&
            construction_block_is_built(&population, first_block))
        {
            for (s32 row = 0; row < population.structure_slice.row_count; ++row)
            {
                if (population.structure_slice.insignia_block[row] == first_block)
                {
                    first_generation_cell = row;
                }
            }

            population.nation_insignia_block[nation] = second_block;
        }

        saw_second_generation = (
            saw_second_generation ||
            construction_block_is_built(&population, second_block)
        );

        if (step % STEPS_FROM_SECONDS(1) == 0)
        {
            slices_stay_whole = (
                slices_stay_whole &&
                test_construction_slices_are_whole(&world, &population)
            );
        }

        // Nobody is ever shut in by what goes up around it.
        if (step % STEPS_FROM_SECONDS(1) == 0)
        {
            for (s32 row = 0; row < actor->row_count; ++row)
            {
                const s32 floor = world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row]));
                const s32 x = (s32)f32_floor(actor->position[AXIS_X][row]);
                const s32 y = (s32)f32_floor(actor->position[AXIS_Y][row]);
                int has_exit = (
                    actor->actor_type[row] != ACTOR_TYPE_AGENT ||
                    !actor->is_grounded[row] ||
                    actor->nation_type[row] != nation ||
                    world_is_ladder(&world, x, y, world_get_height(floor) + 1)
                );

                for (s32 direction = 0; direction < DIRECTION_UP && !has_exit; ++direction)
                {
                    has_exit = world_is_standable(&world,
                                                  x + DIRECTION_NORMAL[direction][AXIS_X],
                                                  y + DIRECTION_NORMAL[direction][AXIS_Y],
                                                  floor);
                }

                nobody_boxed_in = nobody_boxed_in && has_exit;
            }
        }

        // Whoever is building has its hands free and the plating in its inventory, at least
        // as much of it as the rest of the slice takes.
        for (s32 row = 0; row < population.tasks.row_count; ++row)
        {
            for (s32 index = 0; index < population.tasks.task_count[row]; ++index)
            {
                const s32 offset = row * TASK_CAPACITY + index;

                if (population.tasks.type[offset] == TASK_TYPE_BUILD_SLICE)
                {
                    const s32 builder = actor_table_find_row(actor, population.tasks.actor_id[row]);
                    const s32 inventory_row = inventory_table_find_row(
                        &population.inventory,
                        population.tasks.actor_id[row]);
                    const s32 entry = inventory_table_find_type(
                        &population.inventory,
                        inventory_row,
                        ITEM_TYPE_PLATING);

                    builder_hands_free = (
                        builder_hands_free &&
                        actor->held_block[builder] == BLOCK_TYPE_NONE
                    );

                    // A doorway takes no plating, so its builder need carry none.
                    plating_is_carried = (
                        plating_is_carried &&
                        (population.structure_slice.kind[population.tasks.x[offset]] ==
                             SLICE_KIND_OPENING ||
                         entry != TABLE_ROW_NONE) &&
                        (population.structure_slice.kind[population.tasks.x[offset]] ==
                             SLICE_KIND_OPENING ||
                         population.inventory.item[inventory_row * INVENTORY_CAPACITY + entry]
                                 .quantity >=
                             population.structure_slice.height[population.tasks.x[offset]] -
                                 population.tasks.counter[offset])
                    );
                    saw_builder = true;
                }
            }
        }
    }

    TEST_CHECK(construction_nation_has_work(&population, nation));
    TEST_CHECK(slices_stay_whole);
    TEST_CHECK(saw_builder);
    TEST_CHECK(builder_hands_free);
    TEST_CHECK(nobody_boxed_in);
    TEST_CHECK(plating_is_carried);

    // After all that, nobody has put anything in the temple.
    const IBounds2 temple = nation_get_temple_bounds(nation);

    TEST_TALLY_BEGIN();
    for (s32 y = temple.min.y; y < temple.max.y; ++y)
    {
        for (s32 x = temple.min.x; x < temple.max.x; ++x)
        {
            for (s32 z = ROOF_Z + 1; z < ROOF_Z + FLOOR_SIZE_Z; ++z)
            {
                const BlockType block = world_get_block_type(&world, x, y, z);

                TEST_CHECK(
                    block == BLOCK_TYPE_NONE ||
                    block == TERRITORY_TABLE[
                        nation == NATION_TYPE_EAGLE ? 0 :
                        nation == NATION_TYPE_WOLF ? 1 :
                        nation == NATION_TYPE_BEAR ? 2 : 3].symbol_block_type);
            }
        }
    }
    TEST_TALLY_END();

    static u8 seen[TEST_REACH_FLOORS][WORLD_SIZE_IN_CELLS][WORLD_SIZE_IN_CELLS];
    const StructureTable *structure = &population.structure;
    const StructureSliceTable *slice = &population.structure_slice;
    const IBounds2 yard = nation_get_yard_bounds(nation);
    s32 ground_rooms = 0;
    s32 upper_rooms = 0;
    s32 hallways = 0;
    s32 posts = 0;

    test_construction_reach(&world, seen);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < structure->row_count; ++row)
    {
        const int is_room = structure->kind[row] == STRUCTURE_KIND_ROOM;
        const IBounds2 bounds = ibounds2_make(structure->top_min_x[row],
                                              structure->top_min_y[row],
                                              structure->top_max_x[row],
                                              structure->top_max_y[row]);

        TEST_CHECK_S32(structure->nation_type[row], nation);
        TEST_CHECK(structure->slice_count[row] > 0);

        // Only the last project can still be under way.
        TEST_CHECK(structure->is_complete[row] || row == structure->row_count - 1);

        // Nothing is built on the temple or in the yard, nor on the roof across the path
        // down the middle of the nation's quarter, from the elevator's shaft to the edge.
        const IBounds2 path = nation_get_layout_bounds(nation,
                                                       0,
                                                       TOWER_SIZE / 2,
                                                       -ROOF_PATH_WIDTH / 2,
                                                       ROOF_PATH_WIDTH / 2);

        TEST_CHECK(!ibounds2_overlaps(bounds, temple));
        TEST_CHECK(!ibounds2_overlaps(bounds, yard));
        TEST_CHECK(structure->floor_number[row] != ROOF_FLOOR_NUMBER ||
                   !ibounds2_overlaps(bounds, path));

        // Different buildings keep their distance, at every height, like the crowns of
        // trees; projects of one building may touch.
        for (s32 other = 0; other < row; ++other)
        {
            const IBounds2 other_bounds = ibounds2_make(structure->top_min_x[other],
                                                        structure->top_min_y[other],
                                                        structure->top_max_x[other],
                                                        structure->top_max_y[other]);
            const IBounds2 crown = ibounds2_make(other_bounds.min.x - CONSTRUCTION_CROWN_GAP,
                                                 other_bounds.min.y - CONSTRUCTION_CROWN_GAP,
                                                 other_bounds.max.x + CONSTRUCTION_CROWN_GAP,
                                                 other_bounds.max.y + CONSTRUCTION_CROWN_GAP);

            TEST_CHECK(structure->cluster[other] == structure->cluster[row] ||
                       !ibounds2_overlaps(bounds, crown));

            // On one floor, no two projects overlap.
            TEST_CHECK(structure->floor_number[other] != structure->floor_number[row] ||
                       !ibounds2_overlaps(bounds, other_bounds));

            // Nothing is laid over a hallway, whose ceiling is lower than the floor above.
            TEST_CHECK(structure->kind[other] != STRUCTURE_KIND_HALLWAY ||
                       structure->floor_number[other] != structure->floor_number[row] - 1 ||
                       !ibounds2_overlaps(bounds, other_bounds));
        }

        if (!structure->is_complete[row])
        {
            continue;
        }

        TEST_CHECK(test_construction_structure_keeps_floors(&world, &population, row));

        // Every room and hallway can be walked into from the roof, by doors and ladders.
        TEST_CHECK(test_construction_inside_is_reached(&world, &population, row, seen));

        ground_rooms += is_room && structure->floor_number[row] == ROOF_FLOOR_NUMBER;
        upper_rooms += is_room && structure->floor_number[row] > ROOF_FLOOR_NUMBER;
        hallways += !is_room;

        int has_insignia = false;
        s32 ladders = 0;

        for (s32 slice_row = structure->first_slice[row];
             slice_row < structure->first_slice[row] + structure->slice_count[row];
             ++slice_row)
        {
            TEST_CHECK(slice->is_built[slice_row]);
            TEST_CHECK_S32(slice->structure[slice_row], row);

            if (slice->kind[slice_row] == SLICE_KIND_OPENING)
            {
                continue;
            }

            if (slice->kind[slice_row] == SLICE_KIND_LADDER)
            {
                ++ladders;

                TEST_CHECK(world_is_ladder(&world,
                                           slice->x[slice_row],
                                           slice->y[slice_row],
                                           slice->z_min[slice_row]));
                TEST_CHECK(world_is_ladder(&world,
                                           slice->x[slice_row],
                                           slice->y[slice_row],
                                           slice->z_min[slice_row] + slice->height[slice_row] - 1));
                TEST_CHECK(world_find_area(&world,
                                           slice->x[slice_row],
                                           slice->y[slice_row],
                                           slice->stand_floor[slice_row] + 1) != TABLE_ROW_NONE);

                // The ladder comes up through an open hole: nothing built later, such as
                // the floor of a room on top, closes it, and the floor it reaches can be
                // stood on from it.
                TEST_CHECK(!world_is_solid(&world,
                                           slice->x[slice_row],
                                           slice->y[slice_row],
                                           world_get_height(slice->stand_floor[slice_row] + 1)));
                TEST_CHECK(world_is_standable(&world,
                                              slice->x[slice_row],
                                              slice->y[slice_row],
                                              slice->stand_floor[slice_row] + 1));

                continue;
            }

            for (s32 cell = 0; cell < slice->height[slice_row]; ++cell)
            {
                const s32 z = slice->z_min[slice_row] + cell;
                const BlockType block = world_get_block_type(
                    &world,
                    slice->x[slice_row],
                    slice->y[slice_row],
                    z);

                if (test_construction_cell_is_opened(&population,
                                                     slice->x[slice_row],
                                                     slice->y[slice_row],
                                                     z))
                {
                    continue;
                }

                if (slice->is_post[slice_row])
                {
                    // Every cell of a corner is the generation of the tribe's corner post it
                    // was built with.
                    const BlockType first_post = design_get_generation_block(
                        DESIGN_TARGET_CORNER_POST,
                        nation,
                        0);

                    TEST_CHECK_S32(block, slice->insignia_block[slice_row]);
                    TEST_CHECK(block >= first_post &&
                               block < first_post + DESIGN_GENERATION_CAPACITY);
                    ++posts;
                }
                else if (slice->insignia_z[slice_row] == z)
                {
                    has_insignia = true;

                    TEST_CHECK_S32(block, slice->insignia_block[slice_row]);
                    TEST_CHECK(block == first_block || block == second_block);
                }
                else
                {
                    TEST_CHECK(block >= BLOCK_TYPE_METAL1 && block <= BLOCK_TYPE_METAL5);
                }
            }
        }

        // A hallway and the first room of a building always show the insignia; the other
        // rooms only sometimes do.
        int is_first = true;

        for (s32 other = 0; other < row; ++other)
        {
            is_first = is_first && structure->cluster[other] != structure->cluster[row];
        }

        TEST_CHECK(has_insignia || (is_room && !is_first));
        TEST_CHECK_S32(ladders, is_room ? 1 : 0);
    }
    TEST_TALLY_END();

    // A room built on another goes on up from the column the ladder below comes up in
    // whenever that column still stands a cell in from the same west or east wall.
    s32 continued_ladders = 0;

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < structure->row_count; ++row)
    {
        if (structure->kind[row] != STRUCTURE_KIND_ROOM ||
            !structure->is_complete[row] ||
            structure->floor_number[row] == ROOF_FLOOR_NUMBER)
        {
            continue;
        }

        for (s32 base = 0; base < row; ++base)
        {
            const s32 landing_x = structure->ladder_x[base];
            const s32 landing_y = structure->ladder_y[base];

            if (structure->kind[base] != STRUCTURE_KIND_ROOM ||
                structure->floor_number[base] != structure->floor_number[row] - 1 ||
                landing_x <= structure->top_min_x[row] ||
                landing_x >= structure->top_max_x[row] - 1 ||
                landing_y <= structure->top_min_y[row] ||
                landing_y >= structure->top_max_y[row] - 1)
            {
                continue;
            }

            const int base_is_west = landing_x == structure->top_min_x[base] + 1;
            const int can_continue = (
                base_is_west
                ? (landing_x == structure->top_min_x[row] + 1)
                : (landing_x == structure->top_max_x[row] - 2)
            );

            TEST_CHECK(!can_continue ||
                       (structure->ladder_x[row] == landing_x &&
                        structure->ladder_y[row] == landing_y));

            continued_ladders += can_continue;
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(continued_ladders > 0);

    // Rooms have windows in their outer walls.
    s32 window_cells = 0;
    s32 filled_cells = 0;

    test_construction_check_windows(&world, &population, &window_cells, &filled_cells);

    TEST_CHECK(window_cells > 0);
    TEST_CHECK_S32(window_cells % CONSTRUCTION_WINDOW_WIDTH, 0);

    // The first rooms are laid out on the roof, and buildings grow upward from them.
    TEST_CHECK(ground_rooms >= CONSTRUCTION_CORE_ROOMS);
    TEST_CHECK(upper_rooms >= TEST_CONSTRUCTION_UPPER_ROOMS_MIN);

    // Every finished room has its four corners of posts, a floor high.
    TEST_CHECK_S32(posts, (ground_rooms + upper_rooms) * 4 * FLOOR_HEIGHT);
    (void)hallways;

    // Saving a new design did not touch what was set before it, and later ones use it.
    TEST_CHECK(first_generation_cell != TABLE_ROW_NONE);
    TEST_CHECK_S32(world_get_block_type(&world,
                                        slice->x[first_generation_cell],
                                        slice->y[first_generation_cell],
                                        slice->insignia_z[first_generation_cell]),
                   first_block);
    TEST_CHECK(saw_second_generation);

    TEST_CHECK(saw_upper_floor);
    TEST_CHECK(saw_high_floor);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_construction_tribes
// Purpose:  Tests that every tribe left to itself, the player's included, builds
//           through the same process while it stays fed: each raises a station and
//           puts up the few small buildings of its limit, and no more.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_construction_tribes(void)
{
    static World world;
    static Population population;
    static Action action;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));

    world_init(&world);
    test_init_population(&population);
    action_init(&action);

    s32 built[NATION_TYPE_COUNT];

    memset(built, 0, sizeof(built));

    for (s32 step = 0; step < TEST_CONSTRUCTION_JUDGE_STEPS; ++step)
    {
        action_update(&action, &world, &population);

        for (s32 row = 0; row < population.actor.row_count; ++row)
        {
            if (population.actor.actor_type[row] == ACTOR_TYPE_AGENT)
            {
                built[population.actor.nation_type[row]] += (
                    population.actor.activity[row] == ACTIVITY_BUILD
                );
            }
        }
    }

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const IVec3 station = nation_get_plating_station_cell((NationType)nation);
        s32 structures = 0;
        s32 set_blocks = 0;
        s32 finished = 0;

        for (s32 row = 0; row < population.structure.row_count; ++row)
        {
            if (population.structure.nation_type[row] == (u8)nation)
            {
                ++structures;
                finished += population.structure.is_complete[row];

                TEST_CHECK(!population.structure.is_complete[row] ||
                           test_construction_structure_keeps_floors(&world, &population, row));

                for (s32 slice = population.structure.first_slice[row];
                     slice < population.structure.first_slice[row] +
                             population.structure.slice_count[row];
                     ++slice)
                {
                    set_blocks += population.structure_slice.is_built[slice];
                }
            }
        }

        TEST_CHECK(built[nation] > 0);
        TEST_CHECK_S32(world_get_block_type(&world, station.x, station.y, station.z),
                       BLOCK_TYPE_PLATING_STATION);
        TEST_CHECK(structures > 0);
        TEST_CHECK(structures <= FOCUS_TABLE[population.nation_focus[nation]].structure_limit);
        TEST_CHECK(set_blocks > 0);
        TEST_CHECK(finished > 0);
    }
    TEST_TALLY_END();

    // Every tribe's rooms have windows, filled in where they are built against.
    s32 window_cells = 0;
    s32 filled_cells = 0;

    test_construction_check_windows(&world, &population, &window_cells, &filled_cells);

    TEST_CHECK(window_cells > 0);

    // An agent that keeps failing to get somewhere has been walled in, or cannot reach a
    // door. A few failures come from blocks going up across a route in use.
    TEST_CHECK(population.path.failed_count < TEST_CONSTRUCTION_FAILED_ROUTES_MAX);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_construction_limit
// Purpose:  Tests when a nation has building left to do: never more projects than
//           its limit, and nothing while it waits to look again. Also tests what an
//           agent says of the work.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_construction_limit(void)
{
    static Population population;

    memset(&population, 0, sizeof(population));

    test_init_population(&population);

    const NationType nation = NATION_TYPE_WOLF;
    const s32 limit = FOCUS_TABLE[population.nation_focus[nation]].structure_limit;

    TEST_CHECK_S32(population.nation_structure_limit[nation], limit);
    TEST_CHECK(limit >= 2);
    TEST_CHECK(construction_nation_has_work(&population, nation));

    // A project under way is work, even while the nation waits to look again.
    const s32 row = structure_table_insert(&population.structure, nation, 0);

    population.nation_construction_wait[nation] = CONSTRUCTION_RETRY_STEPS;
    TEST_CHECK(construction_nation_has_work(&population, nation));

    // A nation that has found nowhere left to build, and has nothing under way, has
    // nothing to do until it looks again.
    population.structure.is_complete[row] = 1;
    TEST_CHECK(!construction_nation_has_work(&population, nation));

    population.nation_construction_wait[nation] = 0;
    TEST_CHECK(construction_nation_has_work(&population, nation));

    // At its limit it starts nothing more, until the limit is raised.
    for (s32 count = 1; count < limit; ++count)
    {
        population.structure.is_complete[structure_table_insert(
            &population.structure,
            nation,
            0)] = 1;
    }

    TEST_CHECK(!construction_nation_has_work(&population, nation));

    population.nation_structure_limit[nation] = limit + 1;
    TEST_CHECK(construction_nation_has_work(&population, nation));

    // Another nation's buildings are no concern of this one.
    TEST_CHECK(construction_nation_has_work(&population, NATION_TYPE_BEAR));

    // An agent speaks only of what it is doing itself.
    const s32 actor_id = population.tasks.actor_id[0];

    TEST_CHECK(construction_describe_work(&population, actor_id) == NULL);

    task_table_append(&population.tasks, 0, TASK_TYPE_BUILD_SLICE, 0, 0, ROOF_FLOOR_NUMBER, 0);

    TEST_CHECK(construction_describe_work(&population, actor_id) != NULL);
    TEST_CHECK(construction_describe_work(&population, population.tasks.actor_id[1]) == NULL);

    population_quit(&population);
}

// Documented in tests/test.h.
void
test_construction_run(void)
{
    test_construction_tables();
    test_construction_temples();
    test_construction_limit();
    test_construction_generations();
    test_construction_develop();
    test_construction_tribes();
}
