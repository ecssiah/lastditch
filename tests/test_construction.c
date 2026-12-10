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
#include "app/data/blueprint.h"
#include "app/judge.h"
#include "app/menu.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/world.h"
#include "test.h"

// ----------------------------------------------------------------------------
// Constants: test lengths
// Purpose:   How long the simulated games of this file run, in simulation steps.
// ----------------------------------------------------------------------------
// Longest a nation under Develop is given to raise its plating station: 5 minutes.
#define TEST_CONSTRUCTION_STATION_STEPS 9000
// Longest a nation under Develop is given to finish its buildings: 2 hours.
#define TEST_CONSTRUCTION_GAME_STEPS 216000
// How long each judge is given to finish a building of its own: 40 minutes. Most finish
// well inside that, but games vary. This catches a judge that never finishes.
#define TEST_CONSTRUCTION_JUDGE_STEPS 72000
// Most routes that may fail in that time, across every agent of the game.
#define TEST_CONSTRUCTION_FAILED_ROUTES_MAX 20

// ----------------------------------------------------------------------------
// Function: test_construction_structure_is_connected
// Purpose:  Tests that every room of a building can be walked to from outside: a flood
//           fill over the standable columns of its plot, from a corner of the plot
//           that no building touches, reaches every column under a ceiling.
// Params:   world      - the world to read
//           population - population database
//           structure  - row of the building
//           nation     - nation building it
//           plot       - plot it stands on
// Returns:  true when no column under its ceilings is cut off.
// Reads:    world.cell.block_type, population.structure_slice
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
test_construction_structure_is_connected(const World *world,
                                         const Population *population,
                                         const s32 structure,
                                         const NationType nation,
                                         const s32 plot)
{
    static u8 seen[CONSTRUCTION_PLOT_SIZE][CONSTRUCTION_PLOT_SIZE];
    static s32 queue[CONSTRUCTION_PLOT_SIZE * CONSTRUCTION_PLOT_SIZE];
    const IBounds2 bounds = nation_get_plot_bounds(nation, plot);
    s32 head = 0;
    s32 tail = 0;

    memset(seen, 0, sizeof(seen));

    seen[0][0] = 1;
    queue[tail++] = 0;

    while (head < tail)
    {
        const s32 here = queue[head++];
        const s32 x = here % CONSTRUCTION_PLOT_SIZE;
        const s32 y = here / CONSTRUCTION_PLOT_SIZE;

        for (s32 direction = 0; direction < DIRECTION_UP; ++direction)
        {
            const s32 next_x = x + DIRECTION_NORMAL[direction][AXIS_X];
            const s32 next_y = y + DIRECTION_NORMAL[direction][AXIS_Y];

            if (next_x >= 0 && next_y >= 0 && next_x < CONSTRUCTION_PLOT_SIZE && next_y < CONSTRUCTION_PLOT_SIZE && !seen[next_y][next_x] &&
                world_is_standable(world, bounds.min.x + next_x, bounds.min.y + next_y, ROOF_FLOOR_NUMBER))
            {
                seen[next_y][next_x] = 1;
                queue[tail++] = next_y * CONSTRUCTION_PLOT_SIZE + next_x;
            }
        }
    }

    const StructureSliceTable *slice = &population->structure_slice;
    const s32 first = population->structure.first_slice[structure];

    for (s32 row = first; row < first + population->structure.slice_count[structure]; ++row)
    {
        const s32 x = slice->x[row];
        const s32 y = slice->y[row];

        // A block of the floor above the roof has a room or a wall under it. Every column of
        // room there is must be reachable from the rest of the roof.
        if (slice->kind[row] == SLICE_KIND_FLOOR && slice->stand_floor[row] == ROOF_FLOOR_NUMBER + 1 &&
            world_is_standable(world, x, y, ROOF_FLOOR_NUMBER) && !seen[y - bounds.min.y][x - bounds.min.x])
        {
            return false;
        }
    }

    return true;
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
            if (slice->height[row] != 1 || slice->z_min[row] != floor_z || slice->z_min[row] % FLOOR_SIZE_Z != 0)
            {
                return false;
            }
        }
        else if (slice->kind[row] == SLICE_KIND_WALL)
        {
            if (top != floor_z + FLOOR_HEIGHT ||
                (slice->height[row] != FLOOR_HEIGHT && slice->height[row] != FLOOR_HEIGHT - CONSTRUCTION_DOOR_HEIGHT))
            {
                return false;
            }
        }
        else if (slice->height[row] != FLOOR_SIZE_Z + WALK_CLEARANCE_Z)
        {
            return false;
        }

        for (s32 z = slice->z_min[row]; slice->kind[row] != SLICE_KIND_LADDER && z <= top; ++z)
        {
            if (!world_is_solid(world, slice->x[row], slice->y[row], z))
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

        for (s32 cell = 0; slice->kind[row] != SLICE_KIND_LADDER && cell < slice->height[row]; ++cell)
        {
            solid += world_is_solid(world, slice->x[row], slice->y[row], slice->z_min[row] + cell);
        }

        if (slice->is_built[row])
        {
            if (slice->kind[row] != SLICE_KIND_LADDER && solid != slice->height[row])
            {
                return false;
            }

            // Every slice of the stages before it is done, and so is every part of those.
            for (s32 other = population->structure.first_slice[slice->structure[row]]; other < row; ++other)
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

                    is_worked_on = is_worked_on || (tasks->type[offset] == TASK_TYPE_BUILD_SLICE && tasks->x[offset] == row);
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
// Purpose:  Tests the fixed parts of construction: where plots and stations lie, the
//           rule's place in the menu and what a judge makes of it.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_construction_tables(void)
{
    const World *world = test_get_world();

    TEST_CHECK(strcmp(RULE_TABLE[RULE_DEVELOP].name, "Develop") == 0);
    TEST_CHECK(RULE_TABLE[RULE_DEVELOP].energy_per_step < 0.0f);

    int has_button = false;

    for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
    {
        has_button = has_button || (MENU_BUTTON_TABLE[button].page == MENU_PAGE_RULE && MENU_BUTTON_TABLE[button].action == MENU_ACTION_RULE_DEVELOP);
    }

    TEST_CHECK(has_button);

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const IVec3 station = nation_get_plating_station_cell((NationType)nation);
        const IBounds2 temple = nation_get_temple_bounds((NationType)nation);

        // The temple is holy ground: the station and the store stand out of it, on free floor.
        const IVec3 storage = nation_get_storage_cell((NationType)nation);

        TEST_CHECK(station.x < temple.min.x || station.x >= temple.max.x || station.y < temple.min.y || station.y >= temple.max.y);
        TEST_CHECK(storage.x < temple.min.x || storage.x >= temple.max.x || storage.y < temple.min.y || storage.y >= temple.max.y);
        TEST_CHECK(!world_is_solid(world, station.x, station.y, station.z));
        TEST_CHECK_S32(world_get_block_type(world, storage.x, storage.y, storage.z), BLOCK_TYPE_STORAGE);

        for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
        {
            s32 x;
            s32 y;

            scavenge_get_stash_spot((NationType)nation, spot, &x, &y);

            TEST_CHECK(x != station.x || y != station.y);
            TEST_CHECK(x != storage.x || y != storage.y);
            TEST_CHECK(x < temple.min.x || x >= temple.max.x || y < temple.min.y || y >= temple.max.y);

            // Piles stand beside the main path, not on it.
            const IBounds2 path = nation_get_layout_bounds((NationType)nation, 0, TOWER_SIZE / 2, -ROOF_CENTER_PATH_SIZE / 2, ROOF_CENTER_PATH_SIZE / 2);

            TEST_CHECK(x < path.min.x || x >= path.max.x || y < path.min.y || y >= path.max.y);
        }

        for (s32 plot = 0; plot < CONSTRUCTION_PLOT_COUNT; ++plot)
        {
            const IBounds2 bounds = nation_get_plot_bounds((NationType)nation, plot);
            const s32 area = world_find_area(world, bounds.min.x, bounds.min.y, ROOF_FLOOR_NUMBER);

            // A plot is one whole area of the roof, so routes inside it stay searched.
            TEST_CHECK(area != TABLE_ROW_NONE);

            const IBounds2 area_bounds = area_table_get_bounds(&world->area, area);

            TEST_CHECK_S32(area_bounds.min.x, bounds.min.x);
            TEST_CHECK_S32(area_bounds.min.y, bounds.min.y);
            TEST_CHECK_S32(area_bounds.max.x, bounds.max.x);
            TEST_CHECK_S32(area_bounds.max.y, bounds.max.y);

            // A plot at the tower's edge has the rim along one side: the clear strip keeps
            // a building and its way around well inside that.
            for (s32 y = bounds.min.y + 1; y < bounds.max.y - 1; ++y)
            {
                for (s32 x = bounds.min.x + 1; x < bounds.max.x - 1; ++x)
                {
                    TEST_CHECK(world_is_standable(world, x, y, ROOF_FLOOR_NUMBER));
                }
            }

            // No two nations ever build on the same ground.
            for (s32 other = nation + 1; other < NATION_TYPE_COUNT; ++other)
            {
                for (s32 other_plot = 0; other_plot < CONSTRUCTION_PLOT_COUNT; ++other_plot)
                {
                    const IBounds2 other_bounds = nation_get_plot_bounds((NationType)other, other_plot);

                    TEST_CHECK(bounds.max.x <= other_bounds.min.x || other_bounds.max.x <= bounds.min.x ||
                               bounds.max.y <= other_bounds.min.y || other_bounds.max.y <= bounds.min.y);
                }
            }
        }
    }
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

    // Every floor of the tower still holds server blocks somewhere.
    for (s32 floor_number = 0; floor_number < TOWER_FLOOR_COUNT; ++floor_number)
    {
        const s32 level = world_get_content_level(world_get_height(floor_number));

        TEST_CHECK(level >= 1 && level <= CONTENT_LEVEL_COUNT);
    }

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
                TEST_CHECK(world_is_standable(world, storey.min.x - 1, storey.min.y + 1, ROOF_FLOOR_NUMBER + level));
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
                TEST_CHECK(x > storey.min.x && x < storey.max.x - 1 && y > storey.min.y && y < storey.max.y - 1);
                TEST_CHECK(x > next.min.x && x < next.max.x - 1 && y > next.min.y && y < next.max.y - 1);
                TEST_CHECK(!world_is_solid(world, x, y, ceiling_z));
                TEST_CHECK(world_is_ladder(world, x, y, world_get_height(ROOF_FLOOR_NUMBER + level) + 1));
                TEST_CHECK(world_is_standable(world, x, y, ROOF_FLOOR_NUMBER + level));
                TEST_CHECK(world_is_standable(world, x, y, ROOF_FLOOR_NUMBER + level + 1));

                // It stands clear of the pillars, and of the ladders of the other storey.
                for (s32 z = ceiling_z - FLOOR_HEIGHT; z < ceiling_z; ++z)
                {
                    TEST_CHECK(!world_is_solid(world, x, y, z));
                }

                for (s32 other = 0; other < TEMPLE_LADDERS_PER_FLOOR && level + 2 < TEMPLE_FLOOR_COUNT; ++other)
                {
                    s32 other_x;
                    s32 other_y;
                    u8 other_direction;

                    nation_get_temple_ladder((NationType)nation, level + 1, other, &other_x, &other_y, &other_direction);

                    TEST_CHECK(x != other_x || y != other_y);
                }
            }
        }
    }

    // An agent can really walk up: from the roof to the patio of the top storey.
    static World own_world;
    static Population population;
    static Action action;

    memset(&own_world, 0, sizeof(own_world));
    memset(&population, 0, sizeof(population));

    world_init(&own_world);
    population_init(&population);
    action_init(&action);

    memset(population.nation_judge_is_ai, 0, sizeof(population.nation_judge_is_ai));

    const NationType nation = rule_get_judge_nation(&population);
    const IBounds2 top = nation_get_temple_floor_bounds(nation, TEMPLE_FLOOR_COUNT - 1);
    const s32 goal_x = top.min.x - 1;
    const s32 goal_y = top.min.y + 1;
    const s32 goal_floor = ROOF_FLOOR_NUMBER + TEMPLE_FLOOR_COUNT - 1;
    s32 actor_row = TABLE_ROW_NONE;

    for (s32 row = 0; row < population.tasks.row_count && actor_row == TABLE_ROW_NONE; ++row)
    {
        const s32 candidate = actor_table_find_row(&population.actor, population.tasks.actor_id[row]);

        if (population.actor.nation_type[candidate] == nation)
        {
            actor_row = candidate;
            population.tasks.task_count[row] = 0;
            task_table_append(&population.tasks, row, TASK_TYPE_WALK, goal_x, goal_y, goal_floor, 0);
        }
    }

    int reached = false;

    for (s32 step = 0; step < 3000 && !reached; ++step)
    {
        action_update(&action, &own_world, &population);

        reached = world_get_floor((s32)f32_floor(population.actor.position[AXIS_Z][actor_row])) == goal_floor &&
            (s32)f32_floor(population.actor.position[AXIS_X][actor_row]) == goal_x &&
            (s32)f32_floor(population.actor.position[AXIS_Y][actor_row]) == goal_y;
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
    TEST_CHECK_S32(culture_get_insignia_block(&culture, nation), BLOCK_TYPE_INSIGNIA_LION_G01);

    const PatternDesign *first = &culture.pattern_generation[slot][nation][0];

    TEST_CHECK(memcmp(first, culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, nation), sizeof(*first)) == 0);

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
    TEST_CHECK_S32(culture_get_insignia_block(&culture, nation), BLOCK_TYPE_INSIGNIA_LION_G02);
    TEST_CHECK(first->pixel[0] == 0x40);
    TEST_CHECK(culture.pattern_generation[slot][nation][1].pixel[0] == 0x80);
    TEST_CHECK(memcmp(culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, nation), &design, sizeof(design)) == 0);

    // Other tribes' designs have nothing to do with it.
    TEST_CHECK_S32(culture.generation[DESIGN_TARGET_INSIGNIA][NATION_TYPE_BEAR], 0);

    // Each generation shows on a block of its own, with the insignia on its four sides.
    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        for (s32 generation = 0; generation < DESIGN_GENERATION_CAPACITY; ++generation)
        {
            const BlockType block = design_get_insignia_generation_block((NationType)row, generation);
            const FaceType face = design_get_insignia_generation_face((NationType)row, generation);

            TEST_CHECK_S32(BLOCK_FACE_TYPE[block][DIRECTION_EAST], face);
            TEST_CHECK_S32(BLOCK_FACE_TYPE[block][DIRECTION_SOUTH], face);
            TEST_CHECK_S32(BLOCK_FACE_TYPE[block][DIRECTION_UP], BLOCK_FACE_TYPE[culture_get_insignia_block_type((NationType)row)][DIRECTION_UP]);
        }
    }

    // A nation out of generations stays on its last, and a voxel design has none.
    while (culture_begin_generation(&culture, DESIGN_TARGET_INSIGNIA, nation))
    {
    }

    TEST_CHECK_S32(culture.generation[DESIGN_TARGET_INSIGNIA][nation], DESIGN_GENERATION_CAPACITY - 1);
    TEST_CHECK(!culture_begin_generation(&culture, DESIGN_TARGET_JUDGE_CROWN, nation));
}

