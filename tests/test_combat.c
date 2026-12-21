// ============================================================================
// File:    tests/test_combat.c
// Layer:   test
// Purpose: Tests of the fighting in the tower: the firearms and shields everyone
//          is given, the breaches in the outer walls, the raiders of each floor
//          and the hoverbikes that bring more and take them away, the fights between them and the
//          tribes' agents, the flight of the unarmed, the looting of the dead, and
//          the debug command line's spawning of blocks, stations and units.
// ============================================================================

#include <string.h>

#include "app/action.h"
#include "app/combat.h"
#include "app/debug.h"
#include "app/navigation.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/raider.h"
#include "app/world.h"
#include "test.h"

// ----------------------------------------------------------------------------
// Constants: test lengths
// Purpose:   How long the simulated fights and arrivals of this file run, in
//            simulation steps.
// ----------------------------------------------------------------------------
// Longest a fight between two fighters is given: 60 seconds.
#define TEST_COMBAT_FIGHT_STEPS STEPS_FROM_SECONDS(60)
// How far apart the two fighters of a fight stand, in cells: within the hall that runs
// along the outer wall, inside a breach.
#define TEST_COMBAT_FIGHT_DISTANCE 4
// How long the raiders are watched roaming: 4 minutes.
#define TEST_COMBAT_ROAM_STEPS STEPS_FROM_SECONDS(240)
// Longest a hoverbike is given to bring a raider in, from when one is wanted.
#define TEST_COMBAT_ARRIVAL_STEPS \
    (RAIDER_ARRIVAL_STEPS + \
     HOVERBIKE_FLIGHT_STEPS * 2 + \
     HOVERBIKE_UNLOAD_STEPS + \
     STEPS_FROM_SECONDS(2))
// Longest the turnover test gives the first raiders to stay: 2 minutes.
#define TEST_COMBAT_TURNOVER_STAY_STEPS STEPS_FROM_SECONDS(120)
// How long the turnover test watches: their stays, the walk to a breach and the waves
// that fill the floors back up, 6 minutes in all.
#define TEST_COMBAT_TURNOVER_STEPS STEPS_FROM_SECONDS(360)
// Longest the surplus test gives a floor to send its surplus away: 3 minutes.
#define TEST_COMBAT_SURPLUS_STEPS STEPS_FROM_SECONDS(180)

// ----------------------------------------------------------------------------
// Function: test_combat_start
// Purpose:  Sets up a world and a population for a test, the raiders not yet
//           placed.
// Params:   world      - world to generate
//           population - population to spawn
//           action     - simulation driver to reset
// Returns:  nothing
// Reads:    the code under test
// Writes:   world, population, action
// ----------------------------------------------------------------------------
static void
test_combat_start(World *world,
                  Population *population,
                  Action *action)
{
    memset(world, 0, sizeof(*world));
    memset(population, 0, sizeof(*population));

    world_init(world);
    test_init_population(population);
    action_init(action);

    // Only what each test puts in place fights: every tribe stays at home.
    test_keep_tribes_home(population);
}

// ----------------------------------------------------------------------------
// Function: test_combat_find_agent
// Purpose:  Finds the first living agent of a class.
// Params:   population     - population database
//           specialization - the class
// Returns:  The row of the agent in the actor table, or TABLE_ROW_NONE.
// Reads:    actor.actor_type, actor.specialization, actor.condition
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
test_combat_find_agent(const Population *population,
                       const SpecializationType specialization)
{
    const ActorTable *actor = &population->actor;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (
            (actor->actor_type[row] == ACTOR_TYPE_AGENT) &&
            (actor->specialization[row] == (u8)specialization) &&
            (actor->condition[row] == ACTOR_CONDITION_ALIVE))
        {
            return row;
        }
    }

    return TABLE_ROW_NONE;
}

// ----------------------------------------------------------------------------
// Function: test_combat_place
// Purpose:  Puts an actor down standing in a cell of a floor, facing a heading, with
//           nothing to do but stand there: no route, and for one that steers
//           itself, a task of standing idle.
// Params:   population   - population database
//           row          - row of the actor
//           x            - cell along X
//           y            - cell along Y
//           floor_number - the floor
//           yaw          - heading, in degrees
// Returns:  nothing
// Reads:    actor.collider_radius
// Writes:   actor position, heading and velocity; population.tasks; population.path
// ----------------------------------------------------------------------------
static void
test_combat_place(Population *population,
                  const s32 row,
                  const s32 x,
                  const s32 y,
                  const s32 floor_number,
                  const f32 yaw)
{
    ActorTable *actor = &population->actor;
    const s32 task_row = task_table_find_row(&population->tasks, actor->actor_id[row]);

    actor->position[AXIS_X][row] = (f32)x + 0.5f;
    actor->position[AXIS_Y][row] = (f32)y + 0.5f;
    actor->position[AXIS_Z][row] = (
        (f32)(world_get_height(floor_number) + 1) +
        actor->collider_radius[AXIS_Z][row]
    );
    actor->velocity[AXIS_X][row] = 0.0f;
    actor->velocity[AXIS_Y][row] = 0.0f;
    actor->velocity[AXIS_Z][row] = 0.0f;
    actor->movement_yaw[row] = yaw;
    actor->rotation_target[AXIS_Z][row] = yaw;
    actor->is_kinematic[row] = 0;

    if (task_row != TABLE_ROW_NONE)
    {
        navigation_stop(population, actor->actor_id[row]);

        population->tasks.task_count[task_row] = 0;
        task_table_append(&population->tasks, task_row, TASK_TYPE_IDLE, 0, 0, floor_number, 0);
    }
}

// ----------------------------------------------------------------------------
// Function: test_combat_find_lane
// Purpose:  Finds a straight lane in from a floor's first breach: the cell just
//           inside it and the cell TEST_COMBAT_FIGHT_DISTANCE further in, both
//           standable, with a clear line between them.
// Params:   world        - the world to read
//           floor_number - the floor
//           near_x       - receives the cell inside the breach along X
//           near_y       - the same along Y
//           far_x        - receives the cell further in along X
//           far_y        - the same along Y
//           yaw          - receives the heading from the breach inwards, in degrees
// Returns:  nothing
// Reads:    world.breach
// Writes:   the out parameters
// ----------------------------------------------------------------------------
static void
test_combat_find_lane(const World *world,
                      const s32 floor_number,
                      s32 *near_x,
                      s32 *near_y,
                      s32 *far_x,
                      s32 *far_y,
                      f32 *yaw)
{
    const BreachTable *breach = &world->breach;
    const s32 row = floor_number * BREACHES_PER_FLOOR;
    const s32 *normal = DIRECTION_NORMAL[breach->direction[row]];

    *near_x = breach->x[row];
    *near_y = breach->y[row];
    *far_x = breach->x[row] - normal[AXIS_X] * TEST_COMBAT_FIGHT_DISTANCE;
    *far_y = breach->y[row] - normal[AXIS_Y] * TEST_COMBAT_FIGHT_DISTANCE;
    *yaw = f32_to_degrees(f32_atan2((f32)-normal[AXIS_Y], (f32)-normal[AXIS_X]));
    *yaw = *yaw < 0.0f ? *yaw + 360.0f : *yaw;
}

