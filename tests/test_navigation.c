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
#include "app/navigation.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/task.h"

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
#define TEST_NAVIGATION_RULE_ROWS 64        // Most path rows the rule check keeps goals for.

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
    debug_update(&debug, &population);
    TEST_CHECK_S32(debug.line.row_count, 2 * (1 + 12));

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
test_navigation_wander(World* world)
{
    static Population population;
    static Action action;
    static Debug debug;
    PathTable* path = &population.path;
    ActorTable* actor = &population.actor;
    s32 finished_seen;
    s32 far_goal_count = 0;
    s32 wrong_floor_count = 0;
    s32 walking_seen = 0;
    s32 step;
    s32 row;

    memset(&population, 0, sizeof(population));
    memset(&debug, 0, sizeof(debug));
    population_init(&population);
    action_init(&action);

    TEST_CHECK_S32(path->row_count, population.tasks.row_count);

    for (row = 0; row < actor->row_count; ++row)
    {
        actor->move_speed[row] = TEST_NAVIGATION_SPEED;
    }

    for (step = 0; step < 6000; ++step)
    {
        action_update(&action, world, &population);

        for (row = 0; row < path->row_count; ++row)
        {
            const s32 actor_row = actor_table_find_row(actor, path->actor_id[row]);
            const IVec3 home = nation_get_home(actor->nation_type[actor_row]);

            wrong_floor_count += world_get_floor((s32)f32_floor(actor->position[AXIS_Z][actor_row])) != world_get_floor(home.z);

            if (path->status[row] == PATH_STATUS_READY)
            {
                ++walking_seen;

                far_goal_count +=
                    path->goal_floor[row] != world_get_floor(home.z) ||
                    path->goal_x[row] < home.x - NATION_WANDER_RADIUS || path->goal_x[row] > home.x + NATION_WANDER_RADIUS ||
                    path->goal_y[row] < home.y - NATION_WANDER_RADIUS || path->goal_y[row] > home.y + NATION_WANDER_RADIUS;
            }
        }

        if (step == 200)
        {
            debug_update(&debug, &population);
            TEST_CHECK(debug.line.row_count > 0);
            TEST_CHECK_S32(debug.line.row_count % 2, 0);
        }
    }

    TEST_CHECK(walking_seen > 0);
    TEST_CHECK_S32(far_goal_count, 0);
    TEST_CHECK_S32(wrong_floor_count, 0);
    TEST_CHECK(path->finished_count > path->row_count);
    TEST_CHECK_S32(path->failed_count, 0);

    finished_seen = path->finished_count;

    for (step = 0; step < 2000; ++step)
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
test_navigation_count_servers(const World* world, const s32 min_x, const s32 min_y, const s32 min_z, const s32 max_x, const s32 max_y, const s32 max_z)
{
    s32 count = 0;
    s32 x;
    s32 y;
    s32 z;

    for (z = min_z; z < max_z; ++z)
    {
        for (y = min_y; y < max_y; ++y)
        {
            for (x = min_x; x < max_x; ++x)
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
    ActorTable actor;
    ActorRecord record;
    Vec3 center;
    const f32 reach = 0.40f + CELL_SIZE / 2.0f + HELD_BLOCK_GAP;

    memset(&world, 0, sizeof(world));
    memset(&actor, 0, sizeof(actor));
    memset(&record, 0, sizeof(record));

    cell_table_init(&world.cell);

    record.actor_id = 0;
    record.collider_radius = vec3_make(0.40f, 0.40f, 0.90f);
    record.position = vec3_make(10.5f, 10.5f, 10.5f);
    actor_table_insert(&actor, &record);

    world_set_block(&world, 12, 10, 10, BLOCK_TYPE_SERVER1);
    world_set_block(&world, 14, 10, 10, BLOCK_TYPE_SERVER2);

    // A new actor holds nothing, and nothing cannot be placed.
    TEST_CHECK_S32(actor.held_block[0], BLOCK_TYPE_NONE);
    TEST_CHECK(!held_block_place(&world, &actor, 0, 20, 20, 20));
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
    TEST_CHECK(!held_block_place(&world, &actor, 0, 14, 10, 10));
    TEST_CHECK(!held_block_place(&world, &actor, 0, -1, 10, 10));
    TEST_CHECK(!held_block_place(&world, &actor, 0, 10, 10, 10));
    TEST_CHECK(held_block_cell_is_occupied(&actor, 10, 10, 10));
    TEST_CHECK(!held_block_cell_is_occupied(&actor, 12, 10, 10));
    TEST_CHECK_S32(actor.held_block[0], BLOCK_TYPE_SERVER1);
    TEST_CHECK_S32(world_get_block_type(&world, 14, 10, 10), BLOCK_TYPE_SERVER2);

    // It is drawn in front of the actor, along the way it faces.
    actor.movement_yaw[0] = 0.0f;
    center = held_block_get_center(&actor, 0);
    TEST_CHECK_F32(center.x, 10.5f + reach, 1e-4f);
    TEST_CHECK_F32(center.y, 10.5f, 1e-4f);
    TEST_CHECK_F32(center.z, 10.5f + HELD_BLOCK_HEIGHT, 1e-4f);

    actor.movement_yaw[0] = 90.0f;
    center = held_block_get_center(&actor, 0);
    TEST_CHECK_F32(center.x, 10.5f, 1e-4f);
    TEST_CHECK_F32(center.y, 10.5f + reach, 1e-4f);

    // Placing empties its hands, and the block is back in the world.
    TEST_CHECK(held_block_place(&world, &actor, 0, 12, 12, 10));
    TEST_CHECK_S32(actor.held_block[0], BLOCK_TYPE_NONE);
    TEST_CHECK_S32(world_get_block_type(&world, 12, 12, 10), BLOCK_TYPE_SERVER1);

    actor_table_free(&actor);
    cell_table_free(&world.cell);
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
test_navigation_find_stash_task(const TaskTable* tasks, const s32 row)
{
    s32 index;

    for (index = 0; index < tasks->task_count[row]; ++index)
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
    ActorTable* actor = &population.actor;
    TaskTable* tasks = &population.tasks;
    s32 row;
    s32 step;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));

    world_init(&world);
    population_init(&population);
    action_init(&action);

    for (row = 0; row < actor->row_count; ++row)
    {
        actor->move_speed[row] = TEST_NAVIGATION_SPEED;
    }

    // Settle everyone on the ground first.
    for (step = 0; step < 60; ++step)
    {
        action_update(&action, &world, &population);
    }

    for (row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        const NationType nation = (NationType)row;
        s32 agent_row = TABLE_ROW_NONE;
        s32 agent_actor_row;
        s32 other;
        s32 spot_0_x;
        s32 spot_0_y;
        s32 spot_1_x;
        s32 spot_1_y;
        s32 spot_2_x;
        s32 spot_2_y;
        s32 level;
        s32 task;

        for (other = 0; other < tasks->row_count && agent_row == TABLE_ROW_NONE; ++other)
        {
            if (actor->nation_type[actor_table_find_row(actor, tasks->actor_id[other])] == nation)
            {
                agent_row = other;
            }
        }

        agent_actor_row = actor_table_find_row(actor, tasks->actor_id[agent_row]);

        TEST_CHECK(scavenge_get_stash_spot(nation, 0, &spot_0_x, &spot_0_y));
        TEST_CHECK(scavenge_get_stash_spot(nation, 1, &spot_1_x, &spot_1_y));
        TEST_CHECK(scavenge_get_stash_spot(nation, 2, &spot_2_x, &spot_2_y));

        // A full pile on the first spot and a pile of another block on the
        // second; a block of a third kind starts a pile on the third spot.
        for (level = 0; level < STASH_HEIGHT_MAX; ++level)
        {
            world_edit_block(&world, spot_0_x, spot_0_y, ROOF_Z + 1 + level, BLOCK_TYPE_SERVER1);
        }

        world_edit_block(&world, spot_1_x, spot_1_y, ROOF_Z + 1, BLOCK_TYPE_SERVER2);

        actor->held_block[agent_actor_row] = BLOCK_TYPE_SERVER3;
        tasks->task_count[agent_row] = 0;

        // Holding a block, the agent's next plan is to put it away first.
        for (step = 0; step < 2000; ++step)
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
        for (step = 0; step < 2000 && actor->held_block[agent_actor_row] != BLOCK_TYPE_NONE; ++step)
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
        TEST_CHECK_S32(world_get_block_type(&world, spot_2_x, spot_2_y, ROOF_Z + 1), BLOCK_TYPE_SERVER3);

        // The full pile did not grow past the limit.
        TEST_CHECK_S32(test_navigation_count_servers(&world, spot_0_x, spot_0_y, ROOF_Z + 1, spot_0_x + 1, spot_0_y + 1, ROOF_Z + FLOOR_SIZE_Z), STASH_HEIGHT_MAX);

        // A second block of the same kind joins that pile rather than starting
        // another, because the agent can see it.
        actor->held_block[agent_actor_row] = BLOCK_TYPE_SERVER3;
        tasks->task_count[agent_row] = 0;

        for (step = 0; step < 2000 && actor->held_block[agent_actor_row] != BLOCK_TYPE_NONE; ++step)
        {
            action_update(&action, &world, &population);
        }

        TEST_CHECK_S32(actor->held_block[agent_actor_row], BLOCK_TYPE_NONE);
        TEST_CHECK_S32(world_get_block_type(&world, spot_2_x, spot_2_y, ROOF_Z + 2), BLOCK_TYPE_SERVER3);
    }

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_interrupts
// Purpose:  Checks what a new rule does to tasks in progress, on a world of its
//           own. A search and a gathering are dropped. An agent holding a block
//           puts it away before it wanders, whether it was still on another floor
//           or already walking to its spot, and never picks another up on the
//           way. Interrupting keeps only what must finish.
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
    ActorTable* actor = &population.actor;
    TaskTable* tasks = &population.tasks;
    NationType nation;
    s32 row = TABLE_ROW_NONE;
    s32 actor_row;
    s32 offset;
    s32 other;
    s32 step;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));

    world_init(&world);
    population_init(&population);
    action_init(&action);

    nation = actor->nation_type[actor_table_find_row(actor, population.judge_id)];

    for (other = 0; other < actor->row_count; ++other)
    {
        actor->move_speed[other] = TEST_NAVIGATION_SPEED;
    }

    for (other = 0; other < tasks->row_count && row == TABLE_ROW_NONE; ++other)
    {
        if (actor->nation_type[actor_table_find_row(actor, tasks->actor_id[other])] == nation)
        {
            row = other;
        }
    }

    actor_row = actor_table_find_row(actor, tasks->actor_id[row]);
    offset = row * TASK_CAPACITY;

    for (step = 0; step < 60; ++step)
    {
        action_update(&action, &world, &population);
    }

    // Only stashing finishes; the others give way.
    TEST_CHECK(!TASK_TABLE[TASK_TYPE_WALK].finishes_when_interrupted);
    TEST_CHECK(!TASK_TABLE[TASK_TYPE_PAUSE].finishes_when_interrupted);
    TEST_CHECK(!TASK_TABLE[TASK_TYPE_SEARCH_RESOURCE].finishes_when_interrupted);
    TEST_CHECK(!TASK_TABLE[TASK_TYPE_GATHER_BLOCK].finishes_when_interrupted);
    TEST_CHECK(TASK_TABLE[TASK_TYPE_STASH_BLOCK].finishes_when_interrupted);

    // An agent walking home takes up the new rule at once, heading down.
    rule_set_judge_rule(&world, &population, RULE_SCAVENGE);
    TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_WALK);
    TEST_CHECK_S32(tasks->floor_number[offset], ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE);
    TEST_CHECK_S32(tasks->type[offset + 1], TASK_TYPE_SEARCH_RESOURCE);
    TEST_CHECK_S32(population.path.goal_floor[row], ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE);

    // It reaches the floor, finds something and starts working on it.
    for (step = 0; step < 6000 && tasks->type[offset] != TASK_TYPE_GATHER_BLOCK; ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_GATHER_BLOCK);
    TEST_CHECK_S32(actor->held_block[actor_row], BLOCK_TYPE_NONE);

    // Gathering gives way: with nothing in hand, it goes straight to wandering.
    rule_set_judge_rule(&world, &population, RULE_GATHER_HOME);
    TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_WALK);
    TEST_CHECK_S32(tasks->type[offset + 1], TASK_TYPE_PAUSE);
    TEST_CHECK_S32(tasks->floor_number[offset], ROOF_FLOOR_NUMBER);
    TEST_CHECK_S32(actor->held_block[actor_row], BLOCK_TYPE_NONE);

    // Back to work until it has picked something up and set off home.
    rule_set_judge_rule(&world, &population, RULE_SCAVENGE);

    for (step = 0; step < 6000 && actor->held_block[actor_row] == BLOCK_TYPE_NONE; ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(actor->held_block[actor_row] != BLOCK_TYPE_NONE);

    action_update(&action, &world, &population);

    // Told to gather home while walking with a block, it keeps its stash tasks:
    // wandering does not begin until the block is down.
    {
        const s32 task_count = tasks->task_count[row];
        s32 pause_while_holding = 0;

        TEST_CHECK(test_navigation_find_stash_task(tasks, row) != TABLE_ROW_NONE);

        rule_set_judge_rule(&world, &population, RULE_GATHER_HOME);

        TEST_CHECK_S32(tasks->task_count[row], task_count);
        TEST_CHECK(test_navigation_find_stash_task(tasks, row) != TABLE_ROW_NONE);

        for (step = 0; step < 6000 && actor->held_block[actor_row] != BLOCK_TYPE_NONE; ++step)
        {
            action_update(&action, &world, &population);

            pause_while_holding += actor->held_block[actor_row] != BLOCK_TYPE_NONE && tasks->task_count[row] > 0 && tasks->type[offset] == TASK_TYPE_PAUSE;
        }

        TEST_CHECK_S32(actor->held_block[actor_row], BLOCK_TYPE_NONE);
        TEST_CHECK_S32(pause_while_holding, 0);
    }

    // With its hands empty, the next plan is wandering near home.
    for (step = 0; step < 10; ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(test_navigation_find_stash_task(tasks, row) == TABLE_ROW_NONE);
    TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_WALK);

    // An agent holding a block under Gather Home with no stash task yet, as one
    // would be after a failed route, also plans to put it away first.
    actor->held_block[actor_row] = BLOCK_TYPE_SERVER1;
    tasks->task_count[row] = 0;
    action_update(&action, &world, &population);
    TEST_CHECK(test_navigation_find_stash_task(tasks, row) != TABLE_ROW_NONE);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_rules
// Purpose:  Checks the rules and the scavenging loop on a world of its own, since
//           scavenging changes blocks. Under Scavenge Resources the judge's
//           agents, and no others, carry server blocks from the floor below the
//           roof to their temple: every block is accounted for, none is left
//           floating, agents stay on walkable ground, and the direction masks
//           stay correct. Gather Home then drops everything at once and brings
//           them home. Starting again sends a carrying agent home first.
// Params:   none
// Returns:  nothing
// Reads:    RULE_TABLE, WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_rules(void)
{
    static World world;
    static Population population;
    static Action action;
    static u8 mask_copy[WORLD_VOLUME_IN_CELLS];
    PathTable* path = &population.path;
    ActorTable* actor = &population.actor;
    TaskTable* tasks = &population.tasks;
    const s32 floor_number = ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE;
    const s32 floor_z = world_get_height(floor_number);
    NationType judge_nation;
    IBounds2 temple;
    IVec3 home;
    s32 floor_servers_before;
    s32 temple_servers_before;
    s32 other_servers_before;
    s32 lower_servers_before;
    s32 temple_servers_after = 0;
    s32 task_seen[TASK_TYPE_COUNT];
    s32 other_goal[TEST_NAVIGATION_RULE_ROWS];
    s32 off_ground_count = 0;
    s32 too_deep_count = 0;
    s32 carried = 0;
    s32 moved_away = 0;
    s32 step;
    s32 row;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    memset(task_seen, 0, sizeof(task_seen));

    world_init(&world);
    population_init(&population);
    action_init(&action);

    judge_nation = actor->nation_type[actor_table_find_row(actor, population.judge_id)];
    temple = nation_get_temple_bounds(judge_nation);
    home = nation_get_home(judge_nation);

    for (row = 0; row < actor->row_count; ++row)
    {
        actor->move_speed[row] = TEST_NAVIGATION_SPEED;
    }

    for (row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        TEST_CHECK_S32(population.nation_rule[row], RULE_GATHER_HOME);
    }

    TEST_CHECK_S32(rule_get_judge_rule(&population), RULE_GATHER_HOME);
    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_SERVER1), GATHER_COST_SERVER);
    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_SERVER7), GATHER_COST_SERVER);
    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_METAL2), 0);
    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_NONE), 0);

    floor_servers_before = test_navigation_count_servers(&world, 0, 0, floor_z, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, floor_z + FLOOR_SIZE_Z);
    temple_servers_before = test_navigation_count_servers(&world, temple.min.x, temple.min.y, ROOF_Z, temple.max.x, temple.max.y, ROOF_Z + FLOOR_SIZE_Z);
    lower_servers_before = test_navigation_count_servers(&world, 0, 0, 0, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, floor_z);
    other_servers_before = test_navigation_count_servers(&world, 0, 0, ROOF_Z, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, ROOF_Z + FLOOR_SIZE_Z) - temple_servers_before;

    TEST_CHECK(floor_servers_before > 0);
    TEST_CHECK_S32(temple_servers_before, 0);

    for (step = 0; step < 100; ++step)
    {
        action_update(&action, &world, &population);
    }

    // Repeating the current rule does not disturb anyone.
    {
        const s32 goal_x = path->goal_x[0];

        rule_set_judge_rule(&world, &population, RULE_GATHER_HOME);
        TEST_CHECK_S32(path->goal_x[0], goal_x);
    }

    // Scavenge: only the judge's nation changes.
    rule_set_judge_rule(&world, &population, RULE_SCAVENGE);
    TEST_CHECK_S32(rule_get_judge_rule(&population), RULE_SCAVENGE);

    for (row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        TEST_CHECK_S32(population.nation_rule[row], row == judge_nation ? RULE_SCAVENGE : RULE_GATHER_HOME);
    }

    for (step = 0; step < 9000; ++step)
    {
        action_update(&action, &world, &population);

        for (row = 0; row < tasks->row_count; ++row)
        {
            const s32 actor_row = actor_table_find_row(actor, tasks->actor_id[row]);
            const s32 cell_x = (s32)f32_floor(actor->position[AXIS_X][actor_row]);
            const s32 cell_y = (s32)f32_floor(actor->position[AXIS_Y][actor_row]);
            const s32 actor_floor = world_get_floor((s32)f32_floor(actor->position[AXIS_Z][actor_row]));

            if (actor->nation_type[actor_row] != judge_nation)
            {
                too_deep_count += actor_floor != ROOF_FLOOR_NUMBER;
                continue;
            }

            if (tasks->task_count[row] > 0)
            {
                ++task_seen[tasks->type[row * TASK_CAPACITY]];
            }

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
    TEST_CHECK(task_seen[TASK_TYPE_STASH_BLOCK] > 0);

    // Every block that left the floor is in the temple or held, and no
    // other place gained or lost any.
    for (row = 0; row < actor->row_count; ++row)
    {
        carried += actor->held_block[row] != BLOCK_TYPE_NONE;
    }

    {
        const s32 floor_servers = test_navigation_count_servers(&world, 0, 0, floor_z, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, floor_z + FLOOR_SIZE_Z);
        const s32 temple_servers = test_navigation_count_servers(&world, temple.min.x, temple.min.y, ROOF_Z, temple.max.x, temple.max.y, ROOF_Z + FLOOR_SIZE_Z);
        const s32 other_servers = test_navigation_count_servers(&world, 0, 0, ROOF_Z, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, ROOF_Z + FLOOR_SIZE_Z) - temple_servers;

        temple_servers_after = temple_servers;

        TEST_CHECK(temple_servers > 0);
        TEST_CHECK_S32(floor_servers_before - floor_servers, temple_servers + carried);
        TEST_CHECK_S32(other_servers, other_servers_before);
        TEST_CHECK_S32(test_navigation_count_servers(&world, 0, 0, 0, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, floor_z), lower_servers_before);
    }

    // The edits kept the masks exactly as a full recomputation finds them, and
    // told the renderer which sectors changed.
    memcpy(mask_copy, world.cell.direction_mask, sizeof(mask_copy));
    world_calculate_direction_masks(&world);
    TEST_CHECK(memcmp(mask_copy, world.cell.direction_mask, sizeof(mask_copy)) == 0);
    TEST_CHECK(world.sector_dirty[world_cell_coordinate_to_sector_index(home.x, home.y)]);

    // Items went down only on stash spots, in piles of one block type no higher
    // than the limit. Every spot of every temple is a clear, separate column.
    {
        s32 stray_count = temple_servers_after;
        s32 pile_count = 0;
        s32 spot;

        for (spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
        {
            s32 x;
            s32 y;
            s32 nation;
            const int is_usable = scavenge_get_stash_spot(judge_nation, spot, &x, &y);
            const s32 pile = test_navigation_count_servers(&world, x, y, ROOF_Z + 1, x + 1, y + 1, ROOF_Z + FLOOR_SIZE_Z - 1);

            stray_count -= pile;

            TEST_CHECK(x >= temple.min.x && x < temple.max.x);
            TEST_CHECK(y >= temple.min.y && y < temple.max.y);
            TEST_CHECK(pile <= STASH_HEIGHT_MAX);
            TEST_CHECK(is_usable || pile == 0);

            if (pile > 0)
            {
                const BlockType bottom = world_get_block_type(&world, x, y, ROOF_Z + 1);
                s32 level;

                ++pile_count;

                for (level = 0; level < pile; ++level)
                {
                    TEST_CHECK_S32(world_get_block_type(&world, x, y, ROOF_Z + 1 + level), bottom);
                }

                // The stash fills from the back: with few piles so far, they
                // are all in the back row.
                TEST_CHECK(spot < STASH_COLUMN_COUNT);
            }

            for (nation = 0; nation < NATION_TYPE_COUNT; ++nation)
            {
                const IBounds2 own = nation_get_temple_bounds((NationType)nation);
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

        // Stacking kept the number of piles far below the number of blocks.
        TEST_CHECK(pile_count > 0);
        TEST_CHECK(pile_count <= temple_servers_after);
        TEST_CHECK_S32(stray_count, 0);
    }

    TEST_CHECK(path->row_count <= TEST_NAVIGATION_RULE_ROWS);

    for (row = 0; row < path->row_count; ++row)
    {
        other_goal[row] = path->goal_x[row] + WORLD_SIZE_IN_CELLS * path->goal_y[row];
    }

    // Gather Home: everyone in the judge's nation with empty hands has a new goal
    // at once, and nobody else does.
    rule_set_judge_rule(&world, &population, RULE_GATHER_HOME);

    for (row = 0; row < path->row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, path->actor_id[row]);

        if (actor->nation_type[actor_row] == judge_nation && actor->held_block[actor_row] != BLOCK_TYPE_NONE)
        {
            TEST_CHECK(test_navigation_find_stash_task(tasks, row) != TABLE_ROW_NONE);
        }
        else if (actor->nation_type[actor_row] == judge_nation)
        {
            TEST_CHECK(s32_max(path->goal_x[row], home.x) - s32_min(path->goal_x[row], home.x) <= NATION_WANDER_RADIUS);
            TEST_CHECK(s32_max(path->goal_y[row], home.y) - s32_min(path->goal_y[row], home.y) <= NATION_WANDER_RADIUS);
            TEST_CHECK_S32(path->goal_floor[row], world_get_floor(home.z));
        }
        else
        {
            TEST_CHECK_S32(path->goal_x[row] + WORLD_SIZE_IN_CELLS * path->goal_y[row], other_goal[row]);
        }
    }

    for (step = 0; step < 6000; ++step)
    {
        action_update(&action, &world, &population);
    }

    for (row = 0; row < path->row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, path->actor_id[row]);

        if (actor->nation_type[actor_row] == judge_nation)
        {
            const f32 slack = (f32)NATION_WANDER_RADIUS + 1.5f;

            TEST_CHECK_S32(world_get_floor((s32)f32_floor(actor->position[AXIS_Z][actor_row])), world_get_floor(home.z));
            moved_away += f32_abs(actor->position[AXIS_X][actor_row] - (f32)home.x) > slack;
            moved_away += f32_abs(actor->position[AXIS_Y][actor_row] - (f32)home.y) > slack;
        }
    }

    TEST_CHECK_S32(moved_away, 0);

    population_quit(&population);
    world_quit(&world);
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
    test_navigation_wander(world);
    test_navigation_held_block();
    test_navigation_rules();
    test_navigation_stash_choice();
    test_navigation_interrupts();
}
