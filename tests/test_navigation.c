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
#include "app/collect.h"
#include "app/held_block.h"
#include "app/item.h"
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
        const s32 *area_rows = area_floor_index_get_rows(&world->area_floor_index, &world->area, *floor_number, &area_count);
        IBounds2 bounds = area_table_get_bounds(&world->area, area_rows[random_uniform_s32(random, 0, area_count - 1)]);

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
    static s32 parent[2048];
    const AreaTable *area = &world->area;
    const LinkTable *link = &world->link;
    s32 vertical_count = 0;

    TEST_CHECK(area->row_count < 2048);

    s32 floor_number;
    for (floor_number = 0; floor_number <= ROOF_FLOOR_NUMBER; ++floor_number)
    {
        // The ladder is no block: the column is open through every floor above the
        // base, whose solid floor is what stops a climb at the bottom.
        TEST_CHECK(world_is_solid(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, world_get_height(floor_number)) == (floor_number == 0));
        TEST_CHECK(world_is_ladder(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, world_get_height(floor_number) + 1));
        TEST_CHECK(world_is_standable(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, floor_number));
        TEST_CHECK(world_is_standable(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y - 1, floor_number));
    }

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

    TEST_CHECK_S32(vertical_count, ROOF_FLOOR_NUMBER);

    // One ladder along the whole stretch of all the links, reaching above the roof.
    TEST_CHECK_S32(world->ladder.row_count, 1);
    TEST_CHECK_S32(world->ladder.x[0], ELEVATOR_LINK_X);
    TEST_CHECK_S32(world->ladder.y[0], ELEVATOR_LINK_Y);
    TEST_CHECK_S32(world->ladder.z_min[0], world_get_height(0) + 1);
    TEST_CHECK_S32(world->ladder.z_max[0], ROOF_Z + 1 + WALK_CLEARANCE_Z);
    TEST_CHECK(!world_is_ladder(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, world_get_height(0)));
    TEST_CHECK(!world_is_ladder(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, ROOF_Z + 1 + WALK_CLEARANCE_Z));
    TEST_CHECK(!world_is_ladder(world, ELEVATOR_LINK_X + 1, ELEVATOR_LINK_Y, ROOF_Z));

    for (floor_number = world_get_height(0) + 1; floor_number < ROOF_Z + 1 + WALK_CLEARANCE_Z; ++floor_number)
    {
        TEST_CHECK(world_is_ladder(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, floor_number));
        TEST_CHECK(!world_is_solid(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, floor_number));
    }

    for (s32 removed = -1; removed < link->row_count; ++removed)
    {
        s32 component_count = 0;

        if (removed >= 0 && link->link_type[removed] != LINK_TYPE_VERTICAL)
        {
            continue;
        }

        for (s32 row = 0; row < area->row_count; ++row)
        {
            parent[row] = row;
        }

        for (s32 row = 0; row < link->row_count; ++row)
        {
            if (row != removed)
            {
                const s32 first = test_navigation_find_root(parent, area_table_find_row(area, link->area_1_id[row]));
                const s32 second = test_navigation_find_root(parent, area_table_find_row(area, link->area_2_id[row]));

                parent[first] = second;
            }
        }

        for (s32 row = 0; row < area->row_count; ++row)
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
test_navigation_search(const World *world)
{
    static Population population;
    const s32 rim_y = ELEVATOR_LINK_Y - 1;
    const s32 far_x = TOWER_BORDER + 3;
    const s32 far_y = WORLD_CENTER_S32;
    s32 vertical_count = 0;
    s32 previous_floor = 0;

    memset(&population, 0, sizeof(population));
    random_seed(&population.random, POPULATION_SEED);

    s32 actor_id = test_navigation_add_agent(&population, far_x, far_y, 0);

    // Floor 0 to the roof.
    navigation_request(&population, actor_id, ELEVATOR_LINK_X, rim_y, ROOF_FLOOR_NUMBER);
    navigation_update(world, &population, NAVIGATION_EXPANSION_BUDGET);

    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_READY);
    TEST_CHECK(population.path.corridor_count[0] > ROOF_FLOOR_NUMBER);

    for (s32 index = 0; index < population.path.corridor_count[0]; ++index)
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

    for (s32 index = 0; index < population.path.corridor_count[0]; ++index)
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
test_navigation_waypoints(const World *world)
{
    static Population population;
    static Debug debug;
    const PathTable *path = &population.path;
    const s32 lane_x = TOWER_BORDER + 54;
    s32 door_count = 0;
    s32 climb_count = 0;

    memset(&population, 0, sizeof(population));
    memset(&debug, 0, sizeof(debug));
    random_seed(&population.random, POPULATION_SEED);

    // A long open line across the roof, through several areas.
    s32 actor_id = test_navigation_add_agent(&population, lane_x, TOWER_BORDER + 44, ROOF_FLOOR_NUMBER);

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

    for (s32 index = 0; index < path->corridor_count[0]; ++index)
    {
        const s32 link_row = link_table_find_row(&world->link, path->corridor_link_id[index]);
        const s32 area_1 = area_table_find_row(&world->area, world->link.area_1_id[link_row]);
        const s32 area_2 = area_table_find_row(&world->area, world->link.area_2_id[link_row]);

        door_count += world->link.link_type[link_row] == LINK_TYPE_WALK &&
            (world->area.area_type[area_1] == AREA_TYPE_ROOM || world->area.area_type[area_2] == AREA_TYPE_ROOM);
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

    memset(&population, 0, sizeof(population));
    random_seed(&population.random, POPULATION_SEED);
    action_init(&action);

    s32 actor_id = test_navigation_add_agent(&population, ELEVATOR_LINK_X, rim_y, ROOF_FLOOR_NUMBER);

    navigation_request(&population, actor_id, ELEVATOR_LINK_X, rim_y, 0);

    for (s32 step = 0; step < 2000 && population.path.status[0] != PATH_STATUS_IDLE; ++step)
    {
        action_update(&action, world, &population);

        kinematic_steps += actor->is_kinematic[0];

        if (actor->is_kinematic[0])
        {
            TEST_CHECK_F32(actor->position[AXIS_X][0], (f32)ELEVATOR_LINK_X + 0.5f, 0.0f);
            TEST_CHECK_F32(actor->position[AXIS_Y][0], (f32)ELEVATOR_LINK_Y + 0.5f, 0.0f);

            // Never faster than it walks, and only rounding to whole steps slower.
            if (was_kinematic)
            {
                const f32 climbed = previous_z - actor->position[AXIS_Z][0];

                TEST_CHECK(climbed <= TEST_NAVIGATION_SPEED * FIXED_FRAME_TIME_32 + 1e-3f);
                TEST_CHECK(climbed >= 0.95f * TEST_NAVIGATION_SPEED * FIXED_FRAME_TIME_32);
            }
        }

        was_kinematic = actor->is_kinematic[0];
        previous_z = actor->position[AXIS_Z][0];
    }

    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_IDLE);
    TEST_CHECK_S32(kinematic_steps, ROOF_FLOOR_NUMBER * (s32)f32_ceil((f32)FLOOR_SIZE_Z / (TEST_NAVIGATION_SPEED * FIXED_FRAME_TIME_32)));
    TEST_CHECK_S32(world_get_floor((s32)f32_floor(actor->position[AXIS_Z][0])), 0);
    TEST_CHECK_F32(actor->position[AXIS_X][0], (f32)ELEVATOR_LINK_X + 0.5f, 0.06f);
    TEST_CHECK_F32(actor->position[AXIS_Y][0], (f32)rim_y + 0.5f, 0.06f);

    // Interrupt the way back up during the first floor change.
    navigation_request(&population, actor_id, ELEVATOR_LINK_X, rim_y, ROOF_FLOOR_NUMBER);

    for (s32 step = 0; step < 2000 && !actor->is_kinematic[0]; ++step)
    {
        action_update(&action, world, &population);
    }

    TEST_CHECK(actor->is_kinematic[0]);

    navigation_request(&population, actor_id, ELEVATOR_LINK_X, rim_y, 2);

    for (s32 step = 0; step < 2000 && population.path.status[0] != PATH_STATUS_IDLE; ++step)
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

    memset(&population, 0, sizeof(population));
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

    for (s32 row = 0; row < path->row_count; ++row)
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
test_navigation_run_scenario(World *world)
{
    static Population population;
    static Action action;
    u64 hash = test_hash_begin();

    memset(&population, 0, sizeof(population));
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
    population_init(&population);
    action_init(&action);

    TEST_CHECK_S32(path->row_count, population.tasks.row_count);

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        actor->move_speed[row] = TEST_NAVIGATION_SPEED;
    }

    for (s32 step = 0; step < 6000; ++step)
    {
        action_update(&action, world, &population);

        for (s32 row = 0; row < path->row_count; ++row)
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

    s32 finished_seen = path->finished_count;

    for (s32 step = 0; step < 2000; ++step)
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

    memset(&world, 0, sizeof(world));
    ActorTable actor;
    memset(&actor, 0, sizeof(actor));
    ActorRecord record;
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
    Vec3 center = held_block_get_center(&actor, 0);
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
    population_init(&population);
    action_init(&action);

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        actor->move_speed[row] = TEST_NAVIGATION_SPEED;
    }

    // Settle everyone on the ground first.
    for (s32 step = 0; step < 60; ++step)
    {
        action_update(&action, &world, &population);
    }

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
        for (s32 step = 0; step < 2000; ++step)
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
        for (s32 step = 0; step < 2000 && actor->held_block[agent_actor_row] != BLOCK_TYPE_NONE; ++step)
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

        for (s32 step = 0; step < 2000 && actor->held_block[agent_actor_row] != BLOCK_TYPE_NONE; ++step)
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

    memset(&population, 0, sizeof(population));
    random_seed(&population.random, POPULATION_SEED);
    action_init(&action);

    s32 actor_id = test_navigation_add_agent(&population, ELEVATOR_LINK_X, rim_y, ROOF_FLOOR_NUMBER);

    // Settle on the rim first.
    for (s32 step = 0; step < 60; ++step)
    {
        action_update(&action, world, &population);
    }

    f32 height = actor->position[AXIS_Z][0];

    TEST_CHECK_F32(height - actor->collider_radius[AXIS_Z][0], standing_z, 0.01f);

    navigation_request(&population, actor_id, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, ROOF_FLOOR_NUMBER);

    for (s32 step = 0; step < 600 && population.path.status[0] != PATH_STATUS_IDLE; ++step)
    {
        action_update(&action, world, &population);

        TEST_CHECK_F32(actor->position[AXIS_Z][0], height, 0.01f);
    }

    TEST_CHECK_S32(population.path.status[0], PATH_STATUS_IDLE);
    TEST_CHECK_F32(actor->position[AXIS_X][0], (f32)ELEVATOR_LINK_X + 0.5f, 0.06f);
    TEST_CHECK_F32(actor->position[AXIS_Y][0], (f32)ELEVATOR_LINK_Y + 0.5f, 0.06f);
    TEST_CHECK(!world_is_solid(world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y, ROOF_Z));

    // There is nothing under it, and it stays right where it is.
    for (s32 step = 0; step < 300; ++step)
    {
        action_update(&action, world, &population);

        TEST_CHECK_F32(actor->position[AXIS_Z][0], height, 0.01f);
    }

    // On the rim, far enough back for a shot to reach it and facing it, no shot of
    // the fan ends on it.
    actor->position[AXIS_X][0] = (f32)ELEVATOR_LINK_X + 0.5f;
    actor->position[AXIS_Y][0] = (f32)(rim_y - 2) + 0.5f;
    actor->movement_yaw[0] = 90.0f;

    for (s32 attempt = 0; attempt < 200; ++attempt)
    {
        if (scavenge_wander(world, &population, actor_id, 0, ROOF_FLOOR_NUMBER, 0, 0, SCAVENGE_LIMIT_NONE))
        {
            TEST_CHECK(!world_is_ladder(world, population.path.goal_x[0], population.path.goal_y[0], ROOF_Z + 1));
        }
    }

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_scavenge_floors
// Purpose:  Checks where the plan of Scavenge Resources sends an agent. From the
//           roof, or from below the floors it scavenges, it goes to one of them,
//           and over many plans to each. Already on one, it stays there.
// Params:   none
// Returns:  nothing
// Reads:    RULE_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_scavenge_floors(void)
{
    static Population population;
    TaskTable *tasks = &population.tasks;

    memset(&population, 0, sizeof(population));
    random_seed(&population.random, POPULATION_SEED);

    TEST_CHECK_S32(SCAVENGE_FLOOR_RANGE, 2);

    task_table_insert(tasks, test_navigation_add_agent(&population, ELEVATOR_LINK_X, ELEVATOR_LINK_Y - 1, ROOF_FLOOR_NUMBER));

    s32 seen[2];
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
            TEST_CHECK(floor_number >= ROOF_FLOOR_NUMBER - 2 && floor_number <= ROOF_FLOOR_NUMBER - 1);
            TEST_CHECK_S32(tasks->task_count[0], floor_number == start ? 1 : 2);

            ++seen[ROOF_FLOOR_NUMBER - 1 - floor_number];
        }

        if (start == ROOF_FLOOR_NUMBER - 1)
        {
            TEST_CHECK_S32(seen[0], 100);
        }
        else if (start == ROOF_FLOOR_NUMBER - 2)
        {
            TEST_CHECK_S32(seen[1], 100);
        }
        else
        {
            TEST_CHECK(seen[0] > 0);
            TEST_CHECK(seen[1] > 0);
        }
    }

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
                if (x == center_x - ring || x == center_x + ring || y == center_y - ring || y == center_y + ring)
                {
                    world_edit_block(world, x, y, z, block_type);
                }
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Function: test_navigation_gather_wander
// Purpose:  Checks that wandering under Gather Home uses the agent's view. Every
//           goal is walkable, in the forward fan with a clear line to it and near
//           home. An agent away from home walks straight back, and one walled in
//           turns around and then goes idle until a new rule is given.
// Params:   world - the generated world; left as it was found
// Returns:  nothing
// Reads:    RULE_TABLE, WORK_TABLE, NATION_DIRECTION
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

    population_init(&population);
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

    for (s32 step = 0; step < TEST_NAVIGATION_STEP_LIMIT && legs_seen < 20; ++step)
    {
        const f32 from_x = actor->position[AXIS_X][actor_row];
        const f32 from_y = actor->position[AXIS_Y][actor_row];
        const f32 from_yaw = actor->movement_yaw[actor_row];
        const s32 goal_x = population.path.goal_x[path_row];
        const s32 goal_y = population.path.goal_y[path_row];

        action_update(&action, world, &population);

        wander_seen += tasks->task_count[row] > 0 && tasks->type[offset] == TASK_TYPE_WANDER;

        if (population.path.goal_x[path_row] != goal_x || population.path.goal_y[path_row] != goal_y)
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
            TEST_CHECK(scavenge_line_of_sight(world, ROOF_FLOOR_NUMBER, from_x, from_y, new_x, new_y));
            TEST_CHECK(new_x >= home.x - NATION_WANDER_RADIUS && new_x <= home.x + NATION_WANDER_RADIUS);
            TEST_CHECK(new_y >= home.y - NATION_WANDER_RADIUS && new_y <= home.y + NATION_WANDER_RADIUS);

            ++legs_seen;
        }
    }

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

    for (s32 step = 0; step < 120 && tasks->type[offset] != TASK_TYPE_IDLE; ++step)
    {
        action_update(&action, world, &population);
    }

    TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_IDLE);

    test_navigation_set_ring(world, home.x + 3, home.y + 2, 1, BLOCK_TYPE_NONE);

    // A new rule ends the idling.
    rule_set_nation_rule(world, &population, actor->nation_type[actor_row], RULE_SCAVENGE);
    TEST_CHECK(tasks->type[offset] != TASK_TYPE_IDLE);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_navigation_items