// ----------------------------------------------------------------------------
// Function: test_combat_gear
// Purpose:  Tests what everyone is given: a shield for every agent and judge, of the
//           tribes' level and fully charged; a firearm for every soldier and for
//           nobody else; a soldier's firearm handed back when it leaves the
//           Military, and issued when it joins; and gear that grows with its level.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_combat_gear(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    const ActorTable *actor = &population.actor;
    s32 soldiers = 0;

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < actor->row_count; ++row)
    {
        const Item *shield = combat_get_worn(&population, row, ITEM_TYPE_SHIELD);
        const Item *firearm = combat_get_worn(&population, row, ITEM_TYPE_FIREARM);
        const int is_soldier = actor->specialization[row] == (u8)SPECIALIZATION_MILITARY;

        TEST_CHECK_S32(actor->condition[row], ACTOR_CONDITION_ALIVE);
        TEST_CHECK(shield != NULL);
        TEST_CHECK_F32(shield != NULL ? shield->amount : 0.0f, 1.0f, 0.0f);
        TEST_CHECK_F32(
            shield != NULL ? shield->strength : 0.0f,
            combat_make_shield(COMBAT_TRIBAL_LEVEL).strength,
            0.0f);
        TEST_CHECK_S32(firearm != NULL, is_soldier);

        soldiers += is_soldier;
    }
    TEST_TALLY_END();

    TEST_CHECK(soldiers > 0);

    // A soldier leaving the Military hands its firearm back, and gets one on joining again.
    const s32 soldier = test_combat_find_agent(&population, SPECIALIZATION_MILITARY);

    population_set_specialization(&population, soldier, SPECIALIZATION_ECONOMIC);
    TEST_CHECK(combat_get_worn(&population, soldier, ITEM_TYPE_FIREARM) == NULL);

    population_set_specialization(&population, soldier, SPECIALIZATION_MILITARY);
    TEST_CHECK(combat_get_worn(&population, soldier, ITEM_TYPE_FIREARM) != NULL);

    // Both are worn where they belong, and grow stronger, truer and tougher with level.
    TEST_CHECK_S32(ITEM_EQUIPMENT_SLOT[ITEM_TYPE_FIREARM], EQUIPMENT_SLOT_HAND);
    TEST_CHECK_S32(ITEM_EQUIPMENT_SLOT[ITEM_TYPE_SHIELD], EQUIPMENT_SLOT_WAIST);

    TEST_TALLY_BEGIN();
    for (s32 level = 1; level < 16; ++level)
    {
        TEST_CHECK(combat_make_firearm(level + 1).strength > combat_make_firearm(level).strength);
        TEST_CHECK(combat_make_firearm(level + 1).quality >= combat_make_firearm(level).quality);
        TEST_CHECK(combat_make_firearm(level).quality <= FIREARM_ACCURACY_MAX);
        TEST_CHECK(combat_make_shield(level + 1).strength > combat_make_shield(level).strength);
    }
    TEST_TALLY_END();

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_combat_breaches
// Purpose:  Tests the breaches in the outer walls: BREACHES_PER_FLOOR on every tower
//           floor, each in its own side, open from the floor to the beam above
//           across BREACH_WIDTH cells, with a standable cell just inside it in one of
//           the floor's areas.
// Params:   none
// Returns:  nothing
// Reads:    the shared world fixture
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_combat_breaches(void)
{
    const World *world = test_get_world();
    const BreachTable *breach = &world->breach;

    TEST_CHECK_S32(breach->row_count, TOWER_FLOOR_COUNT * BREACHES_PER_FLOOR);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < breach->row_count; ++row)
    {
        const s32 floor_number = breach->floor_number[row];
        const s32 floor_z = world_get_height(floor_number);
        const s32 *normal = DIRECTION_NORMAL[breach->direction[row]];
        const int runs_y = normal[AXIS_X] != 0;

        TEST_CHECK_S32(floor_number, row / BREACHES_PER_FLOOR);
        TEST_CHECK(breach->direction[row] < DIRECTION_UP);

        for (s32 other = row - row % BREACHES_PER_FLOOR; other < row; ++other)
        {
            TEST_CHECK(breach->direction[other] != breach->direction[row]);
        }

        // The wall is open across the breach, from the floor to the beam.
        for (s32 width = 0; width < BREACH_WIDTH; ++width)
        {
            const s32 wall_x = breach->x[row] + normal[AXIS_X] + (runs_y ? 0 : width);
            const s32 wall_y = breach->y[row] + normal[AXIS_Y] + (runs_y ? width : 0);

            TEST_CHECK(wall_x == TOWER_BORDER || wall_x == TOWER_BORDER + TOWER_SIZE - 1 ||
                       wall_y == TOWER_BORDER || wall_y == TOWER_BORDER + TOWER_SIZE - 1);

            for (s32 z = floor_z + 1; z < floor_z + FLOOR_HEIGHT; ++z)
            {
                TEST_CHECK(!world_is_solid(world, wall_x, wall_y, z));
            }
        }

        TEST_CHECK(world_is_standable(world, breach->x[row], breach->y[row], floor_number));
        TEST_CHECK(
            world_find_area(world, breach->x[row], breach->y[row], floor_number) != TABLE_ROW_NONE);
    }
    TEST_TALLY_END();
}