// ----------------------------------------------------------------------------
// Function: test_construction_develop
// Purpose:  Plays a nation under Develop and nothing else, and tests what comes of it:
//           the station comes first and is paid for in server blocks, buildings then
//           go up on the plots, every room joined to the others and to the outside,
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
    population_init(&population);
    action_init(&action);

    const NationType nation = rule_get_judge_nation(&population);
    const IVec3 station = nation_get_plating_station_cell(nation);

    // Only the player's tribe builds here, so that every building found is its own.
    memset(population.nation_judge_is_ai, 0, sizeof(population.nation_judge_is_ai));

    const ActorTable *actor = &population.actor;

    TEST_CHECK(construction_nation_has_work(&population, nation));
    TEST_CHECK(!construction_block_is_built(&population, population.nation_insignia_block[nation]));

    rule_set_judge_rule(&world, &population, RULE_DEVELOP);

    s32 station_step = -1;

    // Nothing is built before the station stands.
    for (s32 step = 0; step < TEST_CONSTRUCTION_STATION_STEPS && station_step < 0; ++step)
    {
        action_update(&action, &world, &population);

        if (world_get_block_type(&world, station.x, station.y, station.z) == BLOCK_TYPE_PLATING_STATION)
        {
            station_step = step;
        }
        else
        {
            TEST_CHECK_S32(population.nation_plating[nation], 0);
            TEST_CHECK_S32(population.structure.row_count, 0);
        }
    }

    TEST_CHECK(station_step >= 0);

    int saw_upper_floor = false;
    int slices_stay_whole = true;
    int builder_hands_free = true;
    int nobody_boxed_in = true;
    int plating_is_carried = true;
    int saw_builder = false;
    int saw_second_generation = false;
    s32 first_generation_cell = TABLE_ROW_NONE;
    const BlockType first_block = design_get_insignia_generation_block(nation, 0);
    const BlockType second_block = design_get_insignia_generation_block(nation, 1);

    for (s32 step = 0; step < TEST_CONSTRUCTION_GAME_STEPS && construction_nation_has_work(&population, nation); ++step)
    {
        action_update(&action, &world, &population);

        // Agents are fed and rested by hand: this test is about what they build.
        if (step % 600 == 0)
        {
            for (s32 row = 0; row < population.need.row_count; ++row)
            {
                population.need.food[row] = 1.0f;
                population.need.water[row] = 1.0f;
                population.need.energy[row] = 1.0f;
            }
        }

        for (s32 row = 0; row < actor->row_count && !saw_upper_floor; ++row)
        {
            saw_upper_floor = actor->actor_type[row] == ACTOR_TYPE_AGENT && actor->nation_type[row] == nation &&
                world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row])) == ROOF_FLOOR_NUMBER + 1;
        }

        // The first time an insignia is set, the player saves a new one.
        if (first_generation_cell == TABLE_ROW_NONE && construction_block_is_built(&population, first_block))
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

        saw_second_generation = saw_second_generation || construction_block_is_built(&population, second_block);

        if (step % 15 == 0)
        {
            slices_stay_whole = slices_stay_whole && test_construction_slices_are_whole(&world, &population);
        }

        // Nobody is ever shut in by what goes up around it.
        if (step % 15 == 0)
        {
            for (s32 row = 0; row < actor->row_count; ++row)
            {
                const s32 floor = world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row]));
                const s32 x = (s32)f32_floor(actor->position[AXIS_X][row]);
                const s32 y = (s32)f32_floor(actor->position[AXIS_Y][row]);
                int has_exit = actor->actor_type[row] != ACTOR_TYPE_AGENT || !actor->is_grounded[row] || actor->nation_type[row] != nation ||
                    world_is_ladder(&world, x, y, world_get_height(floor) + 1);

                for (s32 direction = 0; direction < DIRECTION_UP && !has_exit; ++direction)
                {
                    has_exit = world_is_standable(&world, x + DIRECTION_NORMAL[direction][AXIS_X], y + DIRECTION_NORMAL[direction][AXIS_Y], floor);
                }

                nobody_boxed_in = nobody_boxed_in && has_exit;
            }
        }

        // Whoever is building has its hands free and the plating in its inventory, as much
        // of it as the rest of the slice takes.
        for (s32 row = 0; row < population.tasks.row_count; ++row)
        {
            for (s32 index = 0; index < population.tasks.task_count[row]; ++index)
            {
                const s32 offset = row * TASK_CAPACITY + index;

                if (population.tasks.type[offset] == TASK_TYPE_BUILD_SLICE)
                {
                    const s32 builder = actor_table_find_row(actor, population.tasks.actor_id[row]);
                    const s32 inventory_row = inventory_table_find_row(&population.inventory, population.tasks.actor_id[row]);
                    const s32 entry = inventory_table_find_type(&population.inventory, inventory_row, ITEM_TYPE_PLATING);

                    builder_hands_free = builder_hands_free && actor->held_block[builder] == BLOCK_TYPE_NONE;
                    plating_is_carried = plating_is_carried && entry != TABLE_ROW_NONE &&
                        population.inventory.item[inventory_row * INVENTORY_CAPACITY + entry].quantity ==
                            population.structure_slice.height[population.tasks.x[offset]] - population.tasks.counter[offset];
                    saw_builder = true;
                }
            }
        }
    }

    TEST_CHECK(!construction_nation_has_work(&population, nation));
    TEST_CHECK(slices_stay_whole);
    TEST_CHECK(saw_builder);
    TEST_CHECK(builder_hands_free);
    TEST_CHECK(nobody_boxed_in);
    TEST_CHECK(plating_is_carried);

    // After all that, nobody has put anything in the temple.
    const IBounds2 temple = nation_get_temple_bounds(nation);

    for (s32 y = temple.min.y; y < temple.max.y; ++y)
    {
        for (s32 x = temple.min.x; x < temple.max.x; ++x)
        {
            for (s32 z = ROOF_Z + 1; z < ROOF_Z + FLOOR_SIZE_Z; ++z)
            {
                const BlockType block = world_get_block_type(&world, x, y, z);

                TEST_CHECK(block == BLOCK_TYPE_NONE || block == TERRITORY_TABLE[nation == NATION_TYPE_EAGLE ? 0 : nation == NATION_TYPE_WOLF ? 1 : nation == NATION_TYPE_BEAR ? 2 : 3].symbol_block_type);
            }
        }
    }

    const StructureTable *structure = &population.structure;
    const StructureSliceTable *slice = &population.structure_slice;
    s32 upper_rooms = 0;

    TEST_CHECK_S32(structure->row_count, CONSTRUCTION_PLOT_COUNT);

    for (s32 row = 0; row < structure->row_count; ++row)
    {
        TEST_CHECK_S32(structure->nation_type[row], nation);
        TEST_CHECK(structure->is_complete[row]);
        TEST_CHECK(structure->slice_count[row] > 0);
        TEST_CHECK(test_construction_structure_is_connected(&world, &population, row, nation, row));
        TEST_CHECK(test_construction_structure_keeps_floors(&world, &population, row));

        int has_insignia = false;
        s32 ladders = 0;

        for (s32 slice_row = structure->first_slice[row]; slice_row < structure->first_slice[row] + structure->slice_count[row]; ++slice_row)
        {
            TEST_CHECK(slice->is_built[slice_row]);
            TEST_CHECK_S32(slice->structure[slice_row], row);

            if (slice->kind[slice_row] == SLICE_KIND_LADDER)
            {
                ++ladders;

                TEST_CHECK(world_is_ladder(&world, slice->x[slice_row], slice->y[slice_row], slice->z_min[slice_row]));
                TEST_CHECK(world_is_ladder(&world, slice->x[slice_row], slice->y[slice_row], slice->z_min[slice_row] + slice->height[slice_row] - 1));
                TEST_CHECK(world_find_area(&world, slice->x[slice_row], slice->y[slice_row], slice->stand_floor[slice_row] + 1) != TABLE_ROW_NONE);

                continue;
            }

            for (s32 cell = 0; cell < slice->height[slice_row]; ++cell)
            {
                const s32 z = slice->z_min[slice_row] + cell;
                const BlockType block = world_get_block_type(&world, slice->x[slice_row], slice->y[slice_row], z);

                if (slice->insignia_z[slice_row] == z)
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

            // Nothing is built in the clear strip around a building.
            const IBounds2 bounds = nation_get_plot_bounds(nation, row);

            TEST_CHECK(slice->x[slice_row] >= bounds.min.x + CONSTRUCTION_PLOT_MARGIN && slice->x[slice_row] < bounds.max.x - CONSTRUCTION_PLOT_MARGIN);
            TEST_CHECK(slice->y[slice_row] >= bounds.min.y + CONSTRUCTION_PLOT_MARGIN && slice->y[slice_row] < bounds.max.y - CONSTRUCTION_PLOT_MARGIN);
        }

        TEST_CHECK(has_insignia);
        TEST_CHECK_S32(ladders, structure->has_upper_room[row] ? 2 : 1);

        upper_rooms += structure->has_upper_room[row];
    }

    // Saving a new design did not touch what was set before it, and later ones use it.
    TEST_CHECK(first_generation_cell != TABLE_ROW_NONE);
    TEST_CHECK_S32(world_get_block_type(&world, slice->x[first_generation_cell], slice->y[first_generation_cell], slice->insignia_z[first_generation_cell]), first_block);
    TEST_CHECK(saw_second_generation);

    TEST_CHECK(saw_upper_floor);
    (void)upper_rooms;


    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_construction_judges
// Purpose:  Tests that the judges who rule for themselves build through the same
//           process, while their tribes stay fed: left alone, each raises a station
//           and sets blocks into a building of its own.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_construction_judges(void)
{
    static World world;
    static Population population;
    static Action action;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));

    world_init(&world);
    population_init(&population);
    action_init(&action);

    const NationType player = rule_get_judge_nation(&population);
    s32 developed[NATION_TYPE_COUNT];

    memset(developed, 0, sizeof(developed));

    for (s32 step = 0; step < TEST_CONSTRUCTION_JUDGE_STEPS; ++step)
    {
        action_update(&action, &world, &population);

        for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
        {
            developed[nation] += population.nation_rule[nation] == RULE_DEVELOP;
        }
    }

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

                TEST_CHECK(!population.structure.is_complete[row] || test_construction_structure_keeps_floors(&world, &population, row));

                for (s32 slice = population.structure.first_slice[row]; slice < population.structure.first_slice[row] + population.structure.slice_count[row]; ++slice)
                {
                    set_blocks += population.structure_slice.is_built[slice];
                }
            }
        }

        if (nation == player)
        {
            // Nobody rules for the player, who has given no rule.
            TEST_CHECK_S32(developed[nation], 0);
            TEST_CHECK_S32(structures, 0);
        }
        else
        {
            TEST_CHECK(developed[nation] > 0);
            TEST_CHECK_S32(world_get_block_type(&world, station.x, station.y, station.z), BLOCK_TYPE_PLATING_STATION);
            TEST_CHECK(structures > 0);
            TEST_CHECK(set_blocks > 0);
            TEST_CHECK(finished > 0);
        }
    }

    // An agent that keeps failing to get somewhere has been walled in, or cannot reach a
    // door. A few failures come from blocks going up across a route in use.
    TEST_CHECK(population.path.failed_count < TEST_CONSTRUCTION_FAILED_ROUTES_MAX);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_construction_judge_choice