// Purpose:  Checks items in a running world. Scattering is deterministic, off the
//           block grid and lands every item on walkable ground an agent can
//           reach, away from the stash spots. Under Collect Items the judge's
//           agents, and no others, fill their inventories from the roof and go
//           home, while blocks and held blocks stay out of it: not one cell
//           changes. Every item stays accounted for. An agent holding a block
//           keeps it and collects anyway, one elsewhere in the tower comes back up
//           to the roof, and agents compete: several go for one item, the first
//           takes it and the others give up at once.
// Params:   none
// Returns:  nothing
// Reads:    RULE_TABLE, WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_navigation_items(void)
{
    static World world;
    static Population population;
    static Action action;
    ItemTable *items = &world.item;
    InventoryTable *inventory = &population.inventory;
    ActorTable *actor = &population.actor;
    TaskTable *tasks = &population.tasks;
    const f32 item_z = (f32)(ROOF_Z + 1);
    s32 off_center_count = 0;
    s32 judge_agent_count = 0;
    s32 task_row = TABLE_ROW_NONE;
    s32 full_count = 0;
    s32 other_item_count = 0;
    s32 held_count = 0;
    s32 carried_count = 0;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    s32 type_seen[ITEM_TYPE_COUNT];
    memset(type_seen, 0, sizeof(type_seen));

    world_init(&world);

    // World generation alone scatters nothing, and neither does spawning.
    TEST_CHECK_S32(items->row_count, 0);

    item_scatter(&world);

    TEST_CHECK_S32(items->row_count, ITEM_SCATTER_COUNT);

    f32 first_x[8];
    s32 row;
    f32 first_y[8];
    for (row = 0; row < 8; ++row)
    {
        first_x[row] = items->position[AXIS_X][row];
        first_y[row] = items->position[AXIS_Y][row];
    }

    // The same seed gives the same items.
    item_table_free(items);
    item_scatter(&world);

    TEST_CHECK_S32(items->row_count, ITEM_SCATTER_COUNT);

    for (row = 0; row < 8; ++row)
    {
        TEST_CHECK_F32(items->position[AXIS_X][row], first_x[row], 0.0f);
        TEST_CHECK_F32(items->position[AXIS_Y][row], first_y[row], 0.0f);
    }

    for (row = 0; row < items->row_count; ++row)
    {
        const Item *item = &items->item[row];

        const f32 item_x = items->position[AXIS_X][row];
        const f32 item_y = items->position[AXIS_Y][row];
        const s32 cell_x = (s32)f32_floor(item_x);
        const s32 cell_y = (s32)f32_floor(item_y);

        TEST_CHECK_F32(items->position[AXIS_Z][row], item_z, 0.0f);
        TEST_CHECK(world_is_standable(&world, cell_x, cell_y, ROOF_FLOOR_NUMBER));
        TEST_CHECK(world_is_solid(&world, cell_x, cell_y, ROOF_Z));
        TEST_CHECK(!world_is_ladder(&world, cell_x, cell_y, ROOF_Z + 1));

        // Items are not snapped to the middle of a cell.
        off_center_count += f32_abs(item_x - (f32)cell_x - 0.5f) > 0.01f;
        TEST_CHECK_F32(item->amount, 1.0f, 0.0f);
        TEST_CHECK_F32(item->quality, 1.0f, 0.0f);
        TEST_CHECK(item->name == ITEM_DISPLAY_NAME[item->type]);
        TEST_CHECK(item->description == ITEM_DESCRIPTION[item->type]);

        ++type_seen[item->type];

        for (s32 other = 0; other < row; ++other)
        {
            // Footprints never overlap, which still lets two items share a cell.
            TEST_CHECK(f32_abs(items->position[AXIS_X][other] - item_x) >= 2.0f * ITEM_FOOTPRINT_RADIUS || f32_abs(items->position[AXIS_Y][other] - item_y) >= 2.0f * ITEM_FOOTPRINT_RADIUS);
        }

        for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
        {
            for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
            {
                s32 x;
                s32 y;
                if (scavenge_get_stash_spot((NationType)nation, spot, &x, &y))
                {
                    TEST_CHECK(x != cell_x || y != cell_y);
                }
            }
        }
    }

    TEST_CHECK(off_center_count > ITEM_SCATTER_COUNT / 2);

    // Every usable type is scattered, and equipment never is.
    for (row = 0; row < ITEM_TYPE_COUNT; ++row)
    {
        TEST_CHECK_S32(type_seen[row] > 0, ITEM_CATEGORY[row] == ITEM_CATEGORY_USABLE);
    }

    population_init(&population);
    action_init(&action);

    NationType judge_nation = actor->nation_type[actor_table_find_row(actor, population.judge_id)];

    // Every actor has an inventory, and they start empty.
    TEST_CHECK_S32(inventory->row_count, actor->row_count);
    TEST_CHECK(inventory_table_find_row(inventory, population.judge_id) != TABLE_ROW_NONE);

    for (row = 0; row < inventory->row_count; ++row)
    {
        TEST_CHECK_S32(inventory->item_count[row], 0);
        TEST_CHECK_S32(inventory->actor_id[row], actor->actor_id[row]);
    }

    for (row = 0; row < actor->row_count; ++row)
    {
        actor->move_speed[row] = TEST_NAVIGATION_SPEED;
    }

    s32 step;
    for (step = 0; step < 100; ++step)
    {
        action_update(&action, &world, &population);
    }

    s32 actor_row;
    for (row = 0; row < tasks->row_count; ++row)
    {
        actor_row = actor_table_find_row(actor, tasks->actor_id[row]);

        if (actor->nation_type[actor_row] == judge_nation)
        {
            ++judge_agent_count;

            if (task_row == TABLE_ROW_NONE)
            {
                task_row = row;
            }
        }
    }

    TEST_CHECK(task_row != TABLE_ROW_NONE);

    // Every item can be walked to. A route to each one is searched for in turn.
    for (row = 0; row < items->row_count; ++row)
    {
        const s32 path_row = path_table_find_row(&population.path, tasks->actor_id[task_row]);

        navigation_request(&population, tasks->actor_id[task_row], (s32)f32_floor(items->position[AXIS_X][row]), (s32)f32_floor(items->position[AXIS_Y][row]), ROOF_FLOOR_NUMBER);

        for (s32 search = 0; search < 200 && population.path.status[path_row] == PATH_STATUS_PENDING; ++search)
        {
            navigation_update(&world, &population, NAVIGATION_EXPANSION_BUDGET);
        }

        TEST_CHECK(population.path.status[path_row] == PATH_STATUS_READY || population.path.status[path_row] == PATH_STATUS_IDLE);
    }

    u64 blocks_before = test_hash_bytes(test_hash_begin(), world.cell.block_type, sizeof(BlockType) * (size_t)WORLD_VOLUME_IN_CELLS);

    rule_set_judge_rule(&world, &population, RULE_COLLECT_ITEMS);

    TEST_CHECK_S32(rule_get_judge_rule(&population), RULE_COLLECT_ITEMS);
    TEST_CHECK(strcmp(RULE_TABLE[RULE_COLLECT_ITEMS].name, "Collect Items") == 0);

    for (step = 0; step < TEST_NAVIGATION_STEP_LIMIT && full_count < judge_agent_count; ++step)
    {
        action_update(&action, &world, &population);

        full_count = 0;

        for (row = 0; row < inventory->row_count; ++row)
        {
            actor_row = actor_table_find_row(actor, inventory->actor_id[row]);

            TEST_CHECK(inventory->item_count[row] <= INVENTORY_CAPACITY);

            held_count += actor->held_block[actor_row] != BLOCK_TYPE_NONE;

            if (actor->nation_type[actor_row] == judge_nation)
            {
                full_count += inventory->item_count[row] == INVENTORY_CAPACITY;
            }
            else
            {
                other_item_count += inventory->item_count[row];
            }
        }
    }

    TEST_CHECK_S32(full_count, judge_agent_count);
    TEST_CHECK_S32(other_item_count, 0);
    TEST_CHECK_S32(held_count, 0);

    // Keep going: nobody exceeds capacity, and a full agent goes home.
    for (step = 0; step < 600; ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_S32(items->row_count, ITEM_SCATTER_COUNT - judge_agent_count * INVENTORY_CAPACITY);
    TEST_CHECK(test_hash_bytes(test_hash_begin(), world.cell.block_type, sizeof(BlockType) * (size_t)WORLD_VOLUME_IN_CELLS) == blocks_before);

    s32 type_after[ITEM_TYPE_COUNT];
    // Every item is still somewhere, as what it was: none lost, none duplicated.
    memset(type_after, 0, sizeof(type_after));

    for (row = 0; row < items->row_count; ++row)
    {
        ++type_after[items->item[row].type];
    }

    for (row = 0; row < inventory->row_count; ++row)
    {
        carried_count += inventory->item_count[row];

        for (s32 index = 0; index < inventory->item_count[row]; ++index)
        {
            ++type_after[inventory->item[row * INVENTORY_CAPACITY + index].type];
        }
    }

    TEST_CHECK_S32(carried_count, judge_agent_count * INVENTORY_CAPACITY);

    for (row = 0; row < ITEM_TYPE_COUNT; ++row)
    {
        TEST_CHECK_S32(type_after[row], type_seen[row]);
    }

    actor_row = actor_table_find_row(actor, tasks->actor_id[task_row]);
    s32 offset = task_row * TASK_CAPACITY;

    // With a full inventory it follows the plan of Gather Home: a walk back or a leg of
    // wandering with a pause to follow, or that pause.
    TEST_CHECK(tasks->task_count[task_row] > 0);
    TEST_CHECK(
        tasks->type[offset] == TASK_TYPE_PAUSE ||
        ((tasks->type[offset] == TASK_TYPE_WALK || tasks->type[offset] == TASK_TYPE_WANDER) && tasks->type[offset + 1] == TASK_TYPE_PAUSE)
    );

    // With room again and a block in its hands, the agent keeps the block and goes
    // straight back to collecting: no trip home, and nothing placed anywhere.
    inventory->item_count[inventory_table_find_row(inventory, tasks->actor_id[task_row])] = 1;
    actor->held_block[actor_row] = BLOCK_TYPE_SERVER1;
    tasks->task_count[task_row] = 0;

    action_update(&action, &world, &population);

    TEST_CHECK(tasks->type[offset] == TASK_TYPE_SEARCH_ITEM || tasks->type[offset] == TASK_TYPE_PICK_UP_ITEM);

    for (step = 0; step < TEST_NAVIGATION_STEP_LIMIT && inventory->item_count[inventory_table_find_row(inventory, tasks->actor_id[task_row])] < INVENTORY_CAPACITY; ++step)
    {
        TEST_CHECK(test_navigation_find_stash_task(tasks, task_row) == TABLE_ROW_NONE);
        TEST_CHECK_S32(actor->held_block[actor_row], BLOCK_TYPE_SERVER1);

        action_update(&action, &world, &population);
    }

    TEST_CHECK_S32(inventory->item_count[inventory_table_find_row(inventory, tasks->actor_id[task_row])], INVENTORY_CAPACITY);
    TEST_CHECK_S32(actor->held_block[actor_row], BLOCK_TYPE_SERVER1);
    TEST_CHECK(test_hash_bytes(test_hash_begin(), world.cell.block_type, sizeof(BlockType) * (size_t)WORLD_VOLUME_IN_CELLS) == blocks_before);

    actor->held_block[actor_row] = BLOCK_TYPE_NONE;

    // An agent elsewhere in the tower heads for the roof before it searches, and
    // the cell it heads for is real ground.
    TEST_CHECK(world_is_standable(&world, ELEVATOR_LINK_X, ELEVATOR_LINK_Y - 1, ROOF_FLOOR_NUMBER));

    {
        const f32 z = actor->position[AXIS_Z][actor_row];

        actor->position[AXIS_Z][actor_row] = (f32)(ROOF_Z - FLOOR_SIZE_Z + 2);
        tasks->task_count[task_row] = 0;

        collect_plan(&population, task_row, actor_row);

        TEST_CHECK_S32(tasks->task_count[task_row], 2);
        TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_WALK);
        TEST_CHECK_S32(tasks->floor_number[offset], ROOF_FLOOR_NUMBER);
        TEST_CHECK_S32(tasks->type[offset + 1], TASK_TYPE_SEARCH_ITEM);

        actor->position[AXIS_Z][actor_row] = z;
        tasks->task_count[task_row] = 0;

        collect_plan(&population, task_row, actor_row);

        TEST_CHECK_S32(tasks->task_count[task_row], 1);
        TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_SEARCH_ITEM);
    }

    // Competition: with one item left, every empty agent that sees it goes for it,
    // nobody is turned away by the others, and it has exactly one winner.
    {
        const s32 contest_count = 4;
        s32 winner = TABLE_ROW_NONE;
        s32 found = 0;

        s32 contestants[4];
        for (row = 0; row < tasks->row_count && found < contest_count; ++row)
        {
            actor_row = actor_table_find_row(actor, tasks->actor_id[row]);

            if (actor->nation_type[actor_row] == judge_nation)
            {
                contestants[found++] = row;
            }
        }

        TEST_CHECK_S32(found, contest_count);

        // Everyone is on the roof and sees the one item, at different distances.
        while (items->row_count > 0)
        {
            item_table_delete_row(items, items->row_count - 1);
        }

        Item contested = item_make(ITEM_TYPE_FUEL, 0.25f, 1.0f);

        {
            const IVec3 contest_home = nation_get_home(judge_nation);
            const f32 contest_x = (f32)contest_home.x + 0.8f;
            const f32 contest_y = (f32)contest_home.y + 0.2f;

            item_table_insert(items, contested, vec3_make(contest_x, contest_y, item_z));

            for (s32 index = 0; index < contest_count; ++index)
            {
                row = contestants[index];
                actor_row = actor_table_find_row(actor, tasks->actor_id[row]);

                inventory->item_count[inventory_table_find_row(inventory, tasks->actor_id[row])] = 0;
                tasks->task_count[row] = 0;
                actor->position[AXIS_X][actor_row] = contest_x + 2.0f + (f32)index * 2.0f;
                actor->position[AXIS_Y][actor_row] = contest_y;
                actor->movement_yaw[actor_row] = 180.0f;
                actor->rotation_target[AXIS_Z][actor_row] = 180.0f;

                population.path.status[path_table_find_row(&population.path, tasks->actor_id[row])] = PATH_STATUS_IDLE;

                collect_plan(&population, row, actor_row);
            }
        }

        s32 contested_id = items->item_id[0];

        // A few steps are enough for all to look around, and too few to arrive.
        for (step = 0; step < 3; ++step)
        {
            action_update(&action, &world, &population);
        }

        TEST_CHECK_S32(items->row_count, 1);

        // All four are going for the same item at once.
        for (s32 index = 0; index < contest_count; ++index)
        {
            TEST_CHECK_S32(tasks->type[contestants[index] * TASK_CAPACITY], TASK_TYPE_PICK_UP_ITEM);
            TEST_CHECK_S32(tasks->item_id[contestants[index] * TASK_CAPACITY], contested_id);
        }

        for (step = 0; step < 2000 && items->row_count > 0; ++step)
        {
            action_update(&action, &world, &population);
        }

        TEST_CHECK_S32(items->row_count, 0);

        // One step later, every loser has let go of the item and of its route.
        action_update(&action, &world, &population);

        for (s32 index = 0; index < contest_count; ++index)
        {
            const s32 contestant = contestants[index];
            const s32 contestant_offset = contestant * TASK_CAPACITY;
            const s32 contestant_inventory = inventory_table_find_row(inventory, tasks->actor_id[contestant]);

            TEST_CHECK(tasks->task_count[contestant] == 0 || tasks->type[contestant_offset] != TASK_TYPE_PICK_UP_ITEM);

            if (inventory->item_count[contestant_inventory] == 1)
            {
                TEST_CHECK_S32(winner, TABLE_ROW_NONE);
                TEST_CHECK_F32(inventory->item[contestant_inventory * INVENTORY_CAPACITY].amount, 0.25f, 0.0f);

                winner = contestant;
            }
            else
            {
                TEST_CHECK_S32(inventory->item_count[contestant_inventory], 0);
            }
        }

        TEST_CHECK(winner != TABLE_ROW_NONE);

        // Nobody keeps walking to where the item used to be. Everyone goes for a
        // new item, it vanishes, and within one step each has asked for a new
        // route: only a new request can replace the mark left on its goal.
        {
            const IVec3 contest_home = nation_get_home(judge_nation);
            const f32 contest_x = (f32)contest_home.x + 0.8f;
            const f32 contest_y = (f32)contest_home.y + 0.2f;

            item_table_insert(items, contested, vec3_make(contest_x, contest_y, item_z));

            for (s32 index = 0; index < contest_count; ++index)
            {
                row = contestants[index];
                actor_row = actor_table_find_row(actor, tasks->actor_id[row]);

                inventory->item_count[inventory_table_find_row(inventory, tasks->actor_id[row])] = 0;
                tasks->task_count[row] = 0;
                actor->position[AXIS_X][actor_row] = contest_x + 6.0f + (f32)index * 2.0f;
                actor->position[AXIS_Y][actor_row] = contest_y;
                actor->movement_yaw[actor_row] = 180.0f;
                actor->rotation_target[AXIS_Z][actor_row] = 180.0f;

                population.path.status[path_table_find_row(&population.path, tasks->actor_id[row])] = PATH_STATUS_IDLE;

                collect_plan(&population, row, actor_row);
            }

            for (step = 0; step < 3; ++step)
            {
                action_update(&action, &world, &population);
            }

            for (s32 index = 0; index < contest_count; ++index)
            {
                row = contestants[index];

                TEST_CHECK_S32(tasks->type[row * TASK_CAPACITY], TASK_TYPE_PICK_UP_ITEM);

                population.path.goal_x[path_table_find_row(&population.path, tasks->actor_id[row])] = TABLE_KEY_NONE;
            }

            item_table_delete_row(items, 0);

            action_update(&action, &world, &population);

            for (s32 index = 0; index < contest_count; ++index)
            {
                row = contestants[index];

                TEST_CHECK(tasks->task_count[row] == 0 || tasks->type[row * TASK_CAPACITY] != TASK_TYPE_PICK_UP_ITEM);
                TEST_CHECK(population.path.goal_x[path_table_find_row(&population.path, tasks->actor_id[row])] != TABLE_KEY_NONE);
            }
        }

        actor_row = actor_table_find_row(actor, tasks->actor_id[task_row]);
    }

    // With nothing in sight, every goal a search chooses is walkable, in the forward
    // fan of where the agent stood and faced when it chose, with a clear line to it.
    {
        const s32 path_row = path_table_find_row(&population.path, tasks->actor_id[task_row]);
        s32 legs_seen = 0;

        TEST_CHECK_S32(items->row_count, 0);

        actor_row = actor_table_find_row(actor, tasks->actor_id[task_row]);
        inventory->item_count[inventory_table_find_row(inventory, tasks->actor_id[task_row])] = 0;
        tasks->task_count[task_row] = 0;
        population.path.status[path_row] = PATH_STATUS_IDLE;

        for (step = 0; step < TEST_NAVIGATION_STEP_LIMIT && legs_seen < 20; ++step)
        {
            const f32 from_x = actor->position[AXIS_X][actor_row];
            const f32 from_y = actor->position[AXIS_Y][actor_row];
            const f32 from_yaw = actor->movement_yaw[actor_row];
            const s32 goal_x = population.path.goal_x[path_row];
            const s32 goal_y = population.path.goal_y[path_row];

            action_update(&action, &world, &population);

            if (population.path.goal_x[path_row] != goal_x || population.path.goal_y[path_row] != goal_y)
            {
                const s32 new_x = population.path.goal_x[path_row];
                const s32 new_y = population.path.goal_y[path_row];
                const f32 dx = (f32)new_x + 0.5f - from_x;
                const f32 dy = (f32)new_y + 0.5f - from_y;
                const f32 yaw = f32_to_degrees(f32_atan2(dy, dx));

                TEST_CHECK(f32_square_root(dx * dx + dy * dy) <= (f32)SCAVENGE_SIGHT_RADIUS + 1.0f);

                // A shot ends somewhere in a cell, so its middle can lie a little
                // outside the fan when the shot is short.
                TEST_CHECK(f32_abs(angle_get_shortest_delta(from_yaw, yaw)) <= VIEW_HALF_ANGLE + 25.0f);
                TEST_CHECK(world_is_standable(&world, new_x, new_y, ROOF_FLOOR_NUMBER));
                TEST_CHECK(scavenge_line_of_sight(&world, ROOF_FLOOR_NUMBER, from_x, from_y, new_x, new_y));

                ++legs_seen;
            }
        }

        TEST_CHECK_S32(legs_seen, 20);
    }

    // What an agent sees has a direction, a range, and stops at walls.
    {
        const s32 path_row = path_table_find_row(&population.path, tasks->actor_id[task_row]);
        const IVec3 ring_home = nation_get_home(judge_nation);
        const s32 center_x = ring_home.x + 3;
        const s32 center_y = ring_home.y + 2;
        const f32 eye_x = (f32)center_x + 0.5f;
        const f32 eye_y = (f32)center_y + 0.5f;
        const f32 saved_x = actor->position[AXIS_X][actor_row];
        const f32 saved_y = actor->position[AXIS_Y][actor_row];

        actor_row = actor_table_find_row(actor, tasks->actor_id[task_row]);

        actor->position[AXIS_X][actor_row] = eye_x;
        actor->position[AXIS_Y][actor_row] = eye_y;
        actor->movement_yaw[actor_row] = 0.0f;
        actor->rotation_target[AXIS_Z][actor_row] = 0.0f;

        TEST_CHECK(scavenge_can_see(&world, actor, actor_row, ROOF_FLOOR_NUMBER, eye_x + 5.0f, eye_y));
        TEST_CHECK(scavenge_can_see(&world, actor, actor_row, ROOF_FLOOR_NUMBER, eye_x + 3.0f, eye_y + 5.0f));
        TEST_CHECK(!scavenge_can_see(&world, actor, actor_row, ROOF_FLOOR_NUMBER, eye_x + 1.0f, eye_y + 5.0f));
        TEST_CHECK(!scavenge_can_see(&world, actor, actor_row, ROOF_FLOOR_NUMBER, eye_x - 5.0f, eye_y));
        TEST_CHECK(!scavenge_can_see(&world, actor, actor_row, ROOF_FLOOR_NUMBER, eye_x + (f32)SCAVENGE_SIGHT_RADIUS + 1.0f, eye_y));

        // Boxed in, it sees nothing beyond the wall and walks nowhere beyond it.
        test_navigation_set_ring(&world, center_x, center_y, 5, BLOCK_TYPE_METAL2);

        TEST_CHECK(scavenge_can_see(&world, actor, actor_row, ROOF_FLOOR_NUMBER, eye_x + 3.0f, eye_y));
        TEST_CHECK(!scavenge_can_see(&world, actor, actor_row, ROOF_FLOOR_NUMBER, eye_x + 7.0f, eye_y));

        for (s32 attempt = 0; attempt < 100; ++attempt)
        {
            TEST_CHECK(scavenge_wander(&world, &population, tasks->actor_id[task_row], actor_row, ROOF_FLOOR_NUMBER, 0, 0, SCAVENGE_LIMIT_NONE));
            TEST_CHECK(population.path.goal_x[path_row] > center_x && population.path.goal_x[path_row] < center_x + 5);
            TEST_CHECK(population.path.goal_y[path_row] > center_y - 5 && population.path.goal_y[path_row] < center_y + 5);
        }

        test_navigation_set_ring(&world, center_x, center_y, 5, BLOCK_TYPE_NONE);

        // A wall ahead with a gap behind: it finds nowhere, turns around, and only
        // then walks, out through the gap.
        test_navigation_set_ring(&world, center_x, center_y, 1, BLOCK_TYPE_METAL2);
        world_edit_block(&world, center_x - 1, center_y, ROOF_Z + 1, BLOCK_TYPE_NONE);
        world_edit_block(&world, center_x - 1, center_y, ROOF_Z + 2, BLOCK_TYPE_NONE);

        tasks->task_count[task_row] = 0;
        population.path.status[path_row] = PATH_STATUS_IDLE;
        population.path.goal_x[path_row] = TABLE_KEY_NONE;

        collect_plan(&population, task_row, actor_row);
        action_update(&action, &world, &population);

        TEST_CHECK_F32(actor->rotation_target[AXIS_Z][actor_row], 180.0f, 0.0f);
        TEST_CHECK_S32(population.path.goal_x[path_row], TABLE_KEY_NONE);
        TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_SEARCH_ITEM);

        for (step = 0; step < 120 && population.path.goal_x[path_row] == TABLE_KEY_NONE; ++step)
        {
            action_update(&action, &world, &population);
        }

        TEST_CHECK(population.path.goal_x[path_row] < center_x - 1 && population.path.goal_x[path_row] != TABLE_KEY_NONE);
        TEST_CHECK(f32_abs(angle_get_shortest_delta(actor->movement_yaw[actor_row], 180.0f)) <= VIEW_TURN_TOLERANCE + 15.0f);

        test_navigation_set_ring(&world, center_x, center_y, 1, BLOCK_TYPE_NONE);

        // Walled in all round: after looking both ways it goes idle, and stays that
        // way, standing still, until a new rule is given.
        actor->position[AXIS_X][actor_row] = eye_x;
        actor->position[AXIS_Y][actor_row] = eye_y;
        actor->movement_yaw[actor_row] = 0.0f;
        actor->rotation_target[AXIS_Z][actor_row] = 0.0f;

        test_navigation_set_ring(&world, center_x, center_y, 1, BLOCK_TYPE_METAL2);

        tasks->task_count[task_row] = 0;
        population.path.status[path_row] = PATH_STATUS_IDLE;

        collect_plan(&population, task_row, actor_row);

        for (step = 0; step < 120 && tasks->type[offset] != TASK_TYPE_IDLE; ++step)
        {
            action_update(&action, &world, &population);
        }

        TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_IDLE);
        TEST_CHECK(step > 2);
        TEST_CHECK_F32(actor->rotation_target[AXIS_Z][actor_row], 180.0f, 0.0f);

        for (step = 0; step < 100; ++step)
        {
            action_update(&action, &world, &population);

            TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_IDLE);
            TEST_CHECK_F32(actor->position[AXIS_X][actor_row], eye_x, 0.01f);
            TEST_CHECK_F32(actor->position[AXIS_Y][actor_row], eye_y, 0.01f);
        }

        test_navigation_set_ring(&world, center_x, center_y, 1, BLOCK_TYPE_NONE);

        TEST_CHECK(!TASK_TABLE[TASK_TYPE_IDLE].finishes_when_interrupted);

        rule_set_judge_rule(&world, &population, RULE_GATHER_HOME);
        TEST_CHECK(tasks->type[offset] != TASK_TYPE_IDLE);
        rule_set_judge_rule(&world, &population, RULE_COLLECT_ITEMS);

        actor->position[AXIS_X][actor_row] = saved_x;
        actor->position[AXIS_Y][actor_row] = saved_y;
        population.path.status[path_row] = PATH_STATUS_IDLE;
    }

    // Collecting gives way to a new rule.
    TEST_CHECK(!TASK_TABLE[TASK_TYPE_SEARCH_ITEM].finishes_when_interrupted);
    TEST_CHECK(!TASK_TABLE[TASK_TYPE_PICK_UP_ITEM].finishes_when_interrupted);

    rule_set_judge_rule(&world, &population, RULE_GATHER_HOME);

    TEST_CHECK_S32(tasks->type[offset], TASK_TYPE_WALK);
    TEST_CHECK_S32(tasks->type[offset + 1], TASK_TYPE_PAUSE);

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
    ActorTable *actor = &population.actor;
    TaskTable *tasks = &population.tasks;
    s32 row = TABLE_ROW_NONE;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));

    world_init(&world);
    population_init(&population);
    action_init(&action);

    NationType nation = actor->nation_type[actor_table_find_row(actor, population.judge_id)];

    for (s32 other = 0; other < actor->row_count; ++other)
    {
        actor->move_speed[other] = TEST_NAVIGATION_SPEED;
    }

    for (s32 other = 0; other < tasks->row_count && row == TABLE_ROW_NONE; ++other)
    {
        if (actor->nation_type[actor_table_find_row(actor, tasks->actor_id[other])] == nation)
        {
            row = other;
        }
    }

    s32 actor_row = actor_table_find_row(actor, tasks->actor_id[row]);
    s32 offset = row * TASK_CAPACITY;

    for (s32 step = 0; step < 60; ++step)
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
    TEST_CHECK(tasks->floor_number[offset] >= ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE && tasks->floor_number[offset] < ROOF_FLOOR_NUMBER);
    TEST_CHECK_S32(tasks->type[offset + 1], TASK_TYPE_SEARCH_RESOURCE);
    TEST_CHECK_S32(population.path.goal_floor[row], tasks->floor_number[offset]);

    // It reaches the floor, finds something and starts working on it.
    for (s32 step = 0; step < 6000 && tasks->type[offset] != TASK_TYPE_GATHER_BLOCK; ++step)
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

    for (s32 step = 0; step < 6000 && actor->held_block[actor_row] == BLOCK_TYPE_NONE; ++step)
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

        for (s32 step = 0; step < 6000 && actor->held_block[actor_row] != BLOCK_TYPE_NONE; ++step)
        {
            action_update(&action, &world, &population);

            pause_while_holding += actor->held_block[actor_row] != BLOCK_TYPE_NONE && tasks->task_count[row] > 0 && tasks->type[offset] == TASK_TYPE_PAUSE;
        }

        TEST_CHECK_S32(actor->held_block[actor_row], BLOCK_TYPE_NONE);
        TEST_CHECK_S32(pause_while_holding, 0);
    }

    // With its hands empty, the next plan is wandering near home: walking back,
    // looking for where to go next, or already pausing if the leg was a short one.
    for (s32 step = 0; step < 10; ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(test_navigation_find_stash_task(tasks, row) == TABLE_ROW_NONE);
    TEST_CHECK(tasks->type[offset] == TASK_TYPE_WALK || tasks->type[offset] == TASK_TYPE_WANDER || tasks->type[offset] == TASK_TYPE_PAUSE);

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

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    s32 task_seen[TASK_TYPE_COUNT];
    memset(task_seen, 0, sizeof(task_seen));

    world_init(&world);
    population_init(&population);
    action_init(&action);

    NationType judge_nation = actor->nation_type[actor_table_find_row(actor, population.judge_id)];
    IBounds2 temple = nation_get_temple_bounds(judge_nation);
    IVec3 home = nation_get_home(judge_nation);

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        actor->move_speed[row] = TEST_NAVIGATION_SPEED;
    }

    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        TEST_CHECK_S32(population.nation_rule[row], RULE_GATHER_HOME);
    }

    TEST_CHECK_S32(rule_get_judge_rule(&population), RULE_GATHER_HOME);
    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_SERVER1), GATHER_COST_SERVER);
    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_SERVER7), GATHER_COST_SERVER);
    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_METAL2), 0);
    TEST_CHECK_S32(block_get_gather_cost(BLOCK_TYPE_NONE), 0);

    s32 floor_servers_before = test_navigation_count_servers(&world, 0, 0, floor_z, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, ROOF_Z);
    s32 temple_servers_before = test_navigation_count_servers(&world, temple.min.x, temple.min.y, ROOF_Z, temple.max.x, temple.max.y, ROOF_Z + FLOOR_SIZE_Z);
    s32 lower_servers_before = test_navigation_count_servers(&world, 0, 0, 0, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, floor_z);
    s32 other_servers_before = test_navigation_count_servers(&world, 0, 0, ROOF_Z, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, ROOF_Z + FLOOR_SIZE_Z) - temple_servers_before;

    TEST_CHECK(floor_servers_before > 0);

    s32 deep_servers_before = test_navigation_count_servers(&world, 0, 0, floor_z, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, floor_z + FLOOR_SIZE_Z);
    s32 upper_servers_before = floor_servers_before - deep_servers_before;

    TEST_CHECK(deep_servers_before > 0);
    TEST_CHECK(upper_servers_before > 0);
    TEST_CHECK_S32(temple_servers_before, 0);

    for (s32 step = 0; step < 100; ++step)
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

    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        TEST_CHECK_S32(population.nation_rule[row], row == judge_nation ? RULE_SCAVENGE : RULE_GATHER_HOME);
    }

    for (s32 step = 0; step < 9000; ++step)
    {
        action_update(&action, &world, &population);

        for (s32 row = 0; row < tasks->row_count; ++row)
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
    for (s32 row = 0; row < actor->row_count; ++row)
    {
        carried += actor->held_block[row] != BLOCK_TYPE_NONE;
    }

    {
        const s32 floor_servers = test_navigation_count_servers(&world, 0, 0, floor_z, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, ROOF_Z);
        const s32 temple_servers = test_navigation_count_servers(&world, temple.min.x, temple.min.y, ROOF_Z, temple.max.x, temple.max.y, ROOF_Z + FLOOR_SIZE_Z);
        const s32 other_servers = test_navigation_count_servers(&world, 0, 0, ROOF_Z, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, ROOF_Z + FLOOR_SIZE_Z) - temple_servers;

        temple_servers_after = temple_servers;

        TEST_CHECK(temple_servers > 0);
        TEST_CHECK_S32(floor_servers_before - floor_servers, temple_servers + carried);

        // Both floors gave up blocks.
        TEST_CHECK(test_navigation_count_servers(&world, 0, 0, floor_z, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, floor_z + FLOOR_SIZE_Z) < deep_servers_before);
        TEST_CHECK(test_navigation_count_servers(&world, 0, 0, floor_z + FLOOR_SIZE_Z, WORLD_SIZE_IN_CELLS, WORLD_SIZE_IN_CELLS, ROOF_Z) < upper_servers_before);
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

        for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
        {
            s32 x;
            s32 y;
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

    s32 other_goal[TEST_NAVIGATION_RULE_ROWS];
    for (s32 row = 0; row < path->row_count; ++row)
    {
        other_goal[row] = path->goal_x[row] + WORLD_SIZE_IN_CELLS * path->goal_y[row];
    }

    // Gather Home: everyone in the judge's nation with empty hands has a new goal
    // at once, and nobody else does.
    rule_set_judge_rule(&world, &population, RULE_GATHER_HOME);

    for (s32 row = 0; row < path->row_count; ++row)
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

    for (s32 step = 0; step < 6000; ++step)
    {
        action_update(&action, &world, &population);
    }

    for (s32 row = 0; row < path->row_count; ++row)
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
    World *world = test_get_world();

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
    test_navigation_scavenge_floors();
    test_navigation_ladder(world);
    test_navigation_gather_wander(world);
    test_navigation_items();
}
