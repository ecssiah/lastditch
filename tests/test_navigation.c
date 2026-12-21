// ============================================================================
// File:    tests/test_navigation.c
// Layer:   test
// Purpose: Checks of the navigation system: the vertical links of the elevator,
//          the corridor search and agents walking real routes under the real
//          schedule and physics.
// ============================================================================

#include "test.h"

#include <string.h>

#include "app/action.h"
#include "app/debug.h"
#include "app/held_block.h"
#include "app/item.h"
#include "app/navigation.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/survival.h"
#include "app/task.h"
#include "app/trade.h"

// ----------------------------------------------------------------------------
// Constants: scale of the navigation checks
// Purpose:   Size and pace of the populations the checks run. Agents walk
//            faster than the game's default so that a long route fits a short
//            test; the speed clamp near waypoints keeps doorways safe.
// ----------------------------------------------------------------------------
// Agents of the large population, the game's maximum.
#define TEST_NAVIGATION_SOAK_COUNT 500
// More areas than the generated world has, for the tests that keep a value per area.
#define TEST_NAVIGATION_AREA_MAX 4096
// Vertices of route lines a test's debug state has room for.
#define TEST_NAVIGATION_LINE_CAPACITY 65536
// Walking speed of test agents, in cells per second.
#define TEST_NAVIGATION_SPEED 8.0f
// Simulation steps in which every route must finish.
#define TEST_NAVIGATION_STEP_LIMIT 12000
// Agents of the determinism check.
#define TEST_NAVIGATION_REPEAT_COUNT 40
// Simulation steps of the determinism check.
#define TEST_NAVIGATION_REPEAT_STEPS STEPS_FROM_MILLISECONDS(13333)
// Components the scavenging check's nation owes, more than its agents could bring in
// while the check runs.
#define TEST_NAVIGATION_DEBT 1000000

// ----------------------------------------------------------------------------
// Function: test_navigation_give_lines
// Purpose:  Gives a debug state of a test, with no lines of the areas, room for
//           the lines of the routes, from the test program's scratch arena.
// Params:   debug - debug state to give room to
// Returns:  nothing
// Reads:    nothing
// Writes:   debug.line; the scratch arena
// ----------------------------------------------------------------------------
static void
test_navigation_give_lines(Debug *debug)
{
    debug->line.row_count = 0;
    debug->line.row_capacity = TEST_NAVIGATION_LINE_CAPACITY;
    debug->line.vertex = (DebugVertex *)column_reserve(
        test_get_arena(),
        sizeof(DebugVertex),
        TEST_NAVIGATION_LINE_CAPACITY);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_add_agent
// Purpose:  Inserts an agent standing in the middle of a cell, with a path
//           row, into a population.
// Params:   population   - population to extend
//           x            - cell along X
//           y            - cell along Y
//           floor_number - floor of the cell
// Returns:  The key of the new actor.
// Reads:    arguments only
// Writes:   population.actor, population.path
// ----------------------------------------------------------------------------
static s32
test_navigation_add_agent(Population *population,
                          const s32 x,
                          const s32 y,
                          const s32 floor_number)
{
    ActorRecord record;

    memset(&record, 0, sizeof(record));

    record.actor_id = sequence_next(&population->actor.id_sequence);
    record.actor_type = ACTOR_TYPE_AGENT;
    record.move_speed = TEST_NAVIGATION_SPEED;
    record.turn_speed = ACTOR_DEFAULT_TURN_SPEED;
    record.collision_enabled = true;
    record.collider_radius = vec3_make(WALK_RADIUS, WALK_RADIUS, 0.90f);
    record.is_grounded = true;
    record.position = vec3_make(
        (f32)x + 0.5f,
        (f32)y + 0.5f,
        (f32)(world_get_height(floor_number) + 1) + 0.90f
    );

    actor_table_insert(&population->actor, &record);
    path_table_insert(&population->path, record.actor_id);

    return record.actor_id;
}

// ----------------------------------------------------------------------------
// Function: test_navigation_pick_cell
// Purpose:  Draws a random walkable cell of a random area of a random floor.
// Params:   world        - the generated world
//           random       - random stream to draw from
//           x            - receives the cell along X
//           y            - receives the cell along Y
//           floor_number - receives the floor
// Returns:  nothing
// Reads:    world.area, world.area_floor_index, world.cell.block_type
// Writes:   random, x, y, floor_number
// ----------------------------------------------------------------------------
static void
test_navigation_pick_cell(const World *world,
                          Random *random,
                          s32 *x,
                          s32 *y,
                          s32 *floor_number)
{
    for (;;)
    {
        *floor_number = random_uniform_s32(random, 0, ROOF_FLOOR_NUMBER);
        s32 area_count;
        const s32 *area_rows = area_floor_index_get_rows(
            &world->area_floor_index,
            &world->area,
            *floor_number,
            &area_count);
        IBounds2 bounds = area_table_get_bounds(
            &world->area,
            area_rows[random_uniform_s32(random, 0, area_count - 1)]);

        *x = random_uniform_s32(random, bounds.min.x, bounds.max.x - 1);
        *y = random_uniform_s32(random, bounds.min.y, bounds.max.y - 1);

        if (world_is_standable(world, *x, *y, *floor_number))
        {
            return;
        }
    }
}

// ----------------------------------------------------------------------------
// Function: test_navigation_find_root
// Purpose:  Finds the representative of an area in a disjoint set forest.
// Params:   parent - parent of each area row
//           row    - area row
// Returns:  The row representing the area's connected component.
// Reads:    parent
// Writes:   parent, by path halving
// ----------------------------------------------------------------------------
static s32
test_navigation_find_root(s32 *parent,
                          s32 row)
{
    while (parent[row] != row)
    {
        parent[row] = parent[parent[row]];
        row = parent[row];
    }

    return row;
}

// ----------------------------------------------------------------------------
// Function: test_navigation_count_components
// Purpose:  Counts the separate parts of the area graph with some links left out.
// Params:   world      - the world to read
//           parent     - scratch storage with a row per area
//           removed    - row of a link to leave out, or TABLE_ROW_NONE
//           transition - lower floor of the vertical links to leave out, or
//                        TABLE_ROW_NONE
// Returns:  The number of parts.
// Reads:    world.area, world.link
// Writes:   parent
// ----------------------------------------------------------------------------
static s32
test_navigation_count_components(const World *world,
                                 s32 *parent,
                                 const s32 removed,
                                 const s32 transition)
{
    const AreaTable *area = &world->area;
    const LinkTable *link = &world->link;
    s32 component_count = 0;

    for (s32 row = 0; row < area->row_count; ++row)
    {
        parent[row] = row;
    }

    for (s32 row = 0; row < link->row_count; ++row)
    {
        const s32 area_1_row = area_table_find_row(area, link->area_1_id[row]);
        const s32 area_2_row = area_table_find_row(area, link->area_2_id[row]);
        const int is_cut = (
            (link->link_type[row] == LINK_TYPE_VERTICAL) &&
            (area->floor_number[area_1_row] == transition)
        );

        if (row != removed && !is_cut)
        {
            const s32 first = test_navigation_find_root(parent, area_1_row);
            const s32 second = test_navigation_find_root(parent, area_2_row);

            parent[first] = second;
        }
    }

    for (s32 row = 0; row < area->row_count; ++row)
    {
        component_count += parent[row] == row;
    }

    return component_count;
}

// ----------------------------------------------------------------------------
// Function: test_navigation_access_points
// Purpose:  Checks the four ways down the elevator: a route from any rim stays on
//           that side's ladder all the way, an agent heads for the access point
//           nearest to it, and the access points are quarter turns of each other.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world.link, ELEVATOR_ACCESS_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_access_points(const World *world)
{
    static Population population;

    TEST_TALLY_BEGIN();
    for (s32 access = 0; access < ELEVATOR_ACCESS_COUNT; ++access)
    {
        const ElevatorAccessRecord *record = &ELEVATOR_ACCESS_TABLE[access];
        const ElevatorAccessRecord *next =
            &ELEVATOR_ACCESS_TABLE[(access + 1) % ELEVATOR_ACCESS_COUNT];
        const IVec2 rim = world_get_elevator_rim(access);
        s32 vertical_count = 0;

        // A quarter turn about the center of the world, whose corner is at
        // WORLD_CENTER_S32: (x, y) from there becomes (-y, x), in cell centers.
        TEST_CHECK_S32(
            2 * next->x + 1 - 2 * WORLD_CENTER_S32,
            -(2 * record->y + 1 - 2 * WORLD_CENTER_S32));
        TEST_CHECK_S32(
            2 * next->y + 1 - 2 * WORLD_CENTER_S32,
            2 * record->x + 1 - 2 * WORLD_CENTER_S32);

        TEST_CHECK_S32(
            world_find_nearest_elevator_access((f32)rim.x + 0.5f, (f32)rim.y + 0.5f),
            access);

        population_quit(&population);
        memset(&population, 0, sizeof(population));
        population_init_tables(&population);
        random_seed(&population.random, POPULATION_SEED);

        const s32 actor_id = test_navigation_add_agent(
            &population,
            rim.x,
            rim.y,
            ROOF_FLOOR_NUMBER);

        navigation_request(&population, actor_id, rim.x, rim.y, 0);
        navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);

        TEST_CHECK_S32(population.path.status[0], PATH_STATUS_READY);

        for (s32 index = 0; index < population.path.corridor_count[0]; ++index)
        {
            const s32 link_row = link_table_find_row(
                &world->link,
                population.path.corridor_link_id[index]);

            if (world->link.link_type[link_row] == LINK_TYPE_VERTICAL)
            {
                ++vertical_count;
                TEST_CHECK_S32(world->link.position[AXIS_X][link_row], record->x);
                TEST_CHECK_S32(world->link.position[AXIS_Y][link_row], record->y);
            }
        }

        TEST_CHECK_S32(vertical_count, ROOF_FLOOR_NUMBER);

        // An agent on the roof beside this access point plans to go down by it.
        task_table_insert(&population.tasks, actor_id);

        scavenge_plan(NULL, &population, 0, 0);

        TEST_CHECK_S32(population.tasks.type[0], TASK_TYPE_WALK);
        TEST_CHECK_S32(population.tasks.x[0], rim.x);
        TEST_CHECK_S32(population.tasks.y[0], rim.y);
        TEST_CHECK(population.tasks.floor_number[0] < ROOF_FLOOR_NUMBER);

        population_quit(&population);
    }
    TEST_TALLY_END();
}