// Purpose:  Tests when a judge chooses to build, and that it never puts building
//           ahead of feeding its tribe. Also tests what an agent says of the work.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_construction_judge_choice(void)
{
    static Population population;

    memset(&population, 0, sizeof(population));

    population_init(&population);

    const NationType nation = NATION_TYPE_WOLF;
    const f32 share = JUDGE_TEMPERAMENT_TABLE[nation].develop_share;

    JudgeNationView view = judge_view_nation(&population, nation);

    population.nation_rule[nation] = RULE_SCAVENGE;

    // Stores seen to: build, whatever share of the game building has had already.
    population.nation_rations[nation] = 1000;
    population.nation_water[nation] = 1000;
    population.judge_total_steps[nation] = 0;
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_DEVELOP);

    // Stores short, with no building owed: scavenge for the trader.
    population.nation_rations[nation] = 0;
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_SCAVENGE);

    // Building is owed less than a shift's worth: not worth the walk yet.
    population.judge_total_steps[nation] = (s32)((f32)(JUDGE_DEVELOP_SHIFT_STEPS - 150) / share);
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_SCAVENGE);

    // A whole shift owed: build.
    population.judge_total_steps[nation] = (s32)((f32)(JUDGE_DEVELOP_SHIFT_STEPS + 150) / share);
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_DEVELOP);

    // A shift under way runs until it has made up what was owed, and then stops.
    population.nation_rule[nation] = RULE_DEVELOP;
    population.judge_develop_steps[nation] = 150;
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_DEVELOP);

    population.judge_develop_steps[nation] = population.judge_total_steps[nation];
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_SCAVENGE);

    population.nation_rule[nation] = RULE_SCAVENGE;
    population.judge_develop_steps[nation] = 0;

    // Every plot built on and every building finished: nothing is left to do.
    for (s32 plot = 0; plot < CONSTRUCTION_PLOT_COUNT; ++plot)
    {
        const s32 row = structure_table_insert(&population.structure, nation, 0);

        TEST_CHECK(construction_nation_has_work(&population, nation));

        population.structure.is_complete[row] = 1;
    }

    TEST_CHECK(!construction_nation_has_work(&population, nation));
    TEST_CHECK_S32(judge_choose_rule(&population, nation, &view), RULE_SCAVENGE);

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
    test_construction_judge_choice();
    test_construction_generations();
    test_construction_develop();
    test_construction_judges();
}
