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
#include "app/navigation.h"

// ----------------------------------------------------------------------------
// Constants: scale of the navigation checks
// Purpose:   Size and pace of the populations the checks run. Agents walk
//            faster than the game's default so that a long route fits a short
//            test; the speed clamp near waypoints keeps doorways safe.
// ----------------------------------------------------------------------------
#define TEST_NAVIGATION_SOAK_COUNT 500      // Agents of the large population, the game's maximum.
#define TEST_NAVIGATION_SPEED 8.0f          // Walking speed of test agents, in cells per second.
#define TEST_NAVIGATION_STEP_LIMIT 12000    // Simulation steps in which every route must finish.
#define TEST_NAVIGATION_REPEAT_COUNT 40     // Agents of the determinism check.
#define TEST_NAVIGATION_REPEAT_STEPS 400    // Simulation steps of the determinism check.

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
test_navigation_add_agent(Population* population, const s32 x, const s32 y, const s32 floor_number)
{
    ActorRecord record;

    memset(&record, 0, sizeof(record));

    record.actor_id = sequence_next(&population->actor.id_sequence);
    record.actor_type = ACTOR_TYPE_AGENT;
    record.move_speed = TEST_NAVIGATION_SPEED;
    record.turn_speed = ACTOR_DEFAULT_TURN_SPEED;
    record.orientation = quaternion_from_euler_degrees(0.0f, 0.0f, 0.0f);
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
test_navigation_pick_cell(const World* world, Random* random, s32* x, s32* y, s32* floor_number)
{
    for (;;)
    {
        s32 area_count;
        const s32* area_rows;
        IBounds2 bounds;

        *floor_number = random_uniform_s32(random, 0, ROOF_FLOOR_NUMBER);
        area_rows = area_floor_index_get_rows(&world->area_floor_index, &world->area, *floor_number, &area_count);
        bounds = area_table_get_bounds(&world->area, area_rows[random_uniform_s32(random, 0, area_count - 1)]);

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
test_navigation_find_root(s32* parent, s32 row)
{
    while (parent[row] != row)
    {
        parent[row] = parent[parent[row]];
        row = parent[row];
    }

    return row;
}

// ----------------------------------------------------------------------------
// Function: test_navigation_vertical_links
// Purpose:  Checks the elevator: a ladder block and a walkable cell on every
//           level, and one vertical link between each pair of adjacent floors,
//           the single access between them, so that removing any one splits
//           the graph in two.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world.area, world.link, world.cell.block_type
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_vertical_links(const World* world)
{
    static s32 parent[2048];
    const AreaTable* area = &world->area;
    const LinkTable* link = &world->link;
    s32 vertical_count = 0;
    s32 floor_number;
    s32 row;
    s32 removed;

    TEST_CHECK(area->row_count < 2048);

    for (floor_number = 0; floor_number <= ROOF_FLOOR_NUMBER; ++floor_number)
    {
        TEST_CHECK_S32(world_get_block_type(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, world_get_height(floor_number)), BLOCK_TYPE_LADDER);
        TEST_CHECK(world_is_standable(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, floor_number));
        TEST_CHECK(world_is_standable(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y - 1, floor_number));
    }

    for (row = 0; row < link->row_count; ++row)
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

    TEST_CHECK_S32(vertical_count, ROOF_FLOOR_NUMBER);

    for (removed = -1; removed < link->row_count; ++removed)
    {
        s32 component_count = 0;

        if (removed >= 0 && link->link_type[removed] != LINK_TYPE_VERTICAL)
        {
            continue;
        }

        for (row = 0; row < area->row_count; ++row)
        {
            parent[row] = row;
        }

        for (row = 0; row < link->row_count; ++row)
        {
            if (row != removed)
            {
                const s32 first = test_navigation_find_root(parent, area_table_find_row(area, link->area_1_id[row]));
                const s32 second = test_navigation_find_root(parent, area_table_find_row(area, link->area_2_id[row]));

                parent[first] = second;
            }
        }

        for (row = 0; row < area->row_count; ++row)
        {
            component_count += parent[row] == row;
        }

        TEST_CHECK_S32(component_count, removed < 0 ? 1 : 2);
    }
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
test_navigation_search(const World* world)
{
    static Population population;
    const s32 rim_y = ELEVATOR_LINK_Y - 1;
    const s32 far_x = TOWER_BORDER + 3;
    const s32 far_y = WORLD_CENTER_S32;
    s32 actor_id;
    s32 index;
    s32 vertical_count = 0;
    s32 previous_floor = 0;

    memset(&population, 0, sizeof(population));
    random_seed(&population.random, POPULATION_SEED);

    actor_id = test_navigation_add_agent(&population, far_x, far_y, 0);

    // Floor 0 to the roof.
    navigation_request(&population, actor_id, ELEVATOR_LINK_X, rim_y, ROOF_FLOOR_NUMBER);
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);

    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_READY);
    TEST_CHECK(population.path.corridor_count[0] > ROOF_FLOOR_NUMBER);

    for (index = 0; index < population.path.corridor_count[0]; ++index)
    {
        const s32 link_row = link_table_find_row(&world->link, population.path.corridor_link_id[index]);
        const s32 area_row = area_table_find_row(&world->area, population.path.corridor_area_id[index]);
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

    TEST_CHECK_S32(vertical_count, ROOF_FLOOR_NUMBER);

    // Across floor 0.
    navigation_request(&population, actor_id, TOWER_BORDER + TOWER_SIZE - 4, far_y, 0);
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);

    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_READY);

    for (index = 0; index < population.path.corridor_count[0]; ++index)
    {
        const s32 link_row = link_table_find_row(&world->link, population.path.corridor_link_id[index]);

        TEST_CHECK_S32(world->link.link_type[link_row], LINK_TYPE_WALK);
    }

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
test_navigation_waypoints(const World* world)
{
    static Population population;
    static Debug debug;
    const PathTable* path = &population.path;
    const s32 lane_x = TOWER_BORDER + 54;
    s32 actor_id;
    s32 door_count = 0;
    s32 climb_count = 0;
    s32 index;

    memset(&population, 0, sizeof(population));
    memset(&debug, 0, sizeof(debug));
    random_seed(&population.random, POPULATION_SEED);

    // A long open line across the roof, through several areas.
    actor_id = test_navigation_add_agent(&population, lane_x, TOWER_BORDER + 44, ROOF_FLOOR_NUMBER);

    navigation_request(&population, actor_id, lane_x, TOWER_BORDER + 184, ROOF_FLOOR_NUMBER);
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);

    TEST_CHECK_S32(path->status[0], PATH_STATUS_READY);
    TEST_CHECK(path->corridor_count[0] >= 3);
    TEST_CHECK_S32(path->waypoint_count[0], 1);
    TEST_CHECK_F32(path->waypoint[0][0], (f32)lane_x + 0.5f, 0.0f);
    TEST_CHECK_F32(path->waypoint[1][0], (f32)(TOWER_BORDER + 184) + 0.5f, 0.0f);

    // One line per waypoint and the twelve of the goal's box: nothing else.
    population.path_test_active = true;
    debug_update(&debug, world, &population);
    TEST_CHECK_S32(debug.line.row_count, 2 * (1 + 12));
    population.path_test_active = false;

    // From the far side of floor 0 to the far side of the roof.
    population_quit(&population);
    memset(&population, 0, sizeof(population));
    random_seed(&population.random, POPULATION_SEED);

    actor_id = test_navigation_add_agent(&population, TOWER_BORDER + 8, TOWER_BORDER + 8 + 40, 0);

    navigation_request(&population, actor_id, TOWER_BORDER + TOWER_SIZE - 10, WORLD_CENTER_S32 + 10, ROOF_FLOOR_NUMBER);
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);

    TEST_CHECK_S32(path->status[0], PATH_STATUS_READY);

    for (index = 0; index < path->corridor_count[0]; ++index)
    {
        const s32 link_row = link_table_find_row(&world->link, path->corridor_link_id[index]);
        const s32 area_1 = area_table_find_row(&world->area, world->link.area_1_id[link_row]);
        const s32 area_2 = area_table_find_row(&world->area, world->link.area_2_id[link_row]);

        door_count += world->link.link_type[link_row] == LINK_TYPE_WALK &&
            (world->area.area_type[area_1] == AREA_TYPE_ROOM || world->area.area_type[area_2] == AREA_TYPE_ROOM);
    }

    for (index = 0; index < path->waypoint_count[0]; ++index)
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
//           Each floor must take as long as walking one cell, physics must
//           leave the agent alone while it is moved, and it must land on the
//           goal. Then a new goal given in mid-climb must replace the route
//           when the agent lands.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world, WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_climb(World* world)
{
    static Population population;
    static Action action;
    const ActorTable* actor = &population.actor;
    const s32 rim_y = ELEVATOR_LINK_Y - 1;
    s32 actor_id;
    s32 kinematic_steps = 0;
    s32 step;

    memset(&population, 0, sizeof(population));
    random_seed(&population.random, POPULATION_SEED);
    action_init(&action);

    actor_id = test_navigation_add_agent(&population, ELEVATOR_LINK_X, rim_y, ROOF_FLOOR_NUMBER);

    navigation_request(&population, actor_id, ELEVATOR_LINK_X, rim_y, 0);

    for (step = 0; step < 2000 && population.path.status[0] != PATH_STATUS_IDLE; ++step)
    {
        action_update(&action, world, &population);

        kinematic_steps += actor->is_kinematic[0];

        if (actor->is_kinematic[0])
        {
            TEST_CHECK_F32(actor->position[AXIS_X][0], (f32)ELEVATOR_LINK_X + 0.5f, 0.0f);
            TEST_CHECK_F32(actor->position[AXIS_Y][0], (f32)ELEVATOR_LINK_Y + 0.5f, 0.0f);
        }
    }

    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_IDLE);
    TEST_CHECK_S32(kinematic_steps, ROOF_FLOOR_NUMBER * (s32)f32_ceil(1.0f / (TEST_NAVIGATION_SPEED * FIXED_FRAME_TIME_32)));
    TEST_CHECK_S32(world_get_floor((s32)f32_floor(actor->position[AXIS_Z][0])), 0);
    TEST_CHECK_F32(actor->position[AXIS_X][0], (f32)ELEVATOR_LINK_X + 0.5f, 0.06f);
    TEST_CHECK_F32(actor->position[AXIS_Y][0], (f32)rim_y + 0.5f, 0.06f);

    // Interrupt the way back up during the first floor change.
    navigation_request(&population, actor_id, ELEVATOR_LINK_X, rim_y, ROOF_FLOOR_NUMBER);

    for (step = 0; step < 2000 && !actor->is_kinematic[0]; ++step)
    {
        action_update(&action, world, &population);
    }

    TEST_CHECK(actor->is_kinematic[0]);

    navigation_request(&population, actor_id, ELEVATOR_LINK_X, rim_y, 2);

    for (step = 0; step < 2000 && population.path.status[0] != PATH_STATUS_IDLE; ++step)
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
test_navigation_soak(World* world)
{
    static Population population;
    static Action action;
    const ActorTable* actor = &population.actor;
    const PathTable* path = &population.path;
    Random random;
    s32 agent;
    s32 step;
    s32 busy_count = TEST_NAVIGATION_SOAK_COUNT;
    s32 off_ground_count = 0;
    s32 unreachable_count = 0;
    s32 pending_after_first = 0;
    s32 row;

    memset(&population, 0, sizeof(population));
    random_seed(&population.random, POPULATION_SEED);
    random_seed(&random, WORK_SEED);
    action_init(&action);

    for (agent = 0; agent < TEST_NAVIGATION_SOAK_COUNT; ++agent)
    {
        s32 x;
        s32 y;
        s32 floor_number;
        s32 actor_id;

        test_navigation_pick_cell(world, &random, &x, &y, &floor_number);
        actor_id = test_navigation_add_agent(&population, x, y, floor_number);

        test_navigation_pick_cell(world, &random, &x, &y, &floor_number);
        navigation_request(&population, actor_id, x, y, floor_number);
    }

    // The burst is spread over several steps rather than served at once.
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);

    for (row = 0; row < path->row_count; ++row)
    {
        pending_after_first += path->status[row] == PATH_STATUS_PENDING;
    }

    TEST_CHECK(pending_after_first > 0);
    TEST_CHECK(pending_after_first < TEST_NAVIGATION_SOAK_COUNT);

    for (step = 0; step < TEST_NAVIGATION_STEP_LIMIT && busy_count > 0; ++step)
    {
        action_update(&action, world, &population);

        busy_count = 0;

        for (row = 0; row < path->row_count; ++row)
        {
            busy_count += path->status[row] == PATH_STATUS_PENDING || path->status[row] == PATH_STATUS_READY;
            unreachable_count += path->status[row] == PATH_STATUS_UNREACHABLE;

            if (!actor->is_kinematic[row])
            {
                const s32 x = (s32)f32_floor(actor->position[AXIS_X][row]);
                const s32 y = (s32)f32_floor(actor->position[AXIS_Y][row]);
                const s32 floor_number = world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row]));

                off_ground_count += !world_is_standable(world, x, y, floor_number);
            }
        }
    }

    TEST_CHECK_S32(busy_count, 0);
    TEST_CHECK_S32(unreachable_count, 0);
    TEST_CHECK_S32(off_ground_count, 0);

    for (row = 0; row < path->row_count; ++row)
    {
        TEST_CHECK_S32(world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row])), path->goal_floor[row]);
        TEST_CHECK_F32(actor->position[AXIS_X][row], (f32)path->goal_x[row] + 0.5f, 0.06f);
        TEST_CHECK_F32(actor->position[AXIS_Y][row], (f32)path->goal_y[row] + 0.5f, 0.06f);
    }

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
test_navigation_run_scenario(World* world)
{
    static Population population;
    static Action action;
    Random random;
    u64 hash = test_hash_begin();
    s32 agent;
    s32 step;

    memset(&population, 0, sizeof(population));
    random_seed(&population.random, POPULATION_SEED);
    random_seed(&random, WORK_SEED);
    action_init(&action);

    for (agent = 0; agent < TEST_NAVIGATION_REPEAT_COUNT; ++agent)
    {
        s32 x;
        s32 y;
        s32 floor_number;
        s32 actor_id;

        test_navigation_pick_cell(world, &random, &x, &y, &floor_number);
        actor_id = test_navigation_add_agent(&population, x, y, floor_number);

        test_navigation_pick_cell(world, &random, &x, &y, &floor_number);
        navigation_request(&population, actor_id, x, y, floor_number);
    }

    for (step = 0; step < TEST_NAVIGATION_REPEAT_STEPS; ++step)
    {
        action_update(&action, world, &population);
    }

    hash = test_hash_bytes(hash, population.actor.position[AXIS_X], sizeof(f32) * TEST_NAVIGATION_REPEAT_COUNT);
    hash = test_hash_bytes(hash, population.actor.position[AXIS_Y], sizeof(f32) * TEST_NAVIGATION_REPEAT_COUNT);
    hash = test_hash_bytes(hash, population.actor.position[AXIS_Z], sizeof(f32) * TEST_NAVIGATION_REPEAT_COUNT);
    hash = test_hash_bytes(hash, population.path.waypoint_index, sizeof(s32) * TEST_NAVIGATION_REPEAT_COUNT);

    population_quit(&population);

    return hash;
}