// ----------------------------------------------------------------------------
// Function: test_navigation_vertical_links
// Purpose:  Checks the elevator: a ladder and a walkable cell on every
//           level, and one vertical link between each pair of adjacent floors,
//           the single access between them, so that removing any one splits
//           the graph in two.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world.area, world.link, world.cell.block_type
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_vertical_links(const World *world)
{
    // A set for every area, the world having fewer than TEST_NAVIGATION_AREA_MAX.
    static s32 parent[TEST_NAVIGATION_AREA_MAX];
    const AreaTable *area = &world->area;
    const LinkTable *link = &world->link;
    s32 vertical_count = 0;

    TEST_CHECK(area->row_count < TEST_NAVIGATION_AREA_MAX);

    if (area->row_count >= TEST_NAVIGATION_AREA_MAX)
    {
        return;
    }

    s32 floor_number;
    TEST_TALLY_BEGIN();
    for (floor_number = 0; floor_number <= ROOF_FLOOR_NUMBER; ++floor_number)
    {
        // The ladder is no block: the column is open through every floor above the
        // base, whose solid floor is what stops a climb at the bottom.
        TEST_CHECK(
            world_is_solid(
                world,
                ELEVATOR_LINK_X,
                ELEVATOR_LINK_Y,
                world_get_height(floor_number)) == (floor_number == 0));
        TEST_CHECK(
            world_is_ladder(
                world,
                ELEVATOR_LINK_X,
                ELEVATOR_LINK_Y,
                world_get_height(floor_number) + 1));
        TEST_CHECK(world_is_standable(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, floor_number));
        TEST_CHECK(world_is_standable(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y - 1, floor_number));
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < link->row_count; ++row)
    {
        if (link->link_type[row] == LINK_TYPE_VERTICAL)
        {
            ++vertical_count;
        }
        else
        {
            TEST_CHECK_S32(
                area->floor_number[area_table_find_row(area, link->area_1_id[row])],
                area->floor_number[area_table_find_row(area, link->area_2_id[row])]
            );
        }
    }
    TEST_TALLY_END();

    const s32 temple_ladder_count = (
        NATION_TYPE_COUNT *
        (TEMPLE_FLOOR_COUNT - 1) *
        TEMPLE_LADDERS_PER_FLOOR
    );

    TEST_CHECK_S32(vertical_count, ROOF_FLOOR_NUMBER * ELEVATOR_ACCESS_COUNT + temple_ladder_count);

    // One ladder per access point along the whole stretch of its links, reaching
    // above the roof, and a walkable column and rim on every floor.
    TEST_CHECK_S32(world->ladder.row_count, ELEVATOR_ACCESS_COUNT + temple_ladder_count);

    TEST_TALLY_BEGIN();
    for (s32 access = 0; access < ELEVATOR_ACCESS_COUNT; ++access)
    {
        const ElevatorAccessRecord *record = &ELEVATOR_ACCESS_TABLE[access];
        const IVec2 rim = world_get_elevator_rim(access);

        TEST_CHECK_S32(world->ladder.x[access], record->x);
        TEST_CHECK_S32(world->ladder.y[access], record->y);
        TEST_CHECK_S32(world->ladder.direction[access], record->direction);
        TEST_CHECK_S32(world->ladder.z_min[access], world_get_height(0) + 1);
        TEST_CHECK_S32(world->ladder.z_max[access], ROOF_Z + 1 + WALK_CLEARANCE_Z);

        for (s32 level = 0; level <= ROOF_FLOOR_NUMBER; ++level)
        {
            TEST_CHECK(world_is_standable(world, record->x, record->y, level));
            TEST_CHECK(world_is_standable(world, rim.x, rim.y, level));
            TEST_CHECK(!world_is_ladder(world, rim.x, rim.y, world_get_height(level) + 1));

            // The column is open through every floor above the base, and the rim
            // has a floor.
            TEST_CHECK(
                world_is_solid(
                    world,
                    record->x,
                    record->y,
                    world_get_height(level)) == (level == 0));
            TEST_CHECK(world_is_solid(world, rim.x, rim.y, world_get_height(level)));
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(!world_is_ladder(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, world_get_height(0)));
    TEST_CHECK(
        !world_is_ladder(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, ROOF_Z + 1 + WALK_CLEARANCE_Z));
    TEST_CHECK(!world_is_ladder(world, ELEVATOR_LINK_X + 1, ELEVATOR_LINK_Y, ROOF_Z));

    TEST_TALLY_BEGIN();
    for (floor_number = world_get_height(0) + 1;
         floor_number < ROOF_Z + 1 + WALK_CLEARANCE_Z;
         ++floor_number)
    {
        TEST_CHECK(world_is_ladder(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, floor_number));
        TEST_CHECK(!world_is_solid(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, floor_number));
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    // The tower is one graph. Losing any one link leaves it whole, since other access
    // points remain; only losing every link of a floor transition splits it.
    for (s32 removed = -1; removed < link->row_count; ++removed)
    {
        if (removed < 0 || link->link_type[removed] == LINK_TYPE_VERTICAL)
        {
            TEST_CHECK_S32(
                test_navigation_count_components(world, parent, removed, TABLE_ROW_NONE),
                1);
        }
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 transition = 0; transition < ROOF_FLOOR_NUMBER; ++transition)
    {
        TEST_CHECK_S32(
            test_navigation_count_components(world, parent, TABLE_ROW_NONE, transition),
            2);
    }
    TEST_TALLY_END();
}

// ----------------------------------------------------------------------------
// Function: test_navigation_search
// Purpose:  Checks search results: a route between floors passes every vertical
//           link on the way and nothing else between floors, a route inside a
//           floor uses none, and a goal nobody can stand on is reported
//           as unreachable.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_search(const World *world)
{
    static Population population;
    const s32 rim_y = ELEVATOR_LINK_Y - 1;
    const s32 far_x = TOWER_BORDER + 3;
    const s32 far_y = WORLD_CENTER_S32;
    s32 vertical_count = 0;
    s32 previous_floor = 0;

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    random_seed(&population.random, POPULATION_SEED);

    s32 actor_id = test_navigation_add_agent(&population, far_x, far_y, 0);

    // Floor 0 to the roof.
    navigation_request(&population, actor_id, ELEVATOR_LINK_X, rim_y, ROOF_FLOOR_NUMBER);
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);

    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_READY);
    TEST_CHECK(population.path.corridor_count[0] > ROOF_FLOOR_NUMBER);

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < population.path.corridor_count[0]; ++index)
    {
        const s32 link_row = link_table_find_row(
            &world->link,
            population.path.corridor_link_id[index]);
        const s32 area_row = area_table_find_row(
            &world->area,
            population.path.corridor_area_id[index]);
        const s32 floor_number = world->area.floor_number[area_row];

        if (world->link.link_type[link_row] == LINK_TYPE_VERTICAL)
        {
            ++vertical_count;
            TEST_CHECK_S32(floor_number, previous_floor + 1);
        }
        else
        {
            TEST_CHECK_S32(floor_number, previous_floor);
        }

        previous_floor = floor_number;
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(vertical_count, ROOF_FLOOR_NUMBER);

    // Across floor 0.
    navigation_request(&population, actor_id, TOWER_BORDER + TOWER_SIZE - 4, far_y, 0);
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);

    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_READY);

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < population.path.corridor_count[0]; ++index)
    {
        const s32 link_row = link_table_find_row(
            &world->link,
            population.path.corridor_link_id[index]);

        TEST_CHECK_S32(world->link.link_type[link_row], LINK_TYPE_WALK);
    }
    TEST_TALLY_END();

    // The open shaft, a wall gap's line and the void beyond the tower.
    navigation_request(&population, actor_id, WORLD_CENTER_S32, WORLD_CENTER_S32, 3);
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);
    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_UNREACHABLE);

    navigation_request(&population, actor_id, TOWER_BORDER, WORLD_CENTER_S32, 3);
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);
    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_UNREACHABLE);

    navigation_request(&population, actor_id, TOWER_BORDER - 2, WORLD_CENTER_S32, 3);
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);
    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_UNREACHABLE);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_waypoints