// ----------------------------------------------------------------------------
// Function: test_combat_placing
// Purpose:  Tests the tower's first raiders: once the first step has run, every
//           floor below the roof holds its full number, more and of a higher level
//           the deeper it is, none on the roof; each stands on its own floor, of no
//           nation, armed and shielded at its level.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_combat_placing(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    const ActorTable *actor = &population.actor;
    const s32 tribal_count = actor->row_count;

    action_update(&action, &world, &population);

    TEST_CHECK(population.raiders_are_placed);
    TEST_CHECK_S32(raider_get_floor_quota(ROOF_FLOOR_NUMBER), 0);
    TEST_CHECK_S32(raider_get_floor_quota(ROOF_FLOOR_NUMBER - 1), RAIDER_FLOOR_QUOTA_BASE);
    TEST_CHECK_S32(raider_get_floor_level(ROOF_FLOOR_NUMBER - 1), RAIDER_LEVEL_BASE);

    s32 total = 0;

    TEST_TALLY_BEGIN();
    for (s32 floor_number = 0; floor_number < ROOF_FLOOR_NUMBER; ++floor_number)
    {
        TEST_CHECK_S32(
            raider_count_on_floor(&population, floor_number),
            raider_get_floor_quota(floor_number));

        total += raider_get_floor_quota(floor_number);

        // The near floors hold a few raiders well below the tribes' level; below
        // them each floor is harder than the one above, starting at the tribes' own
        // level.
        if (floor_number >= ROOF_FLOOR_NUMBER - RAIDER_NEAR_FLOOR_COUNT)
        {
            TEST_CHECK_S32(raider_get_floor_quota(floor_number), RAIDER_FLOOR_QUOTA_BASE);
            TEST_CHECK_S32(raider_get_floor_level(floor_number), RAIDER_LEVEL_BASE);
            TEST_CHECK(raider_get_floor_level(floor_number) < COMBAT_TRIBAL_LEVEL);
        }
        else if (floor_number == ROOF_FLOOR_NUMBER - RAIDER_NEAR_FLOOR_COUNT - 1)
        {
            TEST_CHECK_S32(raider_get_floor_level(floor_number), COMBAT_TRIBAL_LEVEL);
        }

        // Deeper is never easier.
        if (floor_number > 0)
        {
            TEST_CHECK(
                raider_get_floor_quota(floor_number - 1) >= raider_get_floor_quota(floor_number));
            TEST_CHECK(
                raider_get_floor_level(floor_number - 1) >= raider_get_floor_level(floor_number));
            TEST_CHECK(
                (floor_number > ROOF_FLOOR_NUMBER - RAIDER_NEAR_FLOOR_COUNT) ||
                (raider_get_floor_level(floor_number - 1) > raider_get_floor_level(floor_number)));
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(raider_get_floor_quota(0) > raider_get_floor_quota(ROOF_FLOOR_NUMBER - 1));
    TEST_CHECK_S32(actor->row_count, tribal_count + total);

    TEST_TALLY_BEGIN();
    for (s32 row = tribal_count; row < actor->row_count; ++row)
    {
        const s32 floor_number = actor->home_floor[row];
        const Item *firearm = combat_get_worn(&population, row, ITEM_TYPE_FIREARM);
        const Item *shield = combat_get_worn(&population, row, ITEM_TYPE_SHIELD);

        TEST_CHECK_S32(actor->actor_type[row], ACTOR_TYPE_RAIDER);
        TEST_CHECK_S32(actor->nation_type[row], NATION_TYPE_NONE);
        TEST_CHECK_S32(world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row])), floor_number);
        TEST_CHECK_S32(actor->level[row], raider_get_floor_level(floor_number));
        TEST_CHECK(firearm != NULL && shield != NULL);
        TEST_CHECK_F32(
            firearm != NULL ? firearm->strength : 0.0f,
            combat_make_firearm(actor->level[row]).strength,
            0.0f);
        TEST_CHECK_F32(
            shield != NULL ? shield->strength : 0.0f,
            combat_make_shield(actor->level[row]).strength,
            0.0f);
    }
    TEST_TALLY_END();

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_combat_shield
// Purpose:  Tests a hit: a charged shield takes it and loses the hit's share of its
//           charge. Unhit for SHIELD_RECHARGE_DELAY_STEPS, it recharges, filling in
//           SHIELD_RECHARGE_SECONDS. Once it has none, the next hit kills. The dead
//           stop, give up what they were doing and do nothing more.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_combat_shield(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    population.raiders_are_enabled = 0;

    const ActorTable *actor = &population.actor;
    const s32 agent = test_combat_find_agent(&population, SPECIALIZATION_RELIGIOUS);
    const s32 shooter = raider_spawn(
        &population,
        ROOF_FLOOR_NUMBER - 1,
        world.breach.x[0],
        world.breach.y[0],
        0.0f);
    Item *shield = combat_get_worn(&population, agent, ITEM_TYPE_SHIELD);
    const f32 strength = shield->strength;
    const s32 task_row = task_table_find_row(&population.tasks, actor->actor_id[agent]);

    for (s32 step = 0; step < STEPS_FROM_MILLISECONDS(333); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(population.tasks.task_count[task_row] > 0);

    combat_strike(&population, agent, shooter, strength * 0.25f, 0);
    TEST_CHECK_F32(shield->amount, 0.75f, 1e-5f);
    TEST_CHECK_S32(actor->condition[agent], ACTOR_CONDITION_ALIVE);

    combat_strike(&population, agent, shooter, strength, 0);
    TEST_CHECK_F32(shield->amount, 0.0f, 0.0f);
    TEST_CHECK_S32(actor->condition[agent], ACTOR_CONDITION_ALIVE);

    // Unhit, it holds no charge until the delay has passed, and then fills.
    for (s32 step = 0; step < SHIELD_RECHARGE_DELAY_STEPS - 1; ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_F32(shield->amount, 0.0f, 0.0f);

    for (s32 step = 0; step < (s32)STEPS_FROM_SECONDS(SHIELD_RECHARGE_SECONDS / 2.0f) + 1; ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(shield->amount > 0.4f && shield->amount < 0.6f);

    for (s32 step = 0; step < (s32)STEPS_FROM_SECONDS(SHIELD_RECHARGE_SECONDS / 2.0f) + 1; ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_F32(shield->amount, 1.0f, 0.0f);

    combat_strike(&population, agent, shooter, strength, 0);
    TEST_CHECK_F32(shield->amount, 0.0f, 0.0f);
    TEST_CHECK_S32(actor->condition[agent], ACTOR_CONDITION_ALIVE);

    combat_strike(&population, agent, shooter, 1.0f, 0);
    TEST_CHECK_S32(actor->condition[agent], ACTOR_CONDITION_DEAD);
    TEST_CHECK_S32(population.tasks.task_count[task_row], 0);

    const Vec3 where = actor_table_get_position(actor, agent);

    for (s32 step = 0; step < STEPS_FROM_SECONDS(4); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_S32(population.tasks.task_count[task_row], 0);
    TEST_CHECK_F32(actor->position[AXIS_X][agent], where.x, 1e-4f);
    TEST_CHECK_F32(actor->position[AXIS_Y][agent], where.y, 1e-4f);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_combat_fight
// Purpose:  Stands a tribe's soldier and a raider of a floor facing each other
//           across a lane in from a breach, and lets them fight.
// Params:   floor_number    - floor they fight on
//           raider_wins  - non-zero when the raider should win
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_combat_fight(const s32 floor_number,
                  const int raider_wins)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    // Only the two of them.
    population.raiders_are_enabled = 0;

    const ActorTable *actor = &population.actor;
    s32 near_x;
    s32 near_y;
    s32 far_x;
    s32 far_y;
    f32 yaw;

    test_combat_find_lane(&world, floor_number, &near_x, &near_y, &far_x, &far_y, &yaw);

    TEST_CHECK(world_is_standable(&world, far_x, far_y, floor_number));

    const s32 soldier = test_combat_find_agent(&population, SPECIALIZATION_MILITARY);
    const s32 raider = raider_spawn(&population, floor_number, near_x, near_y, yaw);

    test_combat_place(&population, soldier, far_x, far_y, floor_number, yaw + 180.0f);
    test_combat_place(&population, raider, near_x, near_y, floor_number, yaw);

    int saw_projectile = false;
    s32 step = 0;

    for (; step < TEST_COMBAT_FIGHT_STEPS; ++step)
    {
        action_update(&action, &world, &population);

        for (s32 slot = 0; slot < PROJECTILE_CAPACITY; ++slot)
        {
            saw_projectile = saw_projectile || population.projectile.is_active[slot];
        }

        if (
            (actor->condition[soldier] != ACTOR_CONDITION_ALIVE) ||
            (actor->condition[raider] != ACTOR_CONDITION_ALIVE))
        {
            break;
        }
    }

    TEST_CHECK(saw_projectile);
    TEST_CHECK(step < TEST_COMBAT_FIGHT_STEPS);
    TEST_CHECK_S32(
        actor->condition[raider],
        raider_wins ? ACTOR_CONDITION_ALIVE : ACTOR_CONDITION_DEAD);
    TEST_CHECK_S32(
        actor->condition[soldier],
        raider_wins ? ACTOR_CONDITION_DEAD : ACTOR_CONDITION_ALIVE);

    // The winner's shield took hits.
    const Item *shield = combat_get_worn(
        &population,
        raider_wins ? raider : soldier,
        ITEM_TYPE_SHIELD);

    TEST_CHECK(shield != NULL && shield->amount < 1.0f);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_combat_roaming
// Purpose:  Tests that raiders roam: over minutes, with nobody to fight, each one
//           keeps to its own floor, most of them move from where they were put,
//           and nobody dies.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_combat_roaming(void)
{
    static World world;
    static Population population;
    static Action action;
    static f32 start_x[1024];
    static f32 start_y[1024];

    test_combat_start(&world, &population, &action);

    // The tribes stay home under Rest.
    const ActorTable *actor = &population.actor;
    const s32 tribal_count = actor->row_count;
    s32 wrong_floor_count = 0;
    s32 moved = 0;

    action_update(&action, &world, &population);

    for (s32 row = tribal_count; row < actor->row_count && row < 1024; ++row)
    {
        start_x[row] = actor->position[AXIS_X][row];
        start_y[row] = actor->position[AXIS_Y][row];
    }

    for (s32 step = 0; step < TEST_COMBAT_ROAM_STEPS; ++step)
    {
        action_update(&action, &world, &population);

        for (s32 row = tribal_count;
             row < actor->row_count && step % STEPS_FROM_SECONDS(2) == 0;
             ++row)
        {
            wrong_floor_count += (
                actor->is_grounded[row] &&
                (
                    world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row])) !=
                    actor->home_floor[row]
                )
            );
        }
    }

    TEST_TALLY_BEGIN();
    for (s32 row = tribal_count; row < actor->row_count && row < 1024; ++row)
    {
        const f32 dx = actor->position[AXIS_X][row] - start_x[row];
        const f32 dy = actor->position[AXIS_Y][row] - start_y[row];

        moved += dx * dx + dy * dy > 4.0f;

        TEST_CHECK_S32(actor->condition[row], ACTOR_CONDITION_ALIVE);
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(wrong_floor_count, 0);
    TEST_CHECK(moved > (actor->row_count - tribal_count) / 2);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_combat_arrival
// Purpose:  Tests the hoverbikes: once the floor just below the roof has lost its
//           raiders, a hoverbike flies in down the street in front of one of its
//           breaches, keeping to the street, drifts in to the breach and hangs with
//           its deck level with the floor, its rider walks out of the cabin to the
//           cell just inside, and is put in there, of the floor's level; and it
//           flies away.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_combat_arrival(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    const ActorTable *actor = &population.actor;
    const s32 floor_number = ROOF_FLOOR_NUMBER - 1;

    action_update(&action, &world, &population);

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (actor->actor_type[row] == ACTOR_TYPE_RAIDER && actor->home_floor[row] == floor_number)
        {
            combat_kill(&population, row, 0);
        }
    }

    TEST_CHECK_S32(raider_count_on_floor(&population, floor_number), 0);

    // Other floors' raiders come and go as well; only this floor's hoverbike and
    // newcomer are followed.
    const s32 last_id = actor->actor_id[actor->row_count - 1];
    s32 newcomer = TABLE_ROW_NONE;
    int saw_hoverbike = false;
    int hoverbike_was_near = false;
    int hoverbike_was_down_street = false;
    int hoverbike_left_street = false;
    int rider_was_aboard = false;
    int rider_walked_out = false;

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < TEST_COMBAT_ARRIVAL_STEPS && newcomer == TABLE_ROW_NONE; ++step)
    {
        action_update(&action, &world, &population);

        for (s32 slot = 0; slot < HOVERBIKE_CAPACITY; ++slot)
        {
            const s32 breach = population.hoverbike.breach[slot];

            if (
                !population.hoverbike.is_active[slot] ||
                (world.breach.floor_number[breach] != floor_number))
            {
                continue;
            }

            const f32 dx = (
                population.hoverbike.position[AXIS_X][slot] -
                (f32)world.breach.x[breach]
            );
            const f32 dy = (
                population.hoverbike.position[AXIS_Y][slot] -
                (f32)world.breach.y[breach]
            );
            const s32 *normal = DIRECTION_NORMAL[world.breach.direction[breach]];
            // How far out from the breach it is, and how far down the street.
            const f32 out = dx * (f32)normal[AXIS_X] + dy * (f32)normal[AXIS_Y];
            const f32 along = f32_abs(dy * (f32)normal[AXIS_X] - dx * (f32)normal[AXIS_Y]);

            saw_hoverbike = true;
            hoverbike_was_down_street = (
                hoverbike_was_down_street ||
                (along > HOVERBIKE_STREET_DISTANCE * 0.5f)
            );

            // It keeps between the tower's wall and the towers across the street.
            hoverbike_left_street = (
                hoverbike_left_street ||
                (out < HOVERBIKE_STANDOFF) ||
                (out > (f32)SKYLINE_STREET_WIDTH)
            );

            // The new raider rides in on it.
            TEST_CHECK(
                (population.hoverbike.phase[slot] == HOVERBIKE_PHASE_LEAVING) ||
                population.hoverbike.has_rider[slot]);

            hoverbike_was_near = (
                hoverbike_was_near ||
                (dx * dx + dy * dy < (HOVERBIKE_STANDOFF + 3.0f) * (HOVERBIKE_STANDOFF + 3.0f))
            );

            if (population.hoverbike.phase[slot] != HOVERBIKE_PHASE_UNLOADING)
            {
                continue;
            }

            // It hangs with the deck of its cabin level with the floor, and its rider
            // stands on it, then walks out to the cell just inside the breach.
            const f32 floor_z = (f32)(world_get_height(floor_number) + 1);
            const f32 rider_x = (
                population.hoverbike.rider_position[AXIS_X][slot] -
                ((f32)world.breach.x[breach] + 0.5f)
            );
            const f32 rider_y = (
                population.hoverbike.rider_position[AXIS_Y][slot] -
                ((f32)world.breach.y[breach] + 0.5f)
            );
            const f32 rider_out = rider_x * (f32)normal[AXIS_X] + rider_y * (f32)normal[AXIS_Y];

            TEST_CHECK_F32(
                population.hoverbike.position[AXIS_Z][slot] + HOVERBIKE_DECK_HEIGHT,
                floor_z,
                1e-4f);
            TEST_CHECK_F32(
                population.hoverbike.rider_position[AXIS_Z][slot],
                floor_z + RAIDER_CENTER_HEIGHT,
                1e-4f);

            rider_was_aboard = rider_was_aboard || rider_out > HOVERBIKE_STANDOFF;
            rider_walked_out = (
                rider_walked_out ||
                (rider_x * rider_x + rider_y * rider_y < 0.25f * 0.25f)
            );
        }

        for (s32 row = 0; row < actor->row_count; ++row)
        {
            if (
                (actor->actor_type[row] == ACTOR_TYPE_RAIDER) &&
                (actor->actor_id[row] > last_id) &&
                (actor->home_floor[row] == floor_number))
            {
                newcomer = row;
            }
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(saw_hoverbike);
    TEST_CHECK(hoverbike_was_near);
    TEST_CHECK(hoverbike_was_down_street);
    TEST_CHECK(!hoverbike_left_street);
    TEST_CHECK(rider_was_aboard);
    TEST_CHECK(rider_walked_out);
    TEST_CHECK(newcomer != TABLE_ROW_NONE);
    TEST_CHECK_S32(raider_count_on_floor(&population, floor_number), 1);

    if (newcomer == TABLE_ROW_NONE)
    {
        population_quit(&population);
        world_quit(&world);

        return;
    }

    int is_at_breach = false;

    for (s32 row = floor_number * BREACHES_PER_FLOOR;
         row < (floor_number + 1) * BREACHES_PER_FLOOR;
         ++row)
    {
        is_at_breach = (
            is_at_breach ||
            (
                ((s32)f32_floor(actor->position[AXIS_X][newcomer]) == world.breach.x[row]) &&
                ((s32)f32_floor(actor->position[AXIS_Y][newcomer]) == world.breach.y[row])
            )
        );
    }

    TEST_CHECK(is_at_breach);
    TEST_CHECK_S32(actor->level[newcomer], raider_get_floor_level(floor_number));

    TEST_TALLY_BEGIN();
    // Its hoverbike flies on without it, and none comes for a floor that
    // is full again.
    for (s32 slot = 0; slot < HOVERBIKE_CAPACITY; ++slot)
    {
        TEST_CHECK(
            !population.hoverbike.is_active[slot] ||
            (world.breach.floor_number[population.hoverbike.breach[slot]] != floor_number) ||
            (
                (population.hoverbike.phase[slot] == HOVERBIKE_PHASE_LEAVING) &&
                !population.hoverbike.has_rider[slot]
            ));
    }
    TEST_TALLY_END();

    for (s32 step = 0; step < HOVERBIKE_FLIGHT_STEPS + 1; ++step)
    {
        action_update(&action, &world, &population);
    }

    int hoverbike_left = true;

    for (s32 slot = 0; slot < HOVERBIKE_CAPACITY; ++slot)
    {
        hoverbike_left = (
            hoverbike_left &&
            (
                !population.hoverbike.is_active[slot] ||
                (world.breach.floor_number[population.hoverbike.breach[slot]] != floor_number)
            )
        );
    }

    TEST_CHECK(hoverbike_left);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_combat_turnover
// Purpose:  Tests that the raiders come and go and every floor keeps close to its
//           number: once their stays are up, each of the first raiders walks to a
//           breach and is taken away, its rows freed; waves of new ones keep each
//           floor from ever holding more than its number, or far fewer; and once
//           the turnover is over every floor holds its number again, in no more rows
//           than there were.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_combat_turnover(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    const ActorTable *actor = &population.actor;
    Random random;
    s32 total_quota = 0;
    s32 fewest_total = ACTOR_CAPACITY;
    int saw_pickup = false;
    int saw_carried = false;
    int saw_boarding = false;
    int saw_over = false;

    random_seed(&random, 7u);

    action_update(&action, &world, &population);

    const s32 row_count = actor->row_count;
    const s32 last_first_id = actor->actor_id[actor->row_count - 1];

    // The first raiders' stays end within the first two minutes.
    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (actor->actor_type[row] == ACTOR_TYPE_RAIDER)
        {
            population.actor.stay_steps[row] = random_uniform_s32(
                &random,
                1,
                TEST_COMBAT_TURNOVER_STAY_STEPS);
        }
    }

    for (s32 floor_number = 0; floor_number < ROOF_FLOOR_NUMBER; ++floor_number)
    {
        total_quota += raider_get_floor_quota(floor_number);
    }

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < TEST_COMBAT_TURNOVER_STEPS; ++step)
    {
        action_update(&action, &world, &population);

        for (s32 slot = 0; slot < HOVERBIKE_CAPACITY; ++slot)
        {
            saw_pickup = (
                saw_pickup ||
                (
                    population.hoverbike.is_active[slot] &&
                    (population.hoverbike.passenger_id[slot] != TABLE_KEY_NONE)
                )
            );

            // One that comes for a raider comes empty; the raider walks aboard while
            // it hangs at the breach, and leaves on it.
            saw_carried = (
                saw_carried ||
                (
                    population.hoverbike.is_active[slot] &&
                    (population.hoverbike.passenger_id[slot] != TABLE_KEY_NONE) &&
                    (population.hoverbike.phase[slot] == HOVERBIKE_PHASE_LEAVING) &&
                    population.hoverbike.has_rider[slot]
                )
            );

            TEST_CHECK(
                !population.hoverbike.is_active[slot] ||
                (population.hoverbike.passenger_id[slot] == TABLE_KEY_NONE) ||
                (population.hoverbike.phase[slot] != HOVERBIKE_PHASE_ARRIVING) ||
                !population.hoverbike.has_rider[slot]);

            // On the step a raider walks aboard it is drawn from where it stands, not
            // sliding out of the cabin it was not yet in.
            if (population.hoverbike.is_active[slot] && population.hoverbike.has_rider[slot] &&
                population.hoverbike.passenger_id[slot] != TABLE_KEY_NONE &&
                population.hoverbike.phase[slot] == HOVERBIKE_PHASE_UNLOADING &&
                population.hoverbike.steps_left[slot] == HOVERBIKE_UNLOAD_STEPS)
            {
                saw_boarding = true;

                for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
                {
                    TEST_CHECK_F32(
                        population.hoverbike.previous_rider_position[axis][slot],
                        population.hoverbike.rider_position[axis][slot],
                        0.0f);
                }
            }
        }

        if (step % STEPS_FROM_SECONDS(2) == 0)
        {
            s32 total = 0;

            for (s32 floor_number = 0; floor_number < ROOF_FLOOR_NUMBER; ++floor_number)
            {
                saw_over = (
                    saw_over ||
                    (
                        raider_count_on_floor(&population, floor_number) >
                        raider_get_floor_quota(floor_number)
                    )
                );
            }

            // Every raider still in the tower, those on their way out among them.
            for (s32 row = 0; row < actor->row_count; ++row)
            {
                total += (
                    (actor->actor_type[row] == ACTOR_TYPE_RAIDER) &&
                    (actor->condition[row] == ACTOR_CONDITION_ALIVE)
                );
            }

            fewest_total = total < fewest_total ? total : fewest_total;
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(saw_pickup);
    TEST_CHECK(saw_carried);
    TEST_CHECK(saw_boarding);
    TEST_CHECK(!saw_over);

    // Even with every raider leaving within two minutes, far faster than their
    // stays let them in play, the tower never fell below three fifths of its number.
    TEST_CHECK(fewest_total * 5 >= total_quota * 3);

    TEST_TALLY_BEGIN();
    // Every one of the first raiders has gone, and every floor is full again.
    for (s32 row = 0; row < actor->row_count; ++row)
    {
        TEST_CHECK(
            actor->actor_type[row] != ACTOR_TYPE_RAIDER || actor->actor_id[row] > last_first_id);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 floor_number = 0; floor_number < ROOF_FLOOR_NUMBER; ++floor_number)
    {
        TEST_CHECK_S32(
            raider_count_on_floor(&population, floor_number),
            raider_get_floor_quota(floor_number));
    }
    TEST_TALLY_END();

    // Those who left gave their rows back.
    TEST_CHECK_S32(actor->row_count, row_count);
    TEST_CHECK_S32(population.tasks.row_count, row_count - 2 * NATION_TYPE_COUNT);
    TEST_CHECK_S32(population.equipment.row_count, row_count);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_combat_surplus
// Purpose:  Tests that a floor holding more raiders than its number sends the
//           surplus away until it holds its number, while one holding its ground
//           is never sent and never counted.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_combat_surplus(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    const ActorTable *actor = &population.actor;
    const s32 floor_number = ROOF_FLOOR_NUMBER - 1;
    s32 near_x;
    s32 near_y;
    s32 far_x;
    s32 far_y;
    f32 yaw;

    action_update(&action, &world, &population);

    test_combat_find_lane(&world, floor_number, &near_x, &near_y, &far_x, &far_y, &yaw);

    for (s32 extra = 0; extra < 3; ++extra)
    {
        raider_spawn(&population, floor_number, far_x, far_y, yaw);
    }

    const s32 holder = raider_spawn(&population, floor_number, near_x, near_y, yaw);
    const s32 holder_id = actor->actor_id[holder];

    population.actor.stays_put[holder] = 1;

    TEST_CHECK_S32(
        raider_count_on_floor(&population, floor_number),
        raider_get_floor_quota(floor_number) + 3);

    for (s32 step = 0;
         (
             (step < TEST_COMBAT_SURPLUS_STEPS) &&
             (
                 raider_count_on_floor(&population, floor_number) >
                 raider_get_floor_quota(floor_number)
             )
         );
         ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_S32(
        raider_count_on_floor(&population, floor_number),
        raider_get_floor_quota(floor_number));
    TEST_CHECK(actor_table_find_row(actor, holder_id) != TABLE_ROW_NONE);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_combat_looting
// Purpose:  Tests looting: an agent takes a firearm and shield it lacks, swaps its
//           own for better ones, leaving its old ones on the body, carries what the
//           body carried, and leaves its hat. A raider that sees a body takes
//           what it would on its own.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_combat_looting(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    population.raiders_are_enabled = 0;

    const ActorTable *actor = &population.actor;
    const s32 soldier = test_combat_find_agent(&population, SPECIALIZATION_MILITARY);
    const s32 looter = test_combat_find_agent(&population, SPECIALIZATION_RELIGIOUS);
    const s32 soldier_inventory = inventory_table_find_row(
        &population.inventory,
        actor->actor_id[soldier]);
    const s32 looter_inventory = inventory_table_find_row(
        &population.inventory,
        actor->actor_id[looter]);

    TEST_CHECK(
        inventory_table_add(
            &population.inventory,
            soldier_inventory,
            item_make(ITEM_TYPE_RATION, 1.0f, 1.0f)));

    // The looter's own shield is worse off than the soldier's.
    combat_get_worn(&population, looter, ITEM_TYPE_SHIELD)->amount = 0.25f;

    combat_kill(&population, soldier, 0);

    TEST_CHECK(!combat_can_loot(&population, looter, looter));
    TEST_CHECK(combat_can_loot(&population, looter, soldier));
    TEST_CHECK_S32(combat_loot(&population, looter, soldier), 3);

    TEST_CHECK(combat_get_worn(&population, looter, ITEM_TYPE_FIREARM) != NULL);
    TEST_CHECK_F32(combat_get_worn(&population, looter, ITEM_TYPE_SHIELD)->amount, 1.0f, 0.0f);
    TEST_CHECK_F32(combat_get_worn(&population, soldier, ITEM_TYPE_SHIELD)->amount, 0.25f, 0.0f);
    TEST_CHECK(combat_get_worn(&population, soldier, ITEM_TYPE_FIREARM) == NULL);
    TEST_CHECK(
        inventory_table_find_type(
            &population.inventory,
            looter_inventory,
            ITEM_TYPE_RATION) != TABLE_ROW_NONE);
    TEST_CHECK_S32(population.inventory.item_count[soldier_inventory], 0);

    // The soldier's cap stays with it.
    const s32 soldier_equipment = equipment_table_find_row(
        &population.equipment,
        actor->actor_id[soldier]);
    const Item *cap = equipment_table_get_worn(
        &population.equipment,
        soldier_equipment,
        EQUIPMENT_SLOT_HEAD);

    TEST_CHECK(cap != NULL && cap->type == ITEM_TYPE_MILITARY_CAP);

    // The worn-out shield left behind is still worth carrying, once.
    TEST_CHECK(combat_can_loot(&population, looter, soldier));
    TEST_CHECK_S32(combat_loot(&population, looter, soldier), 1);
    TEST_CHECK(!combat_can_loot(&population, looter, soldier));

    // A raider finds a body in front of it and swaps its own shield for the
    // tribe's better one.
    const s32 floor_number = ROOF_FLOOR_NUMBER - 1;
    s32 near_x;
    s32 near_y;
    s32 far_x;
    s32 far_y;
    f32 yaw;

    test_combat_find_lane(&world, floor_number, &near_x, &near_y, &far_x, &far_y, &yaw);

    const s32 body = test_combat_find_agent(&population, SPECIALIZATION_ECONOMIC);
    const s32 raider = raider_spawn(&population, floor_number, near_x, near_y, yaw);
    const f32 tribal_strength = combat_get_worn(&population, body, ITEM_TYPE_SHIELD)->strength;

    test_combat_place(&population, body, far_x, far_y, floor_number, yaw);
    combat_kill(&population, body, 0);

    for (s32 step = 0;
         (
             (step < STEPS_FROM_SECONDS(60)) &&
             (combat_get_worn(&population, raider, ITEM_TYPE_SHIELD)->strength != tribal_strength)
         );
         ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_F32(
        combat_get_worn(&population, raider, ITEM_TYPE_SHIELD)->strength,
        tribal_strength,
        0.0f);
    TEST_CHECK_F32(
        combat_get_worn(&population, body, ITEM_TYPE_SHIELD)->strength,
        combat_make_shield(actor->level[raider]).strength,
        0.0f);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_combat_flight
// Purpose:  Tests that an agent with no firearm runs from a raider it sees: it
//           drops what it was doing, gets away up to the roof alive, and rests there
//           before it goes back to work. A soldier in its place stands and fights.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_combat_flight(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    population.raiders_are_enabled = 0;

    const ActorTable *actor = &population.actor;
    const s32 floor_number = ROOF_FLOOR_NUMBER - 1;
    s32 near_x;
    s32 near_y;
    s32 far_x;
    s32 far_y;
    f32 yaw;

    test_combat_find_lane(&world, floor_number, &near_x, &near_y, &far_x, &far_y, &yaw);

    const s32 agent = test_combat_find_agent(&population, SPECIALIZATION_ECONOMIC);
    const s32 soldier = test_combat_find_agent(&population, SPECIALIZATION_MILITARY);
    const s32 task_row = task_table_find_row(&population.tasks, actor->actor_id[agent]);
    const s32 raider = raider_spawn(&population, floor_number, near_x, near_y, yaw);

    test_combat_place(&population, agent, far_x, far_y, floor_number, yaw + 180.0f);
    test_combat_place(&population, soldier, far_x, far_y + 1, floor_number, yaw + 180.0f);
    test_combat_place(&population, raider, near_x, near_y, floor_number, yaw);

    // The soldier is taken out of the way at once, so only the agent is chased.
    combat_kill(&population, soldier, 0);

    int fled = false;
    int reached_roof = false;

    for (s32 step = 0; step < TEST_COMBAT_FIGHT_STEPS * 2 && !reached_roof; ++step)
    {
        action_update(&action, &world, &population);

        fled = (
            fled ||
            (
                (population.tasks.task_count[task_row] > 0) &&
                (population.tasks.type[task_row * TASK_CAPACITY] == TASK_TYPE_FLEE)
            )
        );
        reached_roof = (
            actor->is_grounded[agent] &&
            (world_get_floor((s32)f32_floor(actor->position[AXIS_Z][agent])) == ROOF_FLOOR_NUMBER)
        );
    }

    TEST_CHECK(fled);
    TEST_CHECK(reached_roof);
    TEST_CHECK_S32(actor->condition[agent], ACTOR_CONDITION_ALIVE);

    // On the roof it rests a while before it goes back to work.
    TEST_CHECK(population.tasks.task_count[task_row] > 0);
    TEST_CHECK(
        (population.tasks.type[task_row * TASK_CAPACITY] == TASK_TYPE_FLEE) ||
        (population.tasks.type[task_row * TASK_CAPACITY] == TASK_TYPE_PAUSE));

    // A soldier stands its ground while its shield holds.
    population_quit(&population);
    world_quit(&world);
    test_combat_start(&world, &population, &action);

    population.raiders_are_enabled = 0;

    const s32 fighter = test_combat_find_agent(&population, SPECIALIZATION_MILITARY);
    const s32 fighter_task_row = task_table_find_row(&population.tasks, actor->actor_id[fighter]);
    const s32 enemy = raider_spawn(&population, floor_number, near_x, near_y, yaw);

    test_combat_place(&population, fighter, far_x, far_y, floor_number, yaw + 180.0f);
    test_combat_place(&population, enemy, near_x, near_y, floor_number, yaw);

    TEST_TALLY_BEGIN();
    for (s32 step = 0;
         step < TEST_COMBAT_FIGHT_STEPS && actor->condition[enemy] == ACTOR_CONDITION_ALIVE;
         ++step)
    {
        action_update(&action, &world, &population);

        const Item *held = combat_get_worn(&population, fighter, ITEM_TYPE_SHIELD);

        if (held != NULL && held->amount >= COMBAT_RETREAT_SHARE)
        {
            TEST_CHECK(
                (population.tasks.task_count[fighter_task_row] == 0) ||
                (population.tasks.type[fighter_task_row * TASK_CAPACITY] != TASK_TYPE_FLEE));
        }
    }
    TEST_TALLY_END();

    // A hit that leaves less than COMBAT_RETREAT_SHARE of its charge sends it off.
    {
        Item *shield = combat_get_worn(&population, fighter, ITEM_TYPE_SHIELD);
        const s32 other = raider_spawn(&population, floor_number, near_x, near_y, yaw);

        TEST_CHECK(shield != NULL);

        if (shield != NULL)
        {
            shield->amount = COMBAT_RETREAT_SHARE;
            combat_strike(&population, fighter, other, shield->strength * 0.1f, 0);

            TEST_CHECK_S32(actor->condition[fighter], ACTOR_CONDITION_ALIVE);
            TEST_CHECK(population.tasks.task_count[fighter_task_row] > 0);
            TEST_CHECK_S32(population.tasks.type[fighter_task_row * TASK_CAPACITY], TASK_TYPE_FLEE);
        }
    }

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_combat_debug_spawn
// Purpose:  Tests the debug command line's spawning: what each "spawn" command asks
//           for, what it says to a command it cannot read, and that blocks,
//           stations, agents and raiders go where the camera looks. Two fighters
//           spawned facing away from each other, holding their ground, see each
//           other all the same and fight it out from where they stand.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_combat_debug_spawn(void)
{
    static World world;
    static Population population;
    static Action action;
    static Debug debug;

    memset(&debug, 0, sizeof(debug));

    // The commands, read.
    debug_run_command(&debug, "spawn block server3");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_BLOCK);
    TEST_CHECK_S32(debug.spawn_request.block_type, BLOCK_TYPE_SERVER3);

    debug_run_command(&debug, "spawn station plating");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_STATION);
    TEST_CHECK_S32(debug.spawn_request.block_type, BLOCK_TYPE_PLATING_STATION);

    debug_run_command(&debug, "SPAWN AGENT Lion Military");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_AGENT);
    TEST_CHECK_S32(debug.spawn_request.nation, NATION_TYPE_LION);
    TEST_CHECK_S32(debug.spawn_request.specialization, SPECIALIZATION_MILITARY);
    TEST_CHECK_S32(debug.spawn_request.stays_put, 1);

    debug_run_command(&debug, "spawn agent wolf free");
    TEST_CHECK_S32(debug.spawn_request.specialization, SPECIALIZATION_NONE);
    TEST_CHECK_S32(debug.spawn_request.stays_put, 0);

    debug_run_command(&debug, "spawn raider 12 free");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_RAIDER);
    TEST_CHECK_S32(debug.spawn_request.level, 12);
    TEST_CHECK_S32(debug.spawn_request.stays_put, 0);

    // What cannot be read leaves the last request as it was, and says how it is used.
    debug_run_command(&debug, "spawn block none");
    TEST_CHECK(strcmp(debug.reply, "Usage: spawn block <name>, as spawn block server3") == 0);
    debug_run_command(&debug, "spawn station forge");
    TEST_CHECK(strcmp(debug.reply, "Usage: spawn station storage|plating") == 0);
    debug_run_command(&debug, "spawn agent orc");
    TEST_CHECK(
        strcmp(
            debug.reply,
            "Usage: spawn agent bear|eagle|lion|wolf [military|religious|economic] [free]") == 0);
    debug_run_command(&debug, "spawn raider strong");
    TEST_CHECK(strcmp(debug.reply, "Usage: spawn raider [level] [free]") == 0);
    debug_run_command(&debug, "spawn");
    TEST_CHECK(strcmp(debug.reply, "Usage: spawn block|station|agent|raider|hoverbike ...") == 0);
    TEST_CHECK_S32(debug.spawn_request.level, 12);

    debug_run_command(&debug, "spawn hoverbike");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_HOVERBIKE);

    test_combat_start(&world, &population, &action);

    population.raiders_are_enabled = 0;

    const ActorTable *actor = &population.actor;
    const s32 floor_number = ROOF_FLOOR_NUMBER - 1;
    const s32 floor_top = world_get_height(floor_number) + 1;
    const Vec3 down = vec3_make(0.0f, 0.0f, -1.0f);
    s32 near_x;
    s32 near_y;
    s32 far_x;
    s32 far_y;
    f32 yaw;

    test_combat_find_lane(&world, floor_number, &near_x, &near_y, &far_x, &far_y, &yaw);

    // A camera looking straight down at the floor of a cell puts things in that cell.
    const s32 *normal = DIRECTION_NORMAL[world.breach.direction[floor_number * BREACHES_PER_FLOOR]];
    // Two cells in from the breach and two to the side, out of the lane the fighters
    // below stand in.
    const s32 block_x = near_x - normal[AXIS_X] * 2 + normal[AXIS_Y] * 2;
    const s32 block_y = near_y - normal[AXIS_Y] * 2 + normal[AXIS_X] * 2;

    debug_run_command(&debug, "spawn block server3");
    debug_apply_spawn(
        &debug,
        &world,
        &population,
        vec3_make((f32)block_x + 0.5f, (f32)block_y + 0.5f, (f32)floor_top + 3.5f),
        down);
    TEST_CHECK_S32(world_get_block_type(&world, block_x, block_y, floor_top), BLOCK_TYPE_SERVER3);
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_NONE);

    // A station on top of it.
    debug_run_command(&debug, "spawn station storage");
    debug_apply_spawn(
        &debug,
        &world,
        &population,
        vec3_make((f32)block_x + 0.5f, (f32)block_y + 0.5f, (f32)floor_top + 3.5f),
        down);
    TEST_CHECK_S32(
        world_get_block_type(&world, block_x, block_y, floor_top + 1),
        BLOCK_TYPE_STORAGE);

    // Nothing comes of looking at the sky from above the roof.
    debug_run_command(&debug, "spawn block server3");
    debug_apply_spawn(
        &debug,
        &world,
        &population,
        vec3_make((f32)block_x + 0.5f, (f32)block_y + 0.5f, (f32)ROOF_Z + 3.5f),
        vec3_make(0.0f, 0.0f, 1.0f));
    TEST_CHECK(strcmp(debug.reply, "Look at a block within 48 cells") == 0);

    // A hoverbike sent for is on its way to a breach of the floor looked at, with
    // its rider aboard.
    s32 hoverbikes_before = 0;
    s32 hoverbikes_after = 0;

    for (s32 slot = 0; slot < HOVERBIKE_CAPACITY; ++slot)
    {
        hoverbikes_before += population.hoverbike.is_active[slot];
    }

    debug_run_command(&debug, "spawn hoverbike");
    debug_apply_spawn(
        &debug,
        &world,
        &population,
        vec3_make((f32)block_x + 0.5f, (f32)block_y + 0.5f, (f32)floor_top + 3.5f),
        down);

    TEST_TALLY_BEGIN();
    for (s32 slot = 0; slot < HOVERBIKE_CAPACITY; ++slot)
    {
        hoverbikes_after += population.hoverbike.is_active[slot];

        TEST_CHECK(
            !population.hoverbike.is_active[slot] ||
            (world.breach.floor_number[population.hoverbike.breach[slot]] == floor_number));
        TEST_CHECK(!population.hoverbike.is_active[slot] || population.hoverbike.has_rider[slot]);
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(hoverbikes_after, hoverbikes_before + 1);

    // A soldier at one end of the lane and a raider at the other, both holding.
    const s32 before = actor->row_count;

    debug_run_command(&debug, "spawn agent lion military");
    debug_apply_spawn(
        &debug,
        &world,
        &population,
        vec3_make((f32)far_x + 0.5f, (f32)far_y + 0.5f, (f32)floor_top + 3.5f),
        down);
    debug_run_command(&debug, "spawn raider");
    debug_apply_spawn(
        &debug,
        &world,
        &population,
        vec3_make((f32)near_x + 0.5f, (f32)near_y + 0.5f, (f32)floor_top + 3.5f),
        down);

    TEST_CHECK_S32(actor->row_count, before + 2);

    const s32 soldier = before;
    const s32 raider = before + 1;

    TEST_CHECK_S32(actor->actor_type[soldier], ACTOR_TYPE_AGENT);
    TEST_CHECK_S32(actor->nation_type[soldier], NATION_TYPE_LION);
    TEST_CHECK_S32(actor->specialization[soldier], SPECIALIZATION_MILITARY);
    TEST_CHECK(combat_get_worn(&population, soldier, ITEM_TYPE_FIREARM) != NULL);
    TEST_CHECK_S32(actor->actor_type[raider], ACTOR_TYPE_RAIDER);
    TEST_CHECK_S32(actor->level[raider], raider_get_floor_level(floor_number));
    TEST_CHECK(actor->stays_put[soldier] && actor->stays_put[raider]);

    // Turned away from each other, they find each other all the same.
    population.actor.movement_yaw[soldier] = yaw;
    population.actor.rotation_target[AXIS_Z][soldier] = yaw;
    population.actor.movement_yaw[raider] = yaw + 180.0f;
    population.actor.rotation_target[AXIS_Z][raider] = yaw + 180.0f;

    s32 moved = 0;

    for (s32 step = 0;
         step < TEST_COMBAT_FIGHT_STEPS && actor->condition[raider] == ACTOR_CONDITION_ALIVE;
         ++step)
    {
        action_update(&action, &world, &population);

        moved += (
            ((s32)f32_floor(actor->position[AXIS_X][raider]) != near_x) ||
            ((s32)f32_floor(actor->position[AXIS_Y][raider]) != near_y)
        );
        moved += (
            ((s32)f32_floor(actor->position[AXIS_X][soldier]) != far_x) ||
            ((s32)f32_floor(actor->position[AXIS_Y][soldier]) != far_y)
        );
    }

    TEST_CHECK_S32(actor->condition[raider], ACTOR_CONDITION_DEAD);
    TEST_CHECK_S32(actor->condition[soldier], ACTOR_CONDITION_ALIVE);
    TEST_CHECK_S32(moved, 0);

    // Something to stand on is needed: not inside the block put down before.
    debug_run_command(&debug, "spawn raider");
    debug_apply_spawn(
        &debug,
        &world,
        &population,
        vec3_make((f32)block_x + 0.5f, (f32)block_y + 0.5f, (f32)floor_top + 1.5f),
        vec3_make(0.0f, 0.0f, -1.0f));
    TEST_CHECK(strcmp(debug.reply, "No room there") == 0);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_combat_body_on_ladder
// Purpose:  Tests that a ladder holds only the living: an agent halfway up the
//           tallest ladder, neither climbing nor coming down, stays at its height;
//           killed there, its body lets go and falls until something stops it.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_combat_body_on_ladder(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    population.raiders_are_enabled = 0;

    ActorTable *actor = &population.actor;
    const LadderTable *ladder = &world.ladder;
    const s32 agent = test_combat_find_agent(&population, SPECIALIZATION_RELIGIOUS);
    s32 tallest = 0;

    for (s32 row = 1; row < ladder->row_count; ++row)
    {
        if (
            ladder->z_max[row] - ladder->z_min[row] >
            ladder->z_max[tallest] - ladder->z_min[tallest])
        {
            tallest = row;
        }
    }

    TEST_CHECK(ladder->z_max[tallest] - ladder->z_min[tallest] >= FLOOR_SIZE_Z);

    test_combat_place(
        &population,
        agent,
        ladder->x[tallest],
        ladder->y[tallest],
        ROOF_FLOOR_NUMBER,
        0.0f);

    const f32 height = (f32)(ladder->z_min[tallest] + ladder->z_max[tallest]) * 0.5f;

    actor->position[AXIS_Z][agent] = height;
    actor->climb_direction[agent] = 0.0f;
    actor->is_grounded[agent] = 0;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(2); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_F32(actor->position[AXIS_Z][agent], height, 1e-4f);

    combat_kill(&population, agent, 0);

    for (s32 step = 0; step < STEPS_FROM_SECONDS(4); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(actor->position[AXIS_Z][agent] < height - 1.0f);
    TEST_CHECK(actor->is_grounded[agent]);

    population_quit(&population);
    world_quit(&world);
}

// Documented in tests/test.h.
void
test_combat_run(void)
{
    test_combat_gear();
    test_combat_breaches();
    test_combat_placing();
    test_combat_shield();
    test_combat_body_on_ladder();

    // Just below the roof a soldier of the tribes beats a raider; near the bottom
    // of the tower it is the other way about.
    test_combat_fight(ROOF_FLOOR_NUMBER - 1, false);
    test_combat_fight(1, true);

    test_combat_flight();
    test_combat_roaming();
    test_combat_arrival();
    test_combat_turnover();
    test_combat_surplus();
    test_combat_looting();
    test_combat_debug_spawn();
}