// ----------------------------------------------------------------------------
// Function: test_navigation_path_test
// Purpose:  Checks the path test under the game's real population. While it is
//           off nobody moves on their own; while it is on every agent keeps
//           finishing routes and taking new ones, none fail, and the overlay
//           draws them; once off again the routes in progress finish and no
//           new ones start.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world, WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_path_test(World* world)
{
    static Population population;
    static Action action;
    Debug debug;
    PathTable* path = &population.path;
    ActorTable* actor = &population.actor;
    s32 step;
    s32 row;
    s32 walking_count = 0;
    s32 finished_at_stop;

    memset(&population, 0, sizeof(population));
    memset(&debug, 0, sizeof(debug));
    population_init(&population);
    action_init(&action);

    TEST_CHECK_S32(population.path_test_active, 0);
    TEST_CHECK_S32(path->row_count, population.decision.row_count);

    for (step = 0; step < 100; ++step)
    {
        action_update(&action, world, &population);
    }

    for (row = 0; row < path->row_count; ++row)
    {
        TEST_CHECK_S32(path->status[row], PATH_STATUS_IDLE);
    }

    for (row = 0; row < actor->row_count; ++row)
    {
        actor->move_speed[row] = TEST_NAVIGATION_SPEED;
    }

    population.path_test_active = true;

    for (step = 0; step < 6000; ++step)
    {
        action_update(&action, world, &population);
    }

    TEST_CHECK(path->finished_count > path->row_count);
    TEST_CHECK_S32(path->failed_count, 0);

    for (row = 0; row < path->row_count; ++row)
    {
        walking_count += path->status[row] == PATH_STATUS_READY;
    }

    TEST_CHECK(walking_count > 0);

    debug_update(&debug, world, &population);
    TEST_CHECK(debug.line.row_count > 0);
    TEST_CHECK_S32(debug.line.row_count % 2, 0);

    population.path_test_active = false;
    debug_update(&debug, world, &population);
    TEST_CHECK_S32(debug.line.row_count, 0);

    finished_at_stop = path->finished_count;

    for (step = 0; step < 12000; ++step)
    {
        action_update(&action, world, &population);
    }

    for (row = 0; row < path->row_count; ++row)
    {
        TEST_CHECK_S32(path->status[row], PATH_STATUS_IDLE);
    }

    TEST_CHECK(path->finished_count >= finished_at_stop);
    TEST_CHECK(path->finished_count <= finished_at_stop + path->row_count);
    TEST_CHECK_S32(path->failed_count, 0);

    debug_quit(&debug);
    population_quit(&population);
}

// Documented in tests/test.h.
void
test_navigation_run(void)
{
    World* world = test_get_world();

    test_navigation_vertical_links(world);
    test_navigation_search(world);
    test_navigation_waypoints(world);
    test_navigation_climb(world);
    test_navigation_soak(world);
    TEST_CHECK(test_navigation_run_scenario(world) == test_navigation_run_scenario(world));
    test_navigation_path_test(world);
}