// Purpose:  Checks consolidation. Open floor collapses into one straight line
//           however many areas it crosses, and the overlay draws exactly that
//           line. Every doorway stays a pair of waypoints, every floor change
//           stays a climb, and open borders are not waypoints unless needed.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_waypoints(const World *world)
{
    static Population population;
    static Debug debug;
    const PathTable *path = &population.path;
    const s32 lane_x = TOWER_BORDER + 54;
    s32 door_count = 0;
    s32 climb_count = 0;

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    memset(&debug, 0, sizeof(debug));
    test_navigation_give_lines(&debug);

    // Routes are drawn only in debug mode with their option on.
    debug.is_visible = true;
    debug.option[DEBUG_OPTION_ROUTES] = true;
    random_seed(&population.random, POPULATION_SEED);

    // A long open line across the roof, through several areas.
    s32 actor_id = test_navigation_add_agent(
        &population,
        lane_x,
        TOWER_BORDER + 44,
        ROOF_FLOOR_NUMBER);

    navigation_request(&population, actor_id, lane_x, TOWER_BORDER + 184, ROOF_FLOOR_NUMBER);
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);

    TEST_CHECK_S32(path->status[0], PATH_STATUS_READY);
    TEST_CHECK(path->corridor_count[0] >= 3);
    TEST_CHECK_S32(path->waypoint_count[0], 1);
    TEST_CHECK_F32(path->waypoint[0][0], (f32)lane_x + 0.5f, 0.0f);
    TEST_CHECK_F32(path->waypoint[1][0], (f32)(TOWER_BORDER + 184) + 0.5f, 0.0f);

    // One line per waypoint and the twelve of the goal's box: nothing else.
    debug_update(&debug, test_get_world(), &population);
    TEST_CHECK_S32(debug.line.row_count, 2 * (1 + 12));

    // From the far side of floor 0 to the far side of the roof.
    population_quit(&population);
    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    random_seed(&population.random, POPULATION_SEED);

    actor_id = test_navigation_add_agent(&population, TOWER_BORDER + 8, TOWER_BORDER + 8 + 40, 0);

    navigation_request(
        &population,
        actor_id,
        TOWER_BORDER + TOWER_SIZE - 10,
        WORLD_CENTER_S32 + 10,
        ROOF_FLOOR_NUMBER);
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);

    TEST_CHECK_S32(path->status[0], PATH_STATUS_READY);

    for (s32 index = 0; index < path->corridor_count[0]; ++index)
    {
        const s32 link_row = link_table_find_row(&world->link, path->corridor_link_id[index]);
        const s32 area_1 = area_table_find_row(&world->area, world->link.area_1_id[link_row]);
        const s32 area_2 = area_table_find_row(&world->area, world->link.area_2_id[link_row]);

        door_count += (
            (world->link.link_type[link_row] == LINK_TYPE_WALK) &&
            (
                (world->area.area_type[area_1] == AREA_TYPE_ROOM) ||
                (world->area.area_type[area_2] == AREA_TYPE_ROOM)
            )
        );
    }

    for (s32 index = 0; index < path->waypoint_count[0]; ++index)
    {
        climb_count += path->waypoint_kind[index] == WAYPOINT_KIND_CLIMB;
    }

    TEST_CHECK_S32(climb_count, ROOF_FLOOR_NUMBER);
    TEST_CHECK(path->waypoint_count[0] >= climb_count + 2 * door_count);
    TEST_CHECK(path->waypoint_count[0] <= PATH_WAYPOINT_CAPACITY);

    debug_quit(&debug);
    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_climb
// Purpose:  Runs one agent from the roof to floor 0 under the full schedule.
//           Each cell climbed must take as long as a cell walked, physics must
//           leave the agent alone while it is moved, and it must land on the
//           goal. Then a new goal given in mid-climb must replace the route
//           when the agent lands.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world, WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_climb(World *world)
{
    static Population population;
    static Action action;
    const ActorTable *actor = &population.actor;
    const s32 rim_y = ELEVATOR_LINK_Y - 1;
    s32 kinematic_steps = 0;
    int was_kinematic = false;
    f32 previous_z = 0.0f;

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    random_seed(&population.random, POPULATION_SEED);
    action_init(&action);

    s32 actor_id = test_navigation_add_agent(
        &population,
        ELEVATOR_LINK_X,
        rim_y,
        ROOF_FLOOR_NUMBER);

    navigation_request(&population, actor_id, ELEVATOR_LINK_X, rim_y, 0);

    TEST_TALLY_BEGIN();
    for (s32 step = 0;
         step < STEPS_FROM_SECONDS(135) && population.path.status[0] != PATH_STATUS_IDLE;
         ++step)
    {
        action_update(&action, world, &population);

        kinematic_steps += actor->is_kinematic[0];

        if (actor->is_kinematic[0])
        {
            TEST_CHECK_F32(actor->position[AXIS_X][0], (f32)ELEVATOR_LINK_X + 0.5f, 0.0f);
            TEST_CHECK_F32(actor->position[AXIS_Y][0], (f32)ELEVATOR_LINK_Y + 0.5f, 0.0f);

            // Never faster than it walks, and only rounding to whole steps slower: a
            // floor's height in the fewest whole steps that walking pace allows.
            if (was_kinematic)
            {
                const f32 climbed = previous_z - actor->position[AXIS_Z][0];
                const f32 step_count = f32_ceil(
                    (f32)FLOOR_SIZE_Z / (TEST_NAVIGATION_SPEED * FIXED_FRAME_TIME_32));

                TEST_CHECK(climbed <= TEST_NAVIGATION_SPEED * FIXED_FRAME_TIME_32 + 1e-3f);
                TEST_CHECK_F32(climbed, (f32)FLOOR_SIZE_Z / step_count, 1e-3f);
            }
        }

        was_kinematic = actor->is_kinematic[0];
        previous_z = actor->position[AXIS_Z][0];
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_IDLE);
    TEST_CHECK_S32(
        kinematic_steps,
        (
            ROOF_FLOOR_NUMBER *
            (s32)f32_ceil((f32)FLOOR_SIZE_Z / (TEST_NAVIGATION_SPEED * FIXED_FRAME_TIME_32))
        ));
    TEST_CHECK_S32(world_get_floor((s32)f32_floor(actor->position[AXIS_Z][0])), 0);
    TEST_CHECK_F32(actor->position[AXIS_X][0], (f32)ELEVATOR_LINK_X + 0.5f, 0.06f);
    TEST_CHECK_F32(actor->position[AXIS_Y][0], (f32)rim_y + 0.5f, 0.06f);

    // Interrupt the way back up during the first floor change.
    navigation_request(&population, actor_id, ELEVATOR_LINK_X, rim_y, ROOF_FLOOR_NUMBER);

    for (s32 step = 0; step < STEPS_FROM_SECONDS(135) && !actor->is_kinematic[0]; ++step)
    {
        action_update(&action, world, &population);
    }

    TEST_CHECK(actor->is_kinematic[0]);

    navigation_request(&population, actor_id, ELEVATOR_LINK_X, rim_y, 2);

    for (s32 step = 0;
         step < STEPS_FROM_SECONDS(135) && population.path.status[0] != PATH_STATUS_IDLE;
         ++step)
    {
        action_update(&action, world, &population);
    }

    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_IDLE);
    TEST_CHECK_S32(world_get_floor((s32)f32_floor(actor->position[AXIS_Z][0])), 2);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_soak
// Purpose:  Sends the game's maximum population from random cells to random
//           cells on random floors under the full schedule and real physics.
//           Every route must finish, and no agent may ever stand anywhere but
//           on walkable ground at a floor's level while walking.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world, WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_soak(World *world)
{
    static Population population;
    static Action action;
    const ActorTable *actor = &population.actor;
    const PathTable *path = &population.path;
    s32 busy_count = TEST_NAVIGATION_SOAK_COUNT;
    s32 off_ground_count = 0;
    s32 unreachable_count = 0;
    s32 pending_after_first = 0;

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    Random random;
    random_seed(&population.random, POPULATION_SEED);
    random_seed(&random, WORK_SEED);
    action_init(&action);

    for (s32 agent = 0; agent < TEST_NAVIGATION_SOAK_COUNT; ++agent)
    {
        s32 x;
        s32 y;
        s32 floor_number;
        test_navigation_pick_cell(world, &random, &x, &y, &floor_number);
        s32 actor_id = test_navigation_add_agent(&population, x, y, floor_number);

        test_navigation_pick_cell(world, &random, &x, &y, &floor_number);
        navigation_request(&population, actor_id, x, y, floor_number);
    }

    // The burst is spread over several steps rather than served at once.
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);

    for (s32 row = 0; row < path->row_count; ++row)
    {
        pending_after_first += path->status[row] == PATH_STATUS_PENDING;
    }

    TEST_CHECK(pending_after_first > 0);
    TEST_CHECK(pending_after_first < TEST_NAVIGATION_SOAK_COUNT);

    for (s32 step = 0; step < TEST_NAVIGATION_STEP_LIMIT && busy_count > 0; ++step)
    {
        action_update(&action, world, &population);

        busy_count = 0;

        for (s32 row = 0; row < path->row_count; ++row)
        {
            busy_count += (
                (path->status[row] == PATH_STATUS_PENDING) ||
                (path->status[row] == PATH_STATUS_READY)
            );
            unreachable_count += path->status[row] == PATH_STATUS_UNREACHABLE;

            if (!actor->is_kinematic[row])
            {
                const s32 x = (s32)f32_floor(actor->position[AXIS_X][row]);
                const s32 y = (s32)f32_floor(actor->position[AXIS_Y][row]);
                const s32 floor_number = world_get_floor(
                    (s32)f32_floor(actor->position[AXIS_Z][row]));

                off_ground_count += !world_is_standable(world, x, y, floor_number);
            }
        }
    }

    TEST_CHECK_S32(busy_count, 0);
    TEST_CHECK_S32(unreachable_count, 0);
    TEST_CHECK_S32(off_ground_count, 0);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < path->row_count; ++row)
    {
        TEST_CHECK_S32(
            world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row])),
            path->goal_floor[row]);
        TEST_CHECK_F32(actor->position[AXIS_X][row], (f32)path->goal_x[row] + 0.5f, 0.06f);
        TEST_CHECK_F32(actor->position[AXIS_Y][row], (f32)path->goal_y[row] + 0.5f, 0.06f);
    }
    TEST_TALLY_END();

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_run_scenario
// Purpose:  Runs a fixed small scenario and hashes the outcome.
// Params:   world - the generated world
// Returns:  A hash of every agent's position and route state.
// Reads:    world, WORK_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
static u64
test_navigation_run_scenario(World *world)
{
    static Population population;
    static Action action;
    u64 hash = test_hash_begin();

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    Random random;
    random_seed(&population.random, POPULATION_SEED);
    random_seed(&random, WORK_SEED);
    action_init(&action);

    for (s32 agent = 0; agent < TEST_NAVIGATION_REPEAT_COUNT; ++agent)
    {
        s32 x;
        s32 y;
        s32 floor_number;
        test_navigation_pick_cell(world, &random, &x, &y, &floor_number);
        s32 actor_id = test_navigation_add_agent(&population, x, y, floor_number);

        test_navigation_pick_cell(world, &random, &x, &y, &floor_number);
        navigation_request(&population, actor_id, x, y, floor_number);
    }

    for (s32 step = 0; step < TEST_NAVIGATION_REPEAT_STEPS; ++step)
    {
        action_update(&action, world, &population);
    }

    hash = test_hash_bytes(
        hash,
        population.actor.position[AXIS_X],
        sizeof(f32) * TEST_NAVIGATION_REPEAT_COUNT);
    hash = test_hash_bytes(
        hash,
        population.actor.position[AXIS_Y],
        sizeof(f32) * TEST_NAVIGATION_REPEAT_COUNT);
    hash = test_hash_bytes(
        hash,
        population.actor.position[AXIS_Z],
        sizeof(f32) * TEST_NAVIGATION_REPEAT_COUNT);
    hash = test_hash_bytes(
        hash,
        population.path.waypoint_index,
        sizeof(s32) * TEST_NAVIGATION_REPEAT_COUNT);

    population_quit(&population);

    return hash;
}

// ----------------------------------------------------------------------------
// Function: test_navigation_wander
// Purpose:  Checks the default behavior under the game's real population: agents
//           ask for routes on their own, every goal lies near their nation's
//           home on its floor, none ever leaves that floor, and they keep
//           finishing routes and taking new ones without a failure.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world, WORK_TABLE, NATION_DIRECTION
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_wander(World *world)
{
    static Population population;
    static Action action;
    static Debug debug;
    PathTable *path = &population.path;
    ActorTable *actor = &population.actor;
    s32 far_goal_count = 0;
    s32 wrong_floor_count = 0;
    s32 walking_seen = 0;

    memset(&population, 0, sizeof(population));
    memset(&debug, 0, sizeof(debug));
    test_navigation_give_lines(&debug);

    // Routes are drawn only in debug mode with their option on.
    debug.is_visible = true;
    debug.option[DEBUG_OPTION_ROUTES] = true;
    test_init_population(&population);
    // Only the tribes wander here: there are no raiders below.
    population.raiders_are_enabled = 0;
    // These checks follow one nation; every tribe stays at home unless a check says
    // otherwise.
    test_keep_tribes_home(&population);
    action_init(&action);

    TEST_CHECK_S32(path->row_count, population.tasks.row_count);

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        actor->move_speed[row] = TEST_NAVIGATION_SPEED;
    }

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < STEPS_FROM_SECONDS(200); ++step)
    {
        action_update(&action, world, &population);

        for (s32 row = 0; row < path->row_count; ++row)
        {
            const s32 actor_row = actor_table_find_row(actor, path->actor_id[row]);
            const IVec3 home = nation_get_home(actor->nation_type[actor_row]);

            wrong_floor_count += (
                world_get_floor((s32)f32_floor(actor->position[AXIS_Z][actor_row])) !=
                world_get_floor(home.z)
            );

            if (path->status[row] == PATH_STATUS_READY)
            {
                ++walking_seen;

                // A thirsty agent leaves the wander for the storage block.
                const s32 task_row = task_table_find_row(&population.tasks, path->actor_id[row]);

                if (population.tasks.type[task_row * TASK_CAPACITY + 1] == TASK_TYPE_CONSUME)
                {
                    continue;
                }

                far_goal_count += (
                    (path->goal_floor[row] != world_get_floor(home.z)) ||
                    (path->goal_x[row] < home.x - NATION_WANDER_RADIUS) ||
                    (path->goal_x[row] > home.x + NATION_WANDER_RADIUS) ||
                    (path->goal_y[row] < home.y - NATION_WANDER_RADIUS) ||
                    (path->goal_y[row] > home.y + NATION_WANDER_RADIUS)
                );
            }
        }

        if (step == STEPS_FROM_SECONDS(13))
        {
            debug_update(&debug, test_get_world(), &population);
            TEST_CHECK(debug.line.row_count > 0);
            TEST_CHECK_S32(debug.line.row_count % 2, 0);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(walking_seen > 0);
    TEST_CHECK_S32(far_goal_count, 0);
    TEST_CHECK_S32(wrong_floor_count, 0);
    TEST_CHECK(path->finished_count > path->row_count);
    TEST_CHECK_S32(path->failed_count, 0);

    s32 finished_seen = path->finished_count;

    for (s32 step = 0; step < STEPS_FROM_MILLISECONDS(66667); ++step)
    {
        action_update(&action, world, &population);
    }

    TEST_CHECK(path->finished_count > finished_seen);
    TEST_CHECK_S32(path->failed_count, 0);

    debug_quit(&debug);
    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_count_servers
// Purpose:  Counts gatherable blocks in a box of cells.
// Params:   world - world to read
//           min_x - lower corner along X
//           min_y - lower corner along Y
//           min_z - lower corner along Z
//           max_x - exclusive upper corner along X
//           max_y - exclusive upper corner along Y
//           max_z - exclusive upper corner along Z
// Returns:  The number of blocks with a gathering cost.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
test_navigation_count_servers(const World *world,
                              const s32 min_x,
                              const s32 min_y,
                              const s32 min_z,
                              const s32 max_x,
                              const s32 max_y,
                              const s32 max_z)
{
    s32 count = 0;

    for (s32 z = min_z; z < max_z; ++z)
    {
        for (s32 y = min_y; y < max_y; ++y)
        {
            for (s32 x = min_x; x < max_x; ++x)
            {
                count += block_get_gather_cost(world_get_block_type(world, x, y, z)) > 0;
            }
        }
    }

    return count;
}

// ----------------------------------------------------------------------------
// Function: test_navigation_held_block
// Purpose:  Checks holding a block on a small world: an actor holds one at most,
//           moves that fail change nothing, a block cannot go where it does not
//           fit, and it is drawn in front of the actor whichever way it faces.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_held_block(void)
{
    static World world;
    const f32 reach = 0.40f + CELL_SIZE / 2.0f + HELD_BLOCK_GAP;

    world_quit(&world);
    memset(&world, 0, sizeof(world));
    MemoryArena *arena = test_get_arena();
    ActorTable actor;
    actor_table_init(&actor, arena, 64);
    // A grid never built: every actor is one added since, and is looked at.
    ActorGridIndex grid;
    actor_grid_init(&grid, arena, 64);
    ActorRecord record;
    memset(&record, 0, sizeof(record));

    world_init_tables(&world);

    record.actor_id = 0;
    record.collider_radius = vec3_make(0.40f, 0.40f, 0.90f);
    record.position = vec3_make(10.5f, 10.5f, 10.5f);
    actor_table_insert(&actor, &record);

    world_set_block(&world, 12, 10, 10, BLOCK_TYPE_SERVER1);
    world_set_block(&world, 14, 10, 10, BLOCK_TYPE_SERVER2);

    // A new actor holds nothing, and nothing cannot be placed.
    TEST_CHECK_S32(actor.held_block[0], BLOCK_TYPE_NONE);
    TEST_CHECK(!held_block_place(&world, &actor, &grid, 0, 20, 20, 20));
    TEST_CHECK_S32(world_get_block_type(&world, 20, 20, 20), BLOCK_TYPE_NONE);

    // An empty cell cannot be picked up.
    TEST_CHECK(!held_block_pick_up(&world, &actor, 0, 20, 20, 20));
    TEST_CHECK_S32(actor.held_block[0], BLOCK_TYPE_NONE);

    // Picking up moves the block out of the world and marks its sector.
    TEST_CHECK(held_block_pick_up(&world, &actor, 0, 12, 10, 10));
    TEST_CHECK_S32(actor.held_block[0], BLOCK_TYPE_SERVER1);
    TEST_CHECK_S32(world_get_block_type(&world, 12, 10, 10), BLOCK_TYPE_NONE);
    TEST_CHECK(world.sector_dirty[world_cell_coordinate_to_sector_index(12, 10)]);

    // One block is all it can ever hold: the second stays where it is.
    TEST_CHECK(!held_block_pick_up(&world, &actor, 0, 14, 10, 10));
    TEST_CHECK_S32(actor.held_block[0], BLOCK_TYPE_SERVER1);
    TEST_CHECK_S32(world_get_block_type(&world, 14, 10, 10), BLOCK_TYPE_SERVER2);

    // It cannot go into a filled cell, outside the world or onto an actor.
    TEST_CHECK(!held_block_place(&world, &actor, &grid, 0, 14, 10, 10));
    TEST_CHECK(!held_block_place(&world, &actor, &grid, 0, -1, 10, 10));
    TEST_CHECK(!held_block_place(&world, &actor, &grid, 0, 10, 10, 10));
    TEST_CHECK(held_block_cell_is_occupied(&actor, &grid, 10, 10, 10));
    TEST_CHECK(!held_block_cell_is_occupied(&actor, &grid, 12, 10, 10));
    TEST_CHECK_S32(actor.held_block[0], BLOCK_TYPE_SERVER1);
    TEST_CHECK_S32(world_get_block_type(&world, 14, 10, 10), BLOCK_TYPE_SERVER2);

    // It is drawn in front of the actor, along the way it faces.
    actor.movement_yaw[0] = 0.0f;
    Vec3 center = held_block_get_center(&actor, 0);
    TEST_CHECK_F32(center.x, 10.5f + reach, 1e-4f);
    TEST_CHECK_F32(center.y, 10.5f, 1e-4f);
    TEST_CHECK_F32(center.z, 10.5f + HELD_BLOCK_HEIGHT, 1e-4f);

    actor.movement_yaw[0] = 90.0f;
    center = held_block_get_center(&actor, 0);
    TEST_CHECK_F32(center.x, 10.5f, 1e-4f);
    TEST_CHECK_F32(center.y, 10.5f + reach, 1e-4f);

    // Placing empties its hands, and the block is back in the world.
    TEST_CHECK(held_block_place(&world, &actor, &grid, 0, 12, 12, 10));
    TEST_CHECK_S32(actor.held_block[0], BLOCK_TYPE_NONE);
    TEST_CHECK_S32(world_get_block_type(&world, 12, 12, 10), BLOCK_TYPE_SERVER1);

    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_find_stash_task
// Purpose:  Finds the stash task on an agent's list.
// Params:   tasks - task table to read
//           row   - row of the agent
// Returns:  The position of the task in the task columns, or TABLE_ROW_NONE.
// Reads:    tasks
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
test_navigation_find_stash_task(const TaskTable *tasks,
                                const s32 row)
{
    for (s32 index = 0; index < tasks->task_count[row]; ++index)
    {
        if (tasks->type[row * TASK_CAPACITY + index] == TASK_TYPE_STASH_BLOCK)
        {
            return row * TASK_CAPACITY + index;
        }
    }

    return TABLE_ROW_NONE;
}

// ----------------------------------------------------------------------------
// Function: test_navigation_stash_choice
// Purpose:  Checks where agents place blocks, on a world of its own. An agent
//           heads for the temple entrance holding a block. It joins a pile of the
//           same block it can see, walks there in one go and places the block
//           without choosing again; it skips a pile of another block and a full
//           one, starting a new pile in the backmost free spot instead. All four
//           nations do the same, turned to face their directions.
// Params:   none
// Returns:  nothing
// Reads:    WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_stash_choice(void)
{
    static World world;
    static Population population;
    static Action action;
    ActorTable *actor = &population.actor;
    TaskTable *tasks = &population.tasks;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));

    world_init(&world);
    // These checks watch agents fill an empty yard.
    test_clear_yard_stock(&world);
    test_init_population(&population);
    // These checks follow one nation; every tribe stays at home unless a check says
    // otherwise.
    test_keep_tribes_home(&population);
    action_init(&action);

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        actor->move_speed[row] = TEST_NAVIGATION_SPEED;
    }

    // Settle everyone on the ground first.
    for (s32 step = 0; step < STEPS_FROM_SECONDS(2); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        const NationType nation = (NationType)row;
        s32 agent_row = TABLE_ROW_NONE;

        for (s32 other = 0; other < tasks->row_count && agent_row == TABLE_ROW_NONE; ++other)
        {
            if (actor->nation_type[actor_table_find_row(actor, tasks->actor_id[other])] == nation)
            {
                agent_row = other;
            }
        }

        s32 agent_actor_row = actor_table_find_row(actor, tasks->actor_id[agent_row]);

        s32 spot_0_x;
        s32 spot_0_y;
        TEST_CHECK(scavenge_get_stash_spot(nation, 0, &spot_0_x, &spot_0_y));
        s32 spot_1_x;
        s32 spot_1_y;
        TEST_CHECK(scavenge_get_stash_spot(nation, 1, &spot_1_x, &spot_1_y));
        s32 spot_2_x;
        s32 spot_2_y;
        TEST_CHECK(scavenge_get_stash_spot(nation, 2, &spot_2_x, &spot_2_y));

        // A full pile on the first spot and a pile of another block on the
        // second; a block of a third kind starts a pile on the third spot.
        for (s32 level = 0; level < STASH_HEIGHT_MAX; ++level)
        {
            world_edit_block(&world, spot_0_x, spot_0_y, ROOF_Z + 1 + level, BLOCK_TYPE_SERVER1);
        }

        world_edit_block(&world, spot_1_x, spot_1_y, ROOF_Z + 1, BLOCK_TYPE_SERVER2);

        actor->held_block[agent_actor_row] = BLOCK_TYPE_SERVER3;
        tasks->task_count[agent_row] = 0;

        s32 task;
        // Holding a block, the agent's next plan is to put it away first.
        for (s32 step = 0; step < STEPS_FROM_MILLISECONDS(66667); ++step)
        {
            action_update(&action, &world, &population);

            task = test_navigation_find_stash_task(tasks, agent_row);

            if (task != TABLE_ROW_NONE && tasks->phase[task] != 0)
            {
                break;
            }
        }

        task = test_navigation_find_stash_task(tasks, agent_row);

        TEST_CHECK(task != TABLE_ROW_NONE);
        TEST_CHECK_S32(tasks->x[task], spot_2_x);
        TEST_CHECK_S32(tasks->y[task], spot_2_y);

        // It holds that choice all the way to the spot.
        for (s32 step = 0;
             (
                 (step < STEPS_FROM_SECONDS(135)) &&
                 (actor->held_block[agent_actor_row] != BLOCK_TYPE_NONE)
             );
             ++step)
        {
            action_update(&action, &world, &population);

            task = test_navigation_find_stash_task(tasks, agent_row);

            if (actor->held_block[agent_actor_row] != BLOCK_TYPE_NONE && task != TABLE_ROW_NONE)
            {
                TEST_CHECK_S32(tasks->x[task], spot_2_x);
                TEST_CHECK_S32(tasks->y[task], spot_2_y);
            }
        }

        TEST_CHECK_S32(actor->held_block[agent_actor_row], BLOCK_TYPE_NONE);
        TEST_CHECK_S32(
            world_get_block_type(&world, spot_2_x, spot_2_y, ROOF_Z + 1),
            BLOCK_TYPE_SERVER3);

        // The full pile did not grow past the limit.
        TEST_CHECK_S32(
            test_navigation_count_servers(
                &world,
                spot_0_x,
                spot_0_y,
                ROOF_Z + 1,
                spot_0_x + 1,
                spot_0_y + 1,
                ROOF_Z + FLOOR_SIZE_Z),
            STASH_HEIGHT_MAX);

        // A second block of the same kind joins that pile rather than starting
        // another, because the agent can see it.
        actor->held_block[agent_actor_row] = BLOCK_TYPE_SERVER3;
        tasks->task_count[agent_row] = 0;

        for (s32 step = 0;
             (
                 (step < STEPS_FROM_SECONDS(135)) &&
                 (actor->held_block[agent_actor_row] != BLOCK_TYPE_NONE)
             );
             ++step)
        {
            action_update(&action, &world, &population);
        }

        TEST_CHECK_S32(actor->held_block[agent_actor_row], BLOCK_TYPE_NONE);
        TEST_CHECK_S32(
            world_get_block_type(&world, spot_2_x, spot_2_y, ROOF_Z + 2),
            BLOCK_TYPE_SERVER3);
    }
    TEST_TALLY_END();

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_ladder
// Purpose:  Checks agents at a ladder under the full schedule. Sent to the ladder's
//           own cell, an agent walks in and is held at the level it came in at,
//           with no floor below it. Looking for somewhere to wander from beside
//           it, an agent never chooses the ladder's cell.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world, WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_ladder(World *world)
{
    static Population population;
    static Action action;
    ActorTable *actor = &population.actor;
    const s32 rim_y = ELEVATOR_LINK_Y - 1;
    const f32 standing_z = (f32)(ROOF_Z + 1);

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    random_seed(&population.random, POPULATION_SEED);
    action_init(&action);

    s32 actor_id = test_navigation_add_agent(
        &population,
        ELEVATOR_LINK_X,
        rim_y,
        ROOF_FLOOR_NUMBER);

    // Settle on the rim first.
    for (s32 step = 0; step < STEPS_FROM_SECONDS(2); ++step)
    {
        action_update(&action, world, &population);
    }

    f32 height = actor->position[AXIS_Z][0];

    TEST_CHECK_F32(height - actor->collider_radius[AXIS_Z][0], standing_z, 0.01f);

    navigation_request(&population, actor_id, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, ROOF_FLOOR_NUMBER);

    TEST_TALLY_BEGIN();
    for (s32 step = 0;
         step < STEPS_FROM_SECONDS(40) && population.path.status[0] != PATH_STATUS_IDLE;
         ++step)
    {
        action_update(&action, world, &population);

        TEST_CHECK_F32(actor->position[AXIS_Z][0], height, 0.01f);
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_IDLE);
    TEST_CHECK_F32(actor->position[AXIS_X][0], (f32)ELEVATOR_LINK_X + 0.5f, 0.06f);
    TEST_CHECK_F32(actor->position[AXIS_Y][0], (f32)ELEVATOR_LINK_Y + 0.5f, 0.06f);
    TEST_CHECK(!world_is_solid(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, ROOF_Z));

    TEST_TALLY_BEGIN();
    // There is nothing under it, and it stays right where it is.
    for (s32 step = 0; step < STEPS_FROM_SECONDS(10); ++step)
    {
        action_update(&action, world, &population);

        TEST_CHECK_F32(actor->position[AXIS_Z][0], height, 0.01f);
    }
    TEST_TALLY_END();

    // On the rim, far enough back for a shot to reach it and facing it, no shot of
    // the fan ends on it.
    actor->position[AXIS_X][0] = (f32)ELEVATOR_LINK_X + 0.5f;
    actor->position[AXIS_Y][0] = (f32)(rim_y - 2) + 0.5f;
    actor->movement_yaw[0] = 90.0f;

    TEST_TALLY_BEGIN();
    for (s32 attempt = 0; attempt < 200; ++attempt)
    {
        if (scavenge_wander(
            world,
            &population,
            actor_id,
            0,
            ROOF_FLOOR_NUMBER,
            0,
            0,
            SCAVENGE_LIMIT_NONE))
        {
            TEST_CHECK(
                !world_is_ladder(
                    world,
                    population.path.goal_x[0],
                    population.path.goal_y[0],
                    ROOF_Z + 1));
        }
    }
    TEST_TALLY_END();

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_scavenge_floors
// Purpose:  Checks where scavenging sends an agent. From the
//           roof, or from below the floors it scavenges, it goes to one of them,
//           and over many plans to each, to the floor under the roof more often than
//           to the deepest. Already on one, it stays there.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_scavenge_floors(void)
{
    static Population population;
    TaskTable *tasks = &population.tasks;

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    random_seed(&population.random, POPULATION_SEED);

    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        population.nation_scavenge_floor[row] = ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE;
    }

    task_table_insert(
        tasks,
        test_navigation_add_agent(
            &population,
            ELEVATOR_LINK_X,
            ELEVATOR_LINK_Y - 1,
            ROOF_FLOOR_NUMBER));

    s32 seen[SCAVENGE_FLOOR_RANGE];
    TEST_TALLY_BEGIN();
    for (s32 start = 0; start <= ROOF_FLOOR_NUMBER; ++start)
    {
        memset(seen, 0, sizeof(seen));

        population.actor.position[AXIS_Z][0] = (f32)(world_get_height(start) + 2);

        for (s32 attempt = 0; attempt < 100; ++attempt)
        {
            tasks->task_count[0] = 0;

            scavenge_plan(NULL, &population, 0, 0);

            s32 last = tasks->task_count[0] - 1;
            s32 floor_number;
            floor_number = tasks->floor_number[last];

            TEST_CHECK_S32(tasks->type[last], TASK_TYPE_SEARCH_RESOURCE);
            TEST_CHECK(
                (floor_number >= ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE) &&
                (floor_number <= ROOF_FLOOR_NUMBER - 1));
            TEST_CHECK_S32(tasks->task_count[0], floor_number == start ? 1 : 2);

            ++seen[ROOF_FLOOR_NUMBER - 1 - floor_number];
        }

        // An agent already on one of the floors stays there; any other may go to any of them.
        if (start >= ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE && start < ROOF_FLOOR_NUMBER)
        {
            TEST_CHECK_S32(seen[ROOF_FLOOR_NUMBER - 1 - start], 100);
        }
        else
        {
            for (s32 row = 0; row < SCAVENGE_FLOOR_RANGE; ++row)
            {
                TEST_CHECK(seen[row] > 0);
            }

            // The deeper the floor, the more raiders it holds, and agents lean away
            // from it.
            TEST_CHECK(seen[0] > seen[SCAVENGE_FLOOR_RANGE - 1]);
        }
    }
    TEST_TALLY_END();

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_set_ring
// Purpose:  Builds or removes a square wall, two blocks high, around a cell of the
//           roof.
// Params:   world      - world to edit
//           center_x   - cell in the middle along X
//           center_y   - cell in the middle along Y
//           ring       - distance of the wall from the cell
//           block_type - block to write
// Returns:  nothing
// Reads:    arguments only
// Writes:   world blocks
// ----------------------------------------------------------------------------
static void
test_navigation_set_ring(World *world,
                         const s32 center_x,
                         const s32 center_y,
                         const s32 ring,
                         const BlockType block_type)
{
    for (s32 z = ROOF_Z + 1; z <= ROOF_Z + 2; ++z)
    {
        for (s32 y = center_y - ring; y <= center_y + ring; ++y)
        {
            for (s32 x = center_x - ring; x <= center_x + ring; ++x)
            {
                if (
                    (x == center_x - ring) ||
                    (x == center_x + ring) ||
                    (y == center_y - ring) ||
                    (y == center_y + ring))
                {
                    world_edit_block(world, x, y, z, block_type);
                }
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Function: test_navigation_gather_wander
// Purpose:  Checks that wandering at rest uses the agent's view. Every
//           goal is walkable, in the forward fan with a clear line to it and near
//           home. An agent away from home walks straight back, and one walled in
//           turns around and then stands idle a while before it decides again.
// Params:   world - the generated world; left as it was found
// Returns:  nothing
// Reads:    WORK_TABLE, NATION_DIRECTION
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_gather_wander(World *world)
{
    static Population population;
    static Action action;
    ActorTable *actor = &population.actor;
    TaskTable *tasks = &population.tasks;
    s32 legs_seen = 0;
    s32 wander_seen = 0;

    memset(&population, 0, sizeof(population));

    test_init_population(&population);
    // These checks follow one nation; every tribe stays at home unless a check says
    // otherwise.
    test_keep_tribes_home(&population);
    action_init(&action);

    s32 row;
    for (row = 0; row < actor->row_count; ++row)
    {
        actor->move_speed[row] = TEST_NAVIGATION_SPEED;
    }

    row = 0;
    s32 offset = row * TASK_CAPACITY;
    s32 actor_row = actor_table_find_row(actor, tasks->actor_id[row]);
    s32 path_row = path_table_find_row(&population.path, tasks->actor_id[row]);
    IVec3 home = nation_get_home(actor->nation_type[actor_row]);

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < TEST_NAVIGATION_STEP_LIMIT && legs_seen < 20; ++step)
    {
        const f32 from_x = actor->position[AXIS_X][actor_row];
        const f32 from_y = actor->position[AXIS_Y][actor_row];
        const f32 from_yaw = actor->movement_yaw[actor_row];
        const s32 goal_x = population.path.goal_x[path_row];
        const s32 goal_y = population.path.goal_y[path_row];

        action_update(&action, world, &population);

        wander_seen += tasks->task_count[row] > 0 && tasks->type[offset] == TASK_TYPE_WANDER;

        if (
            (population.path.goal_x[path_row] != goal_x) ||
            (population.path.goal_y[path_row] != goal_y))
        {
            const s32 new_x = population.path.goal_x[path_row];
            const s32 new_y = population.path.goal_y[path_row];
            const f32 dx = (f32)new_x + 0.5f - from_x;
            const f32 dy = (f32)new_y + 0.5f - from_y;
            const f32 yaw = f32_to_degrees(f32_atan2(dy, dx));

            // A shot ends somewhere in a cell, so its middle can lie a little
            // outside the fan when the shot is short.
            TEST_CHECK(f32_abs(angle_get_shortest_delta(from_yaw, yaw)) <= VIEW_HALF_ANGLE + 25.0f);
            TEST_CHECK(world_is_standable(world, new_x, new_y, ROOF_FLOOR_NUMBER));
            TEST_CHECK(
                scavenge_line_of_sight(world, ROOF_FLOOR_NUMBER, from_x, from_y, new_x, new_y));
            TEST_CHECK(
                new_x >= home.x - NATION_WANDER_RADIUS && new_x <= home.x + NATION_WANDER_RADIUS);
            TEST_CHECK(
                new_y >= home.y - NATION_WANDER_RADIUS && new_y <= home.y + NATION_WANDER_RADIUS);

            ++legs_seen;
        }
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(legs_seen, 20);
    TEST_CHECK(wander_seen > 0);
    TEST_CHECK(TASK_TABLE[TASK_TYPE_WANDER].finishes_when_interrupted == false);

    // Away from home, the plan is to walk straight back to it.
    f32 eye_x = actor->position[AXIS_X][actor_row];
    f32 eye_y = actor->position[AXIS_Y][actor_row];

    actor->position[AXIS_X][actor_row] = (f32)WORLD_CENTER_S32 + 0.5f;
    actor->position[AXIS_Y][actor_row] = (f32)(WORLD_CENTER_S32 - ELEVATOR_SIZE) + 0.5f;
    tasks->task_count[row] = 0;
    population.path.status[path_row] = PATH_STATUS_IDLE;

    action_update(&action, world, &population);

    TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_WALK);
    TEST_CHECK_S32(tasks->x[offset], home.x);
    TEST_CHECK_S32(tasks->y[offset], home.y);
    TEST_CHECK_S32(population.path.goal_x[path_row], home.x);
    TEST_CHECK_S32(population.path.goal_y[path_row], home.y);

    actor->position[AXIS_X][actor_row] = eye_x;
    actor->position[AXIS_Y][actor_row] = eye_y;

    // Walled in near home: it looks ahead, turns around, looks again and goes idle.
    eye_x = (f32)(home.x + 3) + 0.5f;
    eye_y = (f32)(home.y + 2) + 0.5f;

    actor->position[AXIS_X][actor_row] = eye_x;
    actor->position[AXIS_Y][actor_row] = eye_y;
    actor->movement_yaw[actor_row] = 0.0f;
    actor->rotation_target[AXIS_Z][actor_row] = 0.0f;

    test_navigation_set_ring(world, home.x + 3, home.y + 2, 1, BLOCK_TYPE_METAL2);

    tasks->task_count[row] = 0;
    population.path.status[path_row] = PATH_STATUS_IDLE;

    action_update(&action, world, &population);

    TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_WANDER);
    TEST_CHECK_F32(actor->rotation_target[AXIS_Z][actor_row], 180.0f, 0.0f);

    for (s32 step = 0;
         step < STEPS_FROM_SECONDS(8) && tasks->type[offset] != TASK_TYPE_IDLE;
         ++step)
    {
        action_update(&action, world, &population);
    }

    TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_IDLE);

    test_navigation_set_ring(world, home.x + 3, home.y + 2, 1, BLOCK_TYPE_NONE);

    // The idling ends of itself, and the agent decides again.
    for (s32 step = 0; step < SEARCH_IDLE_STEPS && tasks->type[offset] == TASK_TYPE_IDLE; ++step)
    {
        action_update(&action, world, &population);
    }

    TEST_CHECK(tasks->task_count[row] == 0 || tasks->type[offset] != TASK_TYPE_IDLE);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_interrupts
// Purpose:  Checks what interrupting an agent does to its tasks in progress, on a
//           world of its own, as its tribe goes from having nothing, when it
//           decides to scavenge, to being well off, when it decides to rest. A
//           search and a gathering are dropped. An agent holding a block puts it
//           away before it wanders, whether it was still on another floor or
//           already walking to its spot, and never picks another up on the way.
//           Interrupting keeps only what must finish.
// Params:   none
// Returns:  nothing
// Reads:    WORK_TABLE, TASK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_interrupts(void)
{
    static World world;
    static Population population;
    static Action action;
    ActorTable *actor = &population.actor;
    TaskTable *tasks = &population.tasks;
    s32 row = TABLE_ROW_NONE;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));

    world_init(&world);
    test_init_population(&population);
    // These checks follow one nation; every tribe stays at home unless a check says
    // otherwise.
    test_keep_tribes_home(&population);
    action_init(&action);

    NationType nation = actor->nation_type[actor_table_find_row(actor, population.judge_id)];

    for (s32 other = 0; other < actor->row_count; ++other)
    {
        actor->move_speed[other] = TEST_NAVIGATION_SPEED;
    }

    // An agent that does not deal with the trader, so that only the tribe's wealth
    // decides what it does.
    for (s32 other = 0; other < tasks->row_count && row == TABLE_ROW_NONE; ++other)
    {
        const s32 other_row = actor_table_find_row(actor, tasks->actor_id[other]);

        if (
            (actor->nation_type[other_row] == nation) &&
            (actor->specialization[other_row] != SPECIALIZATION_ECONOMIC))
        {
            row = other;
        }
    }

    s32 actor_row = actor_table_find_row(actor, tasks->actor_id[row]);
    s32 offset = row * TASK_CAPACITY;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(2); ++step)
    {
        action_update(&action, &world, &population);
    }

    // Only stashing finishes; the others give way.
    TEST_CHECK(!TASK_TABLE[TASK_TYPE_WALK].finishes_when_interrupted);
    TEST_CHECK(!TASK_TABLE[TASK_TYPE_PAUSE].finishes_when_interrupted);
    TEST_CHECK(!TASK_TABLE[TASK_TYPE_SEARCH_RESOURCE].finishes_when_interrupted);
    TEST_CHECK(!TASK_TABLE[TASK_TYPE_GATHER_BLOCK].finishes_when_interrupted);
    TEST_CHECK(TASK_TABLE[TASK_TYPE_STASH_BLOCK].finishes_when_interrupted);

    // With nothing left, an agent walking home and interrupted takes up scavenging at
    // once, heading down.
    population.nation_components[nation] = 0;
    test_clear_yard_stock(&world);
    population.nation_pile_value[nation] = trade_get_pile_value(&world, nation);
    task_interrupt(&world, &population, row);
    TEST_CHECK_S32(actor->activity[actor_row], ACTIVITY_SCAVENGE);
    TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_WALK);
    TEST_CHECK(
        (tasks->floor_number[offset] >= ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE) &&
        (tasks->floor_number[offset] < ROOF_FLOOR_NUMBER));
    TEST_CHECK_S32(tasks->type[offset + 1], TASK_TYPE_SEARCH_RESOURCE);
    TEST_CHECK_S32(population.path.goal_floor[row], tasks->floor_number[offset]);

    // It reaches the floor, finds something and starts working on it.
    for (s32 step = 0;
         step < STEPS_FROM_SECONDS(400) && tasks->type[offset] != TASK_TYPE_GATHER_BLOCK;
         ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_GATHER_BLOCK);
    TEST_CHECK_S32(actor->held_block[actor_row], BLOCK_TYPE_NONE);

    // Well off again, gathering gives way: with nothing in hand, it goes straight to
    // wandering.
    test_keep_tribes_home(&population);
    task_interrupt(&world, &population, row);
    TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_WALK);
    TEST_CHECK_S32(tasks->type[offset + 1], TASK_TYPE_PAUSE);
    TEST_CHECK_S32(tasks->floor_number[offset], ROOF_FLOOR_NUMBER);
    TEST_CHECK_S32(actor->held_block[actor_row], BLOCK_TYPE_NONE);

    // Back to work until it has picked something up and set off home.
    population.nation_components[nation] = 0;
    task_interrupt(&world, &population, row);

    for (s32 step = 0;
         step < STEPS_FROM_SECONDS(400) && actor->held_block[actor_row] == BLOCK_TYPE_NONE;
         ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(actor->held_block[actor_row] != BLOCK_TYPE_NONE);

    action_update(&action, &world, &population);

    // Interrupted while walking with a block, once its tribe is well off, it keeps
    // its stash tasks: wandering does not begin until the block is down.
    {
        const s32 task_count = tasks->task_count[row];
        s32 pause_while_holding = 0;

        TEST_CHECK(test_navigation_find_stash_task(tasks, row) != TABLE_ROW_NONE);

        test_keep_tribes_home(&population);
        task_interrupt(&world, &population, row);

        TEST_CHECK_S32(tasks->task_count[row], task_count);
        TEST_CHECK(test_navigation_find_stash_task(tasks, row) != TABLE_ROW_NONE);

        for (s32 step = 0;
             step < STEPS_FROM_SECONDS(400) && actor->held_block[actor_row] != BLOCK_TYPE_NONE;
             ++step)
        {
            action_update(&action, &world, &population);

            pause_while_holding += (
                (actor->held_block[actor_row] != BLOCK_TYPE_NONE) &&
                (tasks->task_count[row] > 0) &&
                (tasks->type[offset] == TASK_TYPE_PAUSE)
            );
        }

        TEST_CHECK_S32(actor->held_block[actor_row], BLOCK_TYPE_NONE);
        TEST_CHECK_S32(pause_while_holding, 0);
    }

    // With its hands empty, the next plan is wandering near home: walking back,
    // looking for where to go next, or already pausing if the leg was a short one.
    for (s32 step = 0; step < STEPS_FROM_MILLISECONDS(333); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(test_navigation_find_stash_task(tasks, row) == TABLE_ROW_NONE);
    TEST_CHECK(
        (tasks->type[offset] == TASK_TYPE_WALK) ||
        (tasks->type[offset] == TASK_TYPE_WANDER) ||
        (tasks->type[offset] == TASK_TYPE_PAUSE));

    // A resting agent holding a block with no stash task yet, as one
    // would be after a failed route, also plans to put it away first.
    actor->held_block[actor_row] = BLOCK_TYPE_SERVER1;
    tasks->task_count[row] = 0;
    action_update(&action, &world, &population);
    TEST_CHECK(test_navigation_find_stash_task(tasks, row) != TABLE_ROW_NONE);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_scavenging
// Purpose:  Checks the scavenging loop on a world of its own, since scavenging
//           changes blocks. The judge's nation, with nothing in its yard and deep in
//           debt, scavenges of its own accord while the others, well off, stay
//           home: its agents carry server blocks from the floors below the roof
//           to their yard, every block is accounted for, none is left floating,
//           agents stay on walkable ground, and the direction masks stay correct.
//           Once the nation is well off again, they finish what they hold and come
//           home.
// Params:   none
// Returns:  nothing
// Reads:    WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_scavenging(void)
{
    static World world;
    static Population population;
    static Action action;
    static u8 mask_copy[WORLD_VOLUME_IN_CELLS];
    PathTable *path = &population.path;
    ActorTable *actor = &population.actor;
    TaskTable *tasks = &population.tasks;
    // The deepest floor scavenged; floors below it must be left alone.
    const s32 floor_number = ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE;
    const s32 floor_z = world_get_height(floor_number);
    s32 temple_servers_after = 0;
    s32 off_ground_count = 0;
    s32 too_deep_count = 0;
    s32 carried = 0;
    s32 moved_away = 0;
    s32 stash_seen = 0;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    s32 task_seen[TASK_TYPE_COUNT];
    memset(task_seen, 0, sizeof(task_seen));

    world_init(&world);
    // These checks watch agents fill an empty yard.
    test_clear_yard_stock(&world);
    test_init_population(&population);
    // They are about scavenging, not the fighting: no raider gets in the way.
    population.raiders_are_enabled = 0;
    action_init(&action);

    NationType judge_nation = actor->nation_type[actor_table_find_row(actor, population.judge_id)];

    // These checks follow one nation, deep in debt, so that its agents scavenge for as
    // long as the checks run rather than stopping once its reserve is made up. The
    // others are well off and stay home, and nobody builds, so that every block taken
    // from below ends up in a pile.
    test_keep_tribes_home(&population);
    population.nation_components[judge_nation] = -TEST_NAVIGATION_DEBT;

    // Blocks are piled in the yard, and the temple is left alone.
    IBounds2 temple = nation_get_yard_bounds(judge_nation);
    IVec3 home = nation_get_home(judge_nation);

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        actor->move_speed[row] = TEST_NAVIGATION_SPEED;
    }

    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_SERVER1), SERVER_BLOCK_TABLE[0].gather_cost);
    TEST_CHECK_S32(
        block_get_gather_cost(BLOCK_TYPE_SERVER7),
        SERVER_BLOCK_TABLE[SERVER_BLOCK_COUNT - 1].gather_cost);
    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_METAL2), 0);
    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_NONE), 0);

    s32 floor_servers_before = test_navigation_count_servers(
        &world,
        0,
        0,
        floor_z,
        WORLD_SIZE_IN_CELLS,
        WORLD_SIZE_IN_CELLS,
        ROOF_Z);
    s32 temple_servers_before = test_navigation_count_servers(
        &world,
        temple.min.x,
        temple.min.y,
        ROOF_Z,
        temple.max.x,
        temple.max.y,
        ROOF_Z + FLOOR_SIZE_Z);
    s32 lower_servers_before = test_navigation_count_servers(
        &world,
        0,
        0,
        0,
        WORLD_SIZE_IN_CELLS,
        WORLD_SIZE_IN_CELLS,
        floor_z);
    s32 other_servers_before = test_navigation_count_servers(
        &world,
        0,
        0,
        ROOF_Z,
        WORLD_SIZE_IN_CELLS,
        WORLD_SIZE_IN_CELLS,
        ROOF_Z + FLOOR_SIZE_Z) - temple_servers_before;

    TEST_CHECK(floor_servers_before > 0);

    s32 deep_servers_before = test_navigation_count_servers(
        &world,
        0,
        0,
        floor_z,
        WORLD_SIZE_IN_CELLS,
        WORLD_SIZE_IN_CELLS,
        floor_z + FLOOR_SIZE_Z);
    s32 upper_servers_before = floor_servers_before - deep_servers_before;

    TEST_CHECK(deep_servers_before > 0);
    TEST_CHECK(upper_servers_before > 0);
    TEST_CHECK_S32(temple_servers_before, 0);

    for (s32 step = 0; step < STEPS_FROM_SECONDS(300); ++step)
    {
        action_update(&action, &world, &population);

        for (s32 row = 0; row < tasks->row_count; ++row)
        {
            const s32 actor_row = actor_table_find_row(actor, tasks->actor_id[row]);
            const s32 cell_x = (s32)f32_floor(actor->position[AXIS_X][actor_row]);
            const s32 cell_y = (s32)f32_floor(actor->position[AXIS_Y][actor_row]);
            const s32 actor_floor = world_get_floor(
                (s32)f32_floor(actor->position[AXIS_Z][actor_row]));

            if (actor->nation_type[actor_row] != judge_nation)
            {
                too_deep_count += actor_floor != ROOF_FLOOR_NUMBER;
                continue;
            }

            if (tasks->task_count[row] > 0)
            {
                ++task_seen[tasks->type[row * TASK_CAPACITY]];
            }

            // Putting a block down can follow the walk to the yard within one step, so
            // a stash is counted wherever it is on the list.
            stash_seen += test_navigation_find_stash_task(tasks, row) != TABLE_ROW_NONE;

            too_deep_count += actor_floor < floor_number;

            if (!actor->is_kinematic[actor_row] && actor->is_grounded[actor_row])
            {
                off_ground_count += !world_is_standable(&world, cell_x, cell_y, actor_floor);
            }
        }
    }

    TEST_CHECK_S32(off_ground_count, 0);
    TEST_CHECK_S32(too_deep_count, 0);

    TEST_CHECK(task_seen[TASK_TYPE_WALK] > 0);
    TEST_CHECK(task_seen[TASK_TYPE_SEARCH_RESOURCE] > 0);
    TEST_CHECK(task_seen[TASK_TYPE_GATHER_BLOCK] > 0);
    TEST_CHECK(stash_seen > 0);

    // Every block that left the floor is in the temple or held, and no
    // other place gained or lost any.
    for (s32 row = 0; row < actor->row_count; ++row)
    {
        carried += actor->held_block[row] != BLOCK_TYPE_NONE;
    }

    {
        const s32 floor_servers = test_navigation_count_servers(
            &world,
            0,
            0,
            floor_z,
            WORLD_SIZE_IN_CELLS,
            WORLD_SIZE_IN_CELLS,
            ROOF_Z);
        const s32 temple_servers = test_navigation_count_servers(
            &world,
            temple.min.x,
            temple.min.y,
            ROOF_Z,
            temple.max.x,
            temple.max.y,
            ROOF_Z + FLOOR_SIZE_Z);
        const s32 other_servers = test_navigation_count_servers(
            &world,
            0,
            0,
            ROOF_Z,
            WORLD_SIZE_IN_CELLS,
            WORLD_SIZE_IN_CELLS,
            ROOF_Z + FLOOR_SIZE_Z) - temple_servers;

        temple_servers_after = temple_servers;

        TEST_CHECK(temple_servers > 0);
        TEST_CHECK_S32(floor_servers_before - floor_servers, temple_servers + carried);

        // The floors above the deepest gave up blocks; the deepest, where agents go
        // least, gained none.
        TEST_CHECK(
            test_navigation_count_servers(
                &world,
                0,
                0,
                floor_z,
                WORLD_SIZE_IN_CELLS,
                WORLD_SIZE_IN_CELLS,
                floor_z + FLOOR_SIZE_Z) <= deep_servers_before);
        TEST_CHECK(
            test_navigation_count_servers(
                &world,
                0,
                0,
                floor_z + FLOOR_SIZE_Z,
                WORLD_SIZE_IN_CELLS,
                WORLD_SIZE_IN_CELLS,
                ROOF_Z) < upper_servers_before);
        TEST_CHECK_S32(other_servers, other_servers_before);
        TEST_CHECK_S32(
            test_navigation_count_servers(
                &world,
                0,
                0,
                0,
                WORLD_SIZE_IN_CELLS,
                WORLD_SIZE_IN_CELLS,
                floor_z),
            lower_servers_before);
    }

    // The edits kept the masks exactly as a full recomputation finds them, and
    // told the renderer which sectors changed.
    memcpy(mask_copy, world.cell.direction_mask, sizeof(mask_copy));
    world_calculate_direction_masks(&world);
    TEST_CHECK(memcmp(mask_copy, world.cell.direction_mask, sizeof(mask_copy)) == 0);
    TEST_TALLY_BEGIN();
    // Every sector a block was stashed in is marked to be meshed again.
    for (s32 y = temple.min.y; y < temple.max.y; ++y)
    {
        for (s32 x = temple.min.x; x < temple.max.x; ++x)
        {
            if (test_navigation_count_servers(
                &world,
                x,
                y,
                ROOF_Z,
                x + 1,
                y + 1,
                ROOF_Z + FLOOR_SIZE_Z) > 0)
            {
                TEST_CHECK(world.sector_dirty[world_cell_coordinate_to_sector_index(x, y)]);
            }
        }
    }
    TEST_TALLY_END();

    // Items went down only on stash spots, in piles of one block type no higher
    // than the limit. Every spot of every temple is a clear, separate column.
    {
        s32 stray_count = temple_servers_after;
        s32 pile_count = 0;

        TEST_TALLY_BEGIN();
        for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
        {
            s32 x;
            s32 y;
            const int is_usable = scavenge_get_stash_spot(judge_nation, spot, &x, &y);
            const s32 pile = test_navigation_count_servers(
                &world,
                x,
                y,
                ROOF_Z + 1,
                x + 1,
                y + 1,
                ROOF_Z + FLOOR_SIZE_Z - 1);

            stray_count -= pile;

            TEST_CHECK(x >= temple.min.x && x < temple.max.x);
            TEST_CHECK(y >= temple.min.y && y < temple.max.y);
            TEST_CHECK(pile <= STASH_HEIGHT_MAX);
            TEST_CHECK(is_usable || pile == 0);

            if (pile > 0)
            {
                const BlockType bottom = world_get_block_type(&world, x, y, ROOF_Z + 1);

                ++pile_count;

                for (s32 level = 0; level < pile; ++level)
                {
                    TEST_CHECK_S32(world_get_block_type(&world, x, y, ROOF_Z + 1 + level), bottom);
                }

                // The stash fills from the back: with few piles so far, they
                // are all in the back row.
                TEST_CHECK(spot < STASH_COLUMN_COUNT);
            }

            for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
            {
                const IBounds2 own = nation_get_yard_bounds((NationType)nation);
                const IVec3 own_home = nation_get_home((NationType)nation);

                s32 spot_x;
                s32 spot_y;
                if (scavenge_get_stash_spot((NationType)nation, spot, &spot_x, &spot_y))
                {
                    TEST_CHECK(spot_x != own_home.x || spot_y != own_home.y);
                }

                TEST_CHECK(spot_x >= own.min.x && spot_x < own.max.x);
                TEST_CHECK(spot_y >= own.min.y && spot_y < own.max.y);
            }
        }
        TEST_TALLY_END();

        // Stacking kept the number of piles far below the number of blocks.
        TEST_CHECK(pile_count > 0);
        TEST_CHECK(pile_count <= temple_servers_after);
        TEST_CHECK_S32(stray_count, 0);
    }

    // Well off again, the agents finish with what they hold and come home.
    test_keep_tribes_home(&population);

    for (s32 step = 0; step < STEPS_FROM_SECONDS(400); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < path->row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, path->actor_id[row]);

        if (actor->nation_type[actor_row] == judge_nation)
        {
            const f32 slack = (f32)NATION_WANDER_RADIUS + 1.5f;

            TEST_CHECK_S32(
                world_get_floor((s32)f32_floor(actor->position[AXIS_Z][actor_row])),
                world_get_floor(home.z));
            moved_away += f32_abs(actor->position[AXIS_X][actor_row] - (f32)home.x) > slack;
            moved_away += f32_abs(actor->position[AXIS_Y][actor_row] - (f32)home.y) > slack;
        }
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(moved_away, 0);

    population_quit(&population);
    world_quit(&world);
}

// Documented in tests/test.h.
void
test_navigation_run(void)
{
    World *world = test_get_world();

    test_navigation_vertical_links(world);

    test_navigation_access_points(world);
    test_navigation_search(world);
    test_navigation_waypoints(world);
    test_navigation_climb(world);
    test_navigation_soak(world);
    TEST_CHECK(test_navigation_run_scenario(world) == test_navigation_run_scenario(world));
    test_navigation_wander(world);
    test_navigation_held_block();
    test_navigation_scavenging();
    test_navigation_stash_choice();
    test_navigation_interrupts();
    test_navigation_scavenge_floors();
    test_navigation_ladder(world);
    test_navigation_gather_wander(world);
}
