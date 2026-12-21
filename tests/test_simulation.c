// ============================================================================
// File:    tests/test_simulation.c
// Layer:   test
// Purpose: Checks of the simulation: the initial population, actor physics,
//          the work schedule and player control.
// ============================================================================

#include "test.h"

#include <string.h>

#if defined(__APPLE__)
#include <malloc/malloc.h>
#elif defined(__GLIBC__)
#include <malloc.h>
#endif

#include "app/action.h"
#include "app/clock.h"
#include "app/fast_forward.h"
#include "app/headless.h"
#include "app/control.h"
#include "app/physics.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/save.h"
#include "app/task.h"
#include "app/trade.h"
#include "platform/platform.h"

// ----------------------------------------------------------------------------
// Constants: simulation test sizes
// Purpose:   Row counts and run lengths used by the simulation checks.
// ----------------------------------------------------------------------------
// Rows of TEST_SPAWN_TABLE: 8 agents per nation, then every nation's judge.
#define TEST_SPAWN_COUNT 36
// First row of TEST_SPAWN_TABLE that holds a judge.
#define TEST_SPAWN_NATION_JUDGE_ROW 32
// Row of TEST_SPAWN_TABLE that holds the Lion's judge, whom the tests play.
#define TEST_SPAWN_LION_JUDGE_ROW 34
// Simulation steps run by the whole-population check: 30 seconds.
#define TEST_SIMULATION_STEP_COUNT STEPS_FROM_SECONDS(30)
// Steps of play before the memory test starts counting: a few seconds.
#define TEST_SIMULATION_MEMORY_WARM_STEPS STEPS_FROM_SECONDS(10)
// Steps of play the memory test counts through: 5 minutes.
#define TEST_SIMULATION_MEMORY_STEPS STEPS_FROM_SECONDS(300)
// Plating each tribe of the memory test starts with, so that it builds at once.
#define TEST_SIMULATION_MEMORY_PLATING 100000
// Simulation steps the save test plays before saving, and again after loading: 10
// seconds.
#define TEST_SIMULATION_SAVE_STEPS STEPS_FROM_SECONDS(10)
// Days of world time of the headless run with the raiders in: two weeks, long enough
// for some to fall.
#define TEST_SIMULATION_HEADLESS_FIGHT_DAYS (2 * CALENDAR_DAYS_PER_WEEK)

// ----------------------------------------------------------------------------
// Record:  TestSpawnRecord
// Purpose: Row type of TEST_SPAWN_TABLE.
// ----------------------------------------------------------------------------
typedef struct TestSpawnRecord
{
    // Key of the actor.
    s32 actor_id;

    // Nation of the actor.
    NationType nation_type;

    // Spawn position along X.
    s32 x;

    // Spawn position along Y.
    s32 y;

    // Spawn position along Z.
    s32 z;
} TestSpawnRecord;

// ----------------------------------------------------------------------------
// Reference: TEST_SPAWN_TABLE
// Purpose:   The initial population, recorded from the log of an earlier
//            build of the application (logs/engine_2026_11_24_17_39_46.log).
//            population_init must reproduce it exactly, which pins down the
//            random number generator, the integer distribution and the
//            order in which the nations are spawned. The agents' keys are one
//            lower than the log's, since the player's judge no longer comes first:
//            every nation's judge comes after the agents, drawing no random numbers,
//            and stands at its home until the player chooses one.
// Key:       actor_id
// Order:     rows in actor_id order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const TestSpawnRecord TEST_SPAWN_TABLE[TEST_SPAWN_COUNT] =
{
    {  0, NATION_TYPE_WOLF, 204, 130, 99 },
    {  1, NATION_TYPE_WOLF, 208, 129, 99 },
    {  2, NATION_TYPE_WOLF, 211, 124, 99 },
    {  3, NATION_TYPE_WOLF, 207, 132, 99 },
    {  4, NATION_TYPE_WOLF, 208, 123, 99 },
    {  5, NATION_TYPE_WOLF, 210, 122, 99 },
    {  6, NATION_TYPE_WOLF, 211, 127, 99 },
    {  7, NATION_TYPE_WOLF, 204, 122, 99 },
    {  8, NATION_TYPE_EAGLE,  52, 133, 99 },
    {  9, NATION_TYPE_EAGLE,  42, 122, 99 },
    { 10, NATION_TYPE_EAGLE,  45, 122, 99 },
    { 11, NATION_TYPE_EAGLE,  43, 124, 99 },
    { 12, NATION_TYPE_EAGLE,  50, 123, 99 },
    { 13, NATION_TYPE_EAGLE,  45, 132, 99 },
    { 14, NATION_TYPE_EAGLE,  46, 129, 99 },
    { 15, NATION_TYPE_EAGLE,  44, 131, 99 },
    { 16, NATION_TYPE_LION, 131,  53, 99 },
    { 17, NATION_TYPE_LION, 130,  44, 99 },
    { 18, NATION_TYPE_LION, 130,  53, 99 },
    { 19, NATION_TYPE_LION, 123,  53, 99 },
    { 20, NATION_TYPE_LION, 132,  45, 99 },
    { 21, NATION_TYPE_LION, 126,  44, 99 },
    { 22, NATION_TYPE_LION, 123,  47, 99 },
    { 23, NATION_TYPE_LION, 127,  53, 99 },
    { 24, NATION_TYPE_BEAR, 131, 208, 99 },
    { 25, NATION_TYPE_BEAR, 129, 203, 99 },
    { 26, NATION_TYPE_BEAR, 126, 208, 99 },
    { 27, NATION_TYPE_BEAR, 132, 207, 99 },
    { 28, NATION_TYPE_BEAR, 124, 212, 99 },
    { 29, NATION_TYPE_BEAR, 128, 212, 99 },
    { 30, NATION_TYPE_BEAR, 130, 209, 99 },
    { 31, NATION_TYPE_BEAR, 130, 202, 99 },
    { 32, NATION_TYPE_WOLF, 208, 128, 100 },
    { 33, NATION_TYPE_EAGLE,  48, 128, 100 },
    { 34, NATION_TYPE_LION, 128,  48, 100 },
    { 35, NATION_TYPE_BEAR, 128, 208, 100 }
};

// ----------------------------------------------------------------------------
// Function: test_simulation_population
// Purpose:  Checks the initial population against the recorded spawn table
//           and the relation between the actor and task tables.
// Params:   population - a freshly initialised population
// Returns:  nothing
// Reads:    population, TEST_SPAWN_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_population(const Population *population)
{
    const ActorTable *actor = &population->actor;

    // Everyone of a nation has a name of its gender from its list, and nobody shares
    // one with another of the same nation. Each nation is half men and half women.
    s32 gender_count[NATION_TYPE_COUNT][GENDER_COUNT];

    memset(gender_count, 0, sizeof(gender_count));

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < actor->row_count; ++row)
    {
        const NationType nation = actor->nation_type[row];

        TEST_CHECK(nation < NATION_TYPE_COUNT);
        TEST_CHECK(nation_get_personal_name(nation, actor->name[row]) != NULL);
        TEST_CHECK(actor->gender[row] < GENDER_COUNT);
        TEST_CHECK_S32(NATION_PERSONAL_NAME_GENDER[nation][actor->name[row]], actor->gender[row]);

        ++gender_count[nation][actor->gender[row]];

        for (s32 other = row + 1; other < actor->row_count; ++other)
        {
            TEST_CHECK(
                actor->nation_type[other] != nation ||
                actor->name[other] != actor->name[row]);
        }
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const s32 difference = (
            gender_count[nation][GENDER_MALE] -
            gender_count[nation][GENDER_FEMALE]
        );

        TEST_CHECK(difference >= -1 && difference <= 1);
    }
    TEST_TALLY_END();

    // The agents and judges of the spawn table, then each nation's trader, who has no
    // tasks any more than a judge does.
    TEST_CHECK_S32(actor->row_count, TEST_SPAWN_COUNT + NATION_TYPE_COUNT);
    TEST_CHECK_S32(
        TEST_SPAWN_COUNT,
        NATION_TYPE_COUNT + NATION_TYPE_COUNT * INITIAL_POPULATION_SIZE);
    TEST_CHECK_S32(population->tasks.row_count, actor->row_count - 2 * NATION_TYPE_COUNT);

    TEST_TALLY_BEGIN();
    for (s32 row = TEST_SPAWN_COUNT; row < actor->row_count; ++row)
    {
        const s32 nation = row - TEST_SPAWN_COUNT;

        TEST_CHECK_S32(actor->actor_type[row], ACTOR_TYPE_TRADER);
        TEST_CHECK_S32(actor->nation_type[row], nation);
        TEST_CHECK_S32(population->ship.trader_id[nation], actor->actor_id[row]);
    }
    TEST_TALLY_END();
    TEST_CHECK_S32(population->judge_id, TEST_SPAWN_TABLE[TEST_SPAWN_LION_JUDGE_ROW].actor_id);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < actor->row_count && row < TEST_SPAWN_COUNT; ++row)
    {
        const TestSpawnRecord *spawn = &TEST_SPAWN_TABLE[row];
        const int is_judge = row >= TEST_SPAWN_NATION_JUDGE_ROW;

        TEST_CHECK_S32(actor->actor_id[row], spawn->actor_id);
        TEST_CHECK_S32(actor->nation_type[row], spawn->nation_type);
        TEST_CHECK_F32(actor->position[AXIS_X][row], (f32)spawn->x, 0.0f);
        TEST_CHECK_F32(actor->position[AXIS_Y][row], (f32)spawn->y, 0.0f);
        TEST_CHECK_F32(actor->position[AXIS_Z][row], (f32)spawn->z, 0.0f);
        TEST_CHECK_S32(actor->actor_type[row], is_judge ? ACTOR_TYPE_JUDGE : ACTOR_TYPE_AGENT);
        TEST_CHECK_F32(
            actor->move_speed[row],
            is_judge ? JUDGE_DEFAULT_MOVE_SPEED : ACTOR_DEFAULT_MOVE_SPEED,
            0.0f);
        TEST_CHECK_F32(actor->position_target[AXIS_X][row], actor->position[AXIS_X][row], 0.0f);
        TEST_CHECK_F32(actor->rotation_target[AXIS_Z][row], actor->movement_yaw[row], 0.0f);
        TEST_CHECK(actor->movement_yaw[row] >= 0.0f && actor->movement_yaw[row] <= 360.0f);
        TEST_CHECK_S32(actor->collision_enabled[row], 1);
        TEST_CHECK_S32(actor->is_grounded[row], 0);
    }
    TEST_TALLY_END();

    // Every actor has a body to dress. Each judge wears the crown of its nation, and
    // each agent the hat of its class, or nothing while it has none.
    TEST_CHECK_S32(population->equipment.row_count, actor->row_count);

    s32 judge_count[NATION_TYPE_COUNT];
    memset(judge_count, 0, sizeof(judge_count));

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < actor->row_count; ++row)
    {
        const s32 equipment_row = equipment_table_find_row(
            &population->equipment,
            actor->actor_id[row]);
        const Item *worn = equipment_table_get_worn(
            &population->equipment,
            equipment_row,
            EQUIPMENT_SLOT_HEAD);

        if (actor->actor_type[row] == ACTOR_TYPE_JUDGE)
        {
            ++judge_count[actor->nation_type[row]];

            TEST_CHECK(worn != NULL);

            if (worn != NULL)
            {
                TEST_CHECK_S32(worn->type, ITEM_TYPE_JUDGE_CROWN);
                TEST_CHECK_S32(worn->nation_type, actor->nation_type[row]);
            }
        }
        else if (actor->specialization[row] < SPECIALIZATION_COUNT)
        {
            TEST_CHECK(
                worn != NULL &&
                worn->type == SPECIALIZATION_HAT[actor->specialization[row]]);
        }
        else
        {
            TEST_CHECK(worn == NULL);
        }
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    // Every nation has exactly one judge.
    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        TEST_CHECK_S32(judge_count[row], 1);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    // Exactly the agents steer themselves.
    for (s32 row = 0; row < population->tasks.row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, population->tasks.actor_id[row]);

        TEST_CHECK(actor_row != TABLE_ROW_NONE);
        TEST_CHECK(population->tasks.actor_id[row] != population->judge_id);
        TEST_CHECK_S32(population->tasks.task_count[row], 0);

        if (actor_row != TABLE_ROW_NONE)
        {
            TEST_CHECK_S32(actor->actor_type[actor_row], ACTOR_TYPE_AGENT);
        }
    }
    TEST_TALLY_END();
}

// ----------------------------------------------------------------------------
// Function: test_simulation_add_actor
// Purpose:  Inserts a motionless actor with the judge's collider into a
//           table, for the physics checks.
// Params:   actor    - table to insert into
//           position - position of the new actor
// Returns:  The row of the new actor.
// Reads:    arguments only
// Writes:   actor
// ----------------------------------------------------------------------------
static s32
test_simulation_add_actor(ActorTable *actor,
                          const Vec3 position)
{
    ActorRecord record;

    memset(&record, 0, sizeof(record));

    record.actor_id = sequence_next(&actor->id_sequence);
    record.actor_type = ACTOR_TYPE_AGENT;
    record.nation_type = NATION_TYPE_WOLF;
    record.move_speed = 1.0f;
    record.turn_speed = 5.0f;
    record.position = position;
    record.position_target = position;
    record.collision_enabled = true;
    record.collider_radius = vec3_make(0.30f, 0.30f, 0.90f);

    return actor_table_insert(actor, &record);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_physics
// Purpose:  Checks gravity and motion over the cells on a small hand-built world, as
//           every unit the simulation steers moves: a slab to land on, a wall to walk
//           into and a ceiling to hit.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_physics(void)
{
    static World world;

    world_quit(&world);
    memset(&world, 0, sizeof(world));
    world_init_tables(&world);
    ActorTable actor;
    actor_table_init(&actor, test_get_arena(), 64);

    // A slab whose top surface is at z = 11, a wall at x = 60 and a
    // ceiling whose underside is at z = 15 over part of the slab.
    world_set_shape(
        &world,
        STRUCTURE_SHAPE_CUBE,
        ivec3_make(40, 40, 10),
        ivec3_make(40, 40, 1),
        BLOCK_TYPE_SMOOTH1);
    world_set_shape(
        &world,
        STRUCTURE_SHAPE_CUBE,
        ivec3_make(60, 40, 11),
        ivec3_make(1, 40, 6),
        BLOCK_TYPE_SMOOTH2);
    world_set_shape(
        &world,
        STRUCTURE_SHAPE_CUBE,
        ivec3_make(40, 40, 15),
        ivec3_make(10, 10, 1),
        BLOCK_TYPE_SMOOTH3);

    s32 faller = test_simulation_add_actor(&actor, vec3_make(55.5f, 70.5f, 14.0f));
    s32 walker = test_simulation_add_actor(&actor, vec3_make(55.5f, 60.5f, 11.9f));
    s32 jumper = test_simulation_add_actor(&actor, vec3_make(45.5f, 45.5f, 11.9f));
    s32 diver = test_simulation_add_actor(&actor, vec3_make(50.5f, 70.5f, 200.0f));
    s32 ghost = test_simulation_add_actor(&actor, vec3_make(70.5f, 70.5f, 14.0f));

    actor.velocity[AXIS_X][walker] = 6.0f;
    actor.velocity[AXIS_Z][jumper] = ACTOR_DEFAULT_JUMP_SPEED;
    actor.velocity[AXIS_Z][diver] = -MAX_VELOCITY;
    actor.collision_enabled[ghost] = 0;

    // The first step applies gravity before moving.
    physics_update_actor(&world, &actor, faller);

    TEST_CHECK_F32(
        actor.velocity[AXIS_Z][faller],
        FIXED_FRAME_TIME_32 * FALLING_GRAVITY_MODIFIER * GRAVITY,
        1e-5f);
    TEST_CHECK(actor.position[AXIS_Z][faller] < 14.0f);
    TEST_CHECK_S32(actor.is_grounded[faller], 0);

    for (s32 step = 0; step < STEPS_FROM_SECONDS(4); ++step)
    {
        physics_update_actor(&world, &actor, faller);
        physics_update_actor(&world, &actor, walker);
        physics_update_actor(&world, &actor, jumper);
        physics_update_actor(&world, &actor, diver);
        physics_update_actor(&world, &actor, ghost);
    }

    // The faller rests on the slab: collider bottom exactly on its surface.
    TEST_CHECK_F32(actor.position[AXIS_Z][faller], 11.0f + 0.90f, 0.0f);
    TEST_CHECK_F32(actor.position[AXIS_X][faller], 55.5f, 0.0f);
    TEST_CHECK_F32(actor.velocity[AXIS_Z][faller], 0.0f, 0.0f);
    TEST_CHECK_S32(actor.is_grounded[faller], 1);

    // The walker stops with its middle short of the wall's column and stays
    // grounded; its velocity along X is cleared.
    TEST_CHECK(actor.position[AXIS_X][walker] < 60.0f && actor.position[AXIS_X][walker] > 59.0f);
    TEST_CHECK_F32(actor.velocity[AXIS_X][walker], 0.0f, 0.0f);
    TEST_CHECK_F32(actor.position[AXIS_Z][walker], 11.9f, 1e-5f);
    TEST_CHECK_S32(actor.is_grounded[walker], 1);

    // The jumper hits the ceiling, falls back and lands where it started.
    TEST_CHECK_F32(actor.position[AXIS_Z][jumper], 11.9f, 1e-5f);
    TEST_CHECK_S32(actor.is_grounded[jumper], 1);

    // Even at terminal velocity an actor cannot pass through the slab.
    TEST_CHECK_F32(actor.position[AXIS_Z][diver], 11.9f, 1e-5f);
    TEST_CHECK_S32(actor.is_grounded[diver], 1);

    // Without collision an actor falls through everything.
    TEST_CHECK(actor.position[AXIS_Z][ghost] < 0.0f);
    TEST_CHECK_S32(actor.is_grounded[ghost], 0);

    // Hitting the ceiling stops upward motion at its underside.
    actor.velocity[AXIS_Z][jumper] = ACTOR_DEFAULT_JUMP_SPEED;
    physics_update_actor(&world, &actor, jumper);
    physics_update_actor(&world, &actor, jumper);
    physics_update_actor(&world, &actor, jumper);
    physics_update_actor(&world, &actor, jumper);

    TEST_CHECK(actor.position[AXIS_Z][jumper] <= 15.0f - 0.90f + 1e-5f);
    TEST_CHECK(actor.velocity[AXIS_Z][jumper] <= 0.0f);

    // Sub-stepping: an actor that moves three cells sideways in one step
    // while falling must not skip over a low wall whose top it starts
    // above. The wall occupies x = 30, z = 11 and 12; the actor starts with
    // its collider bottom at 13.2 and sinks below the wall's top before it
    // reaches it, so it must be stopped by the wall's side.
    world_set_shape(
        &world,
        STRUCTURE_SHAPE_CUBE,
        ivec3_make(30, 0, 11),
        ivec3_make(1, 40, 2),
        BLOCK_TYPE_SMOOTH4);

    s32 glider = test_simulation_add_actor(&actor, vec3_make(28.0f, 20.5f, 13.2f + 0.90f));

    actor.velocity[AXIS_X][glider] = 90.0f;
    actor.velocity[AXIS_Z][glider] = -60.0f;

    physics_update_actor(&world, &actor, glider);

    TEST_CHECK(actor.position[AXIS_X][glider] < 30.0f);
    TEST_CHECK_F32(actor.velocity[AXIS_X][glider], 0.0f, 0.0f);
    TEST_CHECK(actor.position[AXIS_Z][glider] - 0.90f < 13.0f);

    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_capsule
// Purpose:  Checks the capsule collider of the actor the player drives on a small
//           hand-built world: it lands, is stopped by a wall and cannot pass through
//           a floor at full speed; and climbing a ladder off the center of the
//           opening in the floor above, it slides into the opening and climbs
//           through, as a unit moving over the cells climbs its own column.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_capsule(void)
{
    static World world;

    world_quit(&world);
    memset(&world, 0, sizeof(world));
    world_init_tables(&world);
    ActorTable actor;
    actor_table_init(&actor, test_get_arena(), 64);

    // A floor whose top is at z = 11, a wall at x = 60, and a floor above whose top
    // is at z = 16, with an opening at x = 45, y = 45 over a ladder that reaches
    // from the lower floor to walking height above the upper one.
    world_set_shape(
        &world,
        STRUCTURE_SHAPE_CUBE,
        ivec3_make(40, 40, 10),
        ivec3_make(40, 40, 1),
        BLOCK_TYPE_SMOOTH1);
    world_set_shape(
        &world,
        STRUCTURE_SHAPE_CUBE,
        ivec3_make(60, 40, 11),
        ivec3_make(1, 40, 6),
        BLOCK_TYPE_SMOOTH2);
    world_set_shape(
        &world,
        STRUCTURE_SHAPE_CUBE,
        ivec3_make(40, 40, 15),
        ivec3_make(10, 10, 1),
        BLOCK_TYPE_SMOOTH3);
    world_set_block(&world, 45, 45, 15, BLOCK_TYPE_NONE);
    ladder_table_add_span(&world.ladder, 45, 45, 11, 16 + WALK_CLEARANCE_Z, DIRECTION_NORTH);

    // Off the opening's center by more than the gap about a collider in it.
    const f32 offset = 0.35f;
    const f32 radius = 0.30f;
    s32 faller = test_simulation_add_actor(&actor, vec3_make(55.5f, 70.5f, 14.0f));
    s32 walker = test_simulation_add_actor(&actor, vec3_make(55.5f, 60.5f, 11.9f));
    s32 diver = test_simulation_add_actor(&actor, vec3_make(50.5f, 70.5f, 200.0f));
    s32 boxed = test_simulation_add_actor(&actor, vec3_make(45.5f + offset, 45.5f, 11.9f));
    s32 climber = test_simulation_add_actor(&actor, vec3_make(45.5f + offset, 45.5f, 11.9f));

    actor.motion[faller] = ACTOR_MOTION_PHYSICS;
    actor.motion[walker] = ACTOR_MOTION_PHYSICS;
    actor.motion[diver] = ACTOR_MOTION_PHYSICS;
    actor.motion[climber] = ACTOR_MOTION_PHYSICS;
    actor.climb_direction[boxed] = 1.0f;
    actor.climb_direction[climber] = 1.0f;
    actor.velocity[AXIS_Z][diver] = -MAX_VELOCITY;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(4); ++step)
    {
        actor.velocity[AXIS_X][walker] = 6.0f;

        physics_update_actor(&world, &actor, faller);
        physics_update_actor(&world, &actor, walker);
        physics_update_actor(&world, &actor, diver);
        physics_update_actor(&world, &actor, boxed);
        physics_update_actor(&world, &actor, climber);
    }

    // It lands on the floor, its bottom on the surface, and stands there.
    TEST_CHECK_F32(actor.position[AXIS_Z][faller], 11.0f + 0.90f, 1e-4f);
    TEST_CHECK_F32(actor.position[AXIS_X][faller], 55.5f, 1e-5f);
    TEST_CHECK_F32(actor.velocity[AXIS_Z][faller], 0.0f, 1e-5f);
    TEST_CHECK_S32(actor.is_grounded[faller], 1);

    // Walking into the wall stops it against the wall, still on the floor.
    TEST_CHECK_F32(actor.position[AXIS_X][walker], 60.0f - radius, 1e-4f);
    TEST_CHECK_F32(actor.position[AXIS_Z][walker], 11.9f, 1e-4f);
    TEST_CHECK_S32(actor.is_grounded[walker], 1);

    // Even at terminal velocity it cannot pass through the floor.
    TEST_CHECK_F32(actor.position[AXIS_Z][diver], 11.9f, 1e-4f);

    // A unit moving over the cells climbs its column, whose middle is the opening, and
    // stands level with the floor above where it began.
    TEST_CHECK_F32(actor.position[AXIS_Z][boxed], 16.0f + 0.90f, 1e-3f);
    TEST_CHECK_F32(actor.position[AXIS_X][boxed], 45.5f + offset, 0.0f);

    // The capsule slides into the opening and climbs through it, to stand level
    // with the floor above, inside the opening's column.
    TEST_CHECK_F32(actor.position[AXIS_Z][climber], 16.0f + 0.90f, 1e-3f);
    TEST_CHECK(actor.position[AXIS_X][climber] + radius <= 46.0f + 1e-4f);
    TEST_CHECK(actor.position[AXIS_X][climber] - radius >= 45.0f - 1e-4f);

    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_ladder
// Purpose:  Checks actors on the elevator's ladder in the real world: nothing
//           collides with it, walking in holds an actor at the height it came in
//           at, climbing moves it only as climb_direction says and stops level
//           with the roof at the top, and it can walk off at the top. Walking off
//           over the open shaft lets it fall.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world.ladder, world.cell.block_type
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_ladder(const World *world)
{
    const f32 center_x = (f32)ELEVATOR_LINK_X + 0.5f;
    const f32 center_y = (f32)ELEVATOR_LINK_Y + 0.5f;
    const f32 radius_z = 0.90f;
    const f32 roof_height = (f32)(ROOF_Z + 1) + radius_z;
    const f32 mid_height = (f32)(world_get_height(3) + 1) + radius_z;
    const f32 base_height = (f32)(world_get_height(0) + 1) + radius_z;

    ActorTable actor;
    actor_table_init(&actor, test_get_arena(), 64);

    s32 row = test_simulation_add_actor(&actor, vec3_make(center_x, center_y - 3.0f, roof_height));

    TEST_TALLY_BEGIN();
    // On the roof's rim it stands on the floor, and it walks straight into the
    // ladder at the height it is at: no collision, and no falling down the shaft.
    for (s32 step = 0; step < STEPS_FROM_SECONDS(1); ++step)
    {
        actor.velocity[AXIS_X][row] = 0.0f;
        actor.velocity[AXIS_Y][row] = 3.0f;

        physics_update_actor(world, &actor, row);

        TEST_CHECK_F32(actor.position[AXIS_Z][row], roof_height, 0.05f);
    }
    TEST_TALLY_END();

    TEST_CHECK_F32(actor.position[AXIS_Y][row], center_y, 1e-3f);
    TEST_CHECK(actor.is_grounded[row]);

    // Inside it, it is held there for as long as it likes.
    actor.velocity[AXIS_Y][row] = 0.0f;

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < STEPS_FROM_SECONDS(4); ++step)
    {
        physics_update_actor(world, &actor, row);

        TEST_CHECK_F32(actor.position[AXIS_Z][row], roof_height, 0.05f);
        TEST_CHECK(actor.is_grounded[row]);
    }
    TEST_TALLY_END();

    // Climbing up from the top goes nowhere: the feet stay level with the roof.
    actor.climb_direction[row] = 1.0f;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(2); ++step)
    {
        physics_update_actor(world, &actor, row);
    }

    TEST_CHECK_F32(actor.position[AXIS_Z][row], roof_height, 1e-3f);

    // Climbing down moves it at the climbing speed, through the floors.
    actor.climb_direction[row] = -1.0f;
    physics_update_actor(world, &actor, row);
    TEST_CHECK_F32(
        actor.position[AXIS_Z][row],
        roof_height - LADDER_CLIMB_SPEED * FIXED_FRAME_TIME_32,
        1e-3f);

    for (
        s32 step = 0;
        step < STEPS_FROM_SECONDS(135) && actor.position[AXIS_Z][row] > mid_height;
        ++step)
    {
        physics_update_actor(world, &actor, row);
    }

    TEST_CHECK(actor.position[AXIS_Z][row] <= mid_height);

    // Letting go of the key holds it at this height, between floors or not.
    {
        const f32 held = actor.position[AXIS_Z][row];

        actor.climb_direction[row] = 0.0f;

        for (s32 step = 0; step < STEPS_FROM_SECONDS(2); ++step)
        {
            physics_update_actor(world, &actor, row);
        }

        TEST_CHECK_F32(actor.position[AXIS_Z][row], held, 1e-3f);
    }

    // At the bottom the floor stops it.
    actor.climb_direction[row] = -1.0f;

    for (s32 step = 0; step < STEPS_FROM_MILLISECONDS(66667); ++step)
    {
        physics_update_actor(world, &actor, row);
    }

    TEST_CHECK_F32(actor.position[AXIS_Z][row], base_height, 1e-3f);

    // Back up to the top, stopping level with the roof.
    actor.climb_direction[row] = 1.0f;

    for (s32 step = 0; step < STEPS_FROM_MILLISECONDS(66667); ++step)
    {
        physics_update_actor(world, &actor, row);
    }

    TEST_CHECK_F32(actor.position[AXIS_Z][row], roof_height, 1e-3f);
    TEST_CHECK_F32(actor.position[AXIS_X][row], center_x, 1e-3f);

    // It walks off onto the rim and is held up by the floor there, not the ladder:
    // climbing does nothing any more.
    for (s32 step = 0; step < STEPS_FROM_SECONDS(1); ++step)
    {
        actor.velocity[AXIS_Y][row] = -3.0f;

        physics_update_actor(world, &actor, row);
    }

    TEST_CHECK(actor.position[AXIS_Y][row] + 0.30f < (f32)ELEVATOR_LINK_Y);
    TEST_CHECK_F32(actor.position[AXIS_Z][row], roof_height, 0.05f);

    actor.velocity[AXIS_Y][row] = 0.0f;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(1); ++step)
    {
        physics_update_actor(world, &actor, row);
    }

    TEST_CHECK_F32(actor.position[AXIS_Z][row], roof_height, 0.05f);

    // Walking off the other way, over the open shaft, it falls.
    actor.climb_direction[row] = 0.0f;
    actor.position[AXIS_Y][row] = center_y;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(1); ++step)
    {
        actor.velocity[AXIS_Y][row] = 3.0f;

        physics_update_actor(world, &actor, row);
    }

    TEST_CHECK(actor.position[AXIS_Y][row] - 0.30f > (f32)(ELEVATOR_LINK_Y + 1));
    TEST_CHECK(actor.position[AXIS_Z][row] < roof_height - 1.0f);

}

// ----------------------------------------------------------------------------
// Function: test_simulation_unsteered
// Purpose:  Checks that an actor with no task row is left alone by the schedule:
//           it keeps the velocity it was given and moves along it, while it
//           still turns towards its target.
// Params:   world - the generated world, needed to run the schedule
// Returns:  nothing
// Reads:    world, WORK_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_unsteered(World *world)
{
    static Population population;
    static Action action;
    ActorTable *actor = &population.actor;

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    random_seed(&population.random, POPULATION_SEED);

    s32 bystander = test_simulation_add_actor(actor, vec3_make(100.5f, 100.5f, (f32)ROOF_Z + 1.9f));
    s32 turner = test_simulation_add_actor(actor, vec3_make(110.5f, 100.5f, (f32)ROOF_Z + 1.9f));

    population.judge_id = actor->actor_id[bystander];

    actor->velocity[AXIS_X][bystander] = 0.25f;
    actor->rotation_target[AXIS_Z][turner] = 90.0f;

    action_init(&action);

    // Most of a second of game time, and then the rest of it.
    const s32 turning_steps = STEPS_FROM_MILLISECONDS(800);
    const s32 total_steps = STEPS_FROM_SECONDS(1);

    for (s32 step = 0; step < turning_steps; ++step)
    {
        action_update(&action, world, &population);
    }

    // Orientation runs on every step: the heading has been turning towards
    // the target all along, without reaching it yet.
    TEST_CHECK(actor->movement_yaw[turner] > 60.0f && actor->movement_yaw[turner] < 90.0f);
    TEST_CHECK_F32(actor->movement_yaw[bystander], 0.0f, 0.0f);

    for (s32 step = turning_steps; step < total_steps; ++step)
    {
        action_update(&action, world, &population);
    }

    TEST_CHECK_F32(actor->velocity[AXIS_X][bystander], 0.25f, 0.0f);
    TEST_CHECK_F32(
        actor->position[AXIS_X][bystander],
        100.5f + (f32)total_steps * FIXED_FRAME_TIME_32 * 0.25f,
        1e-4f);
    TEST_CHECK_S32(actor->is_grounded[bystander], 1);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_schedule
// Purpose:  Checks the work schedule arithmetic and a long run of the whole
//           simulation on the generated world: every actor must end up
//           standing on a block, outside every block and inside the world.
// Params:   world      - the generated world; the simulation must leave it
//                        unchanged
//           population - a freshly initialised population; advanced by
//                        TEST_SIMULATION_STEP_COUNT steps
// Returns:  nothing
// Reads:    world, WORK_TABLE
// Writes:   population; the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_schedule(World *world,
                         Population *population)
{
    static Action action;
    const ActorTable *actor = &population->actor;
    const size_t cell_byte_count = (size_t)WORLD_VOLUME_IN_CELLS * sizeof(BlockType);
    const u64 block_hash_before = test_hash_bytes(
        test_hash_begin(),
        world->cell.block_type,
        cell_byte_count);
    const u32 area_revision_before = world->area.revision;
    s32 moved_count = 0;

    action_init(&action);

    TEST_CHECK(action.tick_count == 0);

    WorkRecord work;
    work.frequency = 4;
    work.phase = 0;
    work.work_function = NULL;

    action.tick_count = 8;
    TEST_CHECK(action_is_due(&action, &work));
    action.tick_count = 9;
    TEST_CHECK(!action_is_due(&action, &work));

    work.phase = 3;
    TEST_CHECK(action_is_due(&action, &work));

    work.frequency = 1;
    TEST_CHECK(action_is_due(&action, &work));

    action.tick_count = 0;

    for (s32 step = 0; step < TEST_SIMULATION_STEP_COUNT; ++step)
    {
        action_update(&action, world, population);
    }

    TEST_CHECK(action.tick_count == TEST_SIMULATION_STEP_COUNT);

    // The scheduled systems read the world but never write to it.
    TEST_CHECK(
        test_hash_bytes(test_hash_begin(), world->cell.block_type, cell_byte_count) ==
        block_hash_before);
    TEST_CHECK(world->area.revision == area_revision_before);

    // The judge has no task row: it only fell straight down at its nation's home,
    // where it was spawned, and stands there facing the tower.
    s32 judge_row = actor_table_find_row(actor, population->judge_id);
    const TestSpawnRecord *judge_spawn = &TEST_SPAWN_TABLE[TEST_SPAWN_LION_JUDGE_ROW];

    TEST_CHECK_F32(actor->position[AXIS_X][judge_row], (f32)judge_spawn->x, 0.0f);
    TEST_CHECK_F32(actor->position[AXIS_Y][judge_row], (f32)judge_spawn->y, 0.0f);
    TEST_CHECK(actor->position[AXIS_Z][judge_row] < (f32)judge_spawn->z);
    TEST_CHECK_S32(actor->is_grounded[judge_row], 1);
    TEST_CHECK_F32(actor->movement_yaw[judge_row], 90.0f, 0.0f);

    TEST_TALLY_BEGIN();
    // The raiders came after the spawned population and the traders, all of them on
    // the tower's floors below the roof, and, of no nation, with no name.
    for (s32 row = TEST_SPAWN_COUNT + NATION_TYPE_COUNT; row < actor->row_count; ++row)
    {
        TEST_CHECK_S32(actor->name[row], ACTOR_NAME_NONE);
        TEST_CHECK(actor->gender[row] < GENDER_COUNT);
        TEST_CHECK_S32(actor->actor_type[row], ACTOR_TYPE_RAIDER);
        TEST_CHECK(actor->position[AXIS_Z][row] < (f32)ROOF_Z);
    }
    TEST_TALLY_END();

    TEST_CHECK(actor->row_count > TEST_SPAWN_COUNT);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < TEST_SPAWN_COUNT; ++row)
    {
        const Vec3 position = actor_table_get_position(actor, row);
        const TestSpawnRecord *spawn = &TEST_SPAWN_TABLE[row];
        const IVec3 feet = world_position_to_cell_coordinate(
            position.x,
            position.y,
            position.z - actor->collider_radius[AXIS_Z][row] - 0.5f);
        const IVec3 body = world_position_to_cell_coordinate(position.x, position.y, position.z);

        TEST_CHECK(world_cell_coordinate_is_valid(body.x, body.y, body.z));
        TEST_CHECK_S32(actor->is_grounded[row], 1);
        TEST_CHECK(!world_is_solid(world, body.x, body.y, body.z));
        TEST_CHECK(actor->movement_yaw[row] >= 0.0f && actor->movement_yaw[row] <= 360.0f);

        // A grounded actor has a block under its collider. Its center may
        // overhang an edge, so the block is searched under the whole
        // footprint of the collider.
        {
            const s32 min_x = (s32)f32_floor(position.x - actor->collider_radius[AXIS_X][row]);
            const s32 max_x = (s32)f32_floor(position.x + actor->collider_radius[AXIS_X][row]);
            const s32 min_y = (s32)f32_floor(position.y - actor->collider_radius[AXIS_Y][row]);
            const s32 max_y = (s32)f32_floor(position.y + actor->collider_radius[AXIS_Y][row]);
            int is_supported = false;

            for (s32 y = min_y; y <= max_y; ++y)
            {
                for (s32 x = min_x; x <= max_x; ++x)
                {
                    is_supported = is_supported || world_is_solid(world, x, y, feet.z);
                }
            }

            TEST_CHECK(is_supported);
        }

        // The other nations' judges have no tasks, so they stay where they landed.
        if (row >= TEST_SPAWN_NATION_JUDGE_ROW)
        {
            TEST_CHECK_F32(position.x, (f32)spawn->x, 0.0f);
            TEST_CHECK_F32(position.y, (f32)spawn->y, 0.0f);
            continue;
        }

        moved_count +=
            f32_abs(position.x - (f32)spawn->x) > 0.5f ||
            f32_abs(position.y - (f32)spawn->y) > 0.5f;
    }
    TEST_TALLY_END();

    // Agents wander: in thirty seconds most of them have left their spawn
    // cell. (The exact paths depend on the platform's math library, so
    // only the tendency is checked.)
    TEST_CHECK(moved_count > (TEST_SPAWN_NATION_JUDGE_ROW - 1) / 2);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_press
// Purpose:  Advances a fake platform by one frame with a given set of held
//           buttons, the way platform_begin_frame would.
// Params:   platform - platform state to advance
//           button_a - first button held this frame, or BUTTON_TYPE_NONE
//           button_b - second button held this frame, or BUTTON_TYPE_NONE
// Returns:  nothing
// Reads:    arguments only
// Writes:   platform.button_current, platform.button_previous,
//           platform.pointer_delta_x, platform.pointer_delta_y
// ----------------------------------------------------------------------------
static void
test_simulation_press(Platform *platform,
                      const ButtonType button_a,
                      const ButtonType button_b)
{
    memcpy(platform->button_previous, platform->button_current, sizeof(platform->button_previous));
    memset(platform->button_current, 0, sizeof(platform->button_current));

    platform->button_current[button_a] = 1;
    platform->button_current[button_b] = 1;
    platform->button_current[BUTTON_TYPE_NONE] = 0;

    platform->pointer_delta_x = 0.0;
    platform->pointer_delta_y = 0.0;
}

// ----------------------------------------------------------------------------
// Function: test_simulation_control
// Purpose:  Checks player control with a fake platform: button edges,
//           driving and turning the judge, jumping, the possession toggle
//           and the free camera.
// Params:   population - a freshly initialised population; modified
// Returns:  nothing
// Reads:    nothing
// Writes:   population; the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_control(Population *population)
{
    static Platform platform;
    static Control control;
    ActorTable *actor = &population->actor;
    const s32 judge_row = actor_table_find_row(actor, population->judge_id);
    // Whether the debug view, and with it the free camera, is on.
    int is_flying = false;

    memset(&platform, 0, sizeof(platform));
    platform.aspect_ratio = 2.0f;

    // Button edges.
    test_simulation_press(&platform, BUTTON_TYPE_W, BUTTON_TYPE_NONE);

    TEST_CHECK(platform_button_is_down(&platform, BUTTON_TYPE_W));
    TEST_CHECK(platform_button_is_pressed(&platform, BUTTON_TYPE_W));
    TEST_CHECK(!platform_button_is_released(&platform, BUTTON_TYPE_W));

    test_simulation_press(&platform, BUTTON_TYPE_W, BUTTON_TYPE_NONE);

    TEST_CHECK(platform_button_is_down(&platform, BUTTON_TYPE_W));
    TEST_CHECK(!platform_button_is_pressed(&platform, BUTTON_TYPE_W));

    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);

    TEST_CHECK(!platform_button_is_down(&platform, BUTTON_TYPE_W));
    TEST_CHECK(platform_button_is_released(&platform, BUTTON_TYPE_W));

    control_init(&control, population);

    TEST_CHECK_S32(control.actor_id, population->judge_id);
    TEST_CHECK_F32(control.view_matrix.entry[0][0], 1.0f, 0.0f);

    // With nothing pressed the camera sits at the judge's eyes and the
    // projection follows the platform's aspect ratio.
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(control.position.x, actor->position[AXIS_X][judge_row], 0.0f);
    TEST_CHECK_F32(control.position.z, actor->position[AXIS_Z][judge_row] + 0.7f, 0.0f);
    TEST_CHECK_F32(
        control.projection_matrix.entry[1][1] / control.projection_matrix.entry[0][0],
        2.0f,
        1e-5f);
    TEST_CHECK_F32(actor->velocity[AXIS_X][judge_row], 0.0f, 0.0f);
    TEST_CHECK_F32(actor->velocity[AXIS_Y][judge_row], 0.0f, 0.0f);

    // The judge the player drives collides as a capsule.
    TEST_CHECK_S32(actor->motion[judge_row], ACTOR_MOTION_PHYSICS);

    // While the menu holds the input, the judge takes no orders, whatever is pressed.
    test_simulation_press(&platform, BUTTON_TYPE_W, BUTTON_TYPE_SPACE);
    control_update(&control, &platform, population, false, is_flying, 1.0f);
    TEST_CHECK_F32(actor->velocity[AXIS_X][judge_row], 0.0f, 0.0f);
    TEST_CHECK_F32(actor->velocity[AXIS_Y][judge_row], 0.0f, 0.0f);
    TEST_CHECK_S32(control.actor_id, population->judge_id);

    // The judge faces +Y (yaw 90): forward is +Y, strafing right is +X,
    // and a diagonal is no faster than a straight line.
    test_simulation_press(&platform, BUTTON_TYPE_W, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(actor->velocity[AXIS_X][judge_row], 0.0f, 1e-5f);
    TEST_CHECK_F32(actor->velocity[AXIS_Y][judge_row], JUDGE_DEFAULT_MOVE_SPEED, 1e-5f);

    test_simulation_press(&platform, BUTTON_TYPE_D, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(actor->velocity[AXIS_X][judge_row], JUDGE_DEFAULT_MOVE_SPEED, 1e-5f);
    TEST_CHECK_F32(actor->velocity[AXIS_Y][judge_row], 0.0f, 1e-5f);

    test_simulation_press(&platform, BUTTON_TYPE_S, BUTTON_TYPE_A);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK(
        actor->velocity[AXIS_X][judge_row] < 0.0f &&
        actor->velocity[AXIS_Y][judge_row] < 0.0f);
    TEST_CHECK_F32(
        actor->velocity[AXIS_X][judge_row] * actor->velocity[AXIS_X][judge_row] +
        actor->velocity[AXIS_Y][judge_row] * actor->velocity[AXIS_Y][judge_row],
        JUDGE_DEFAULT_MOVE_SPEED * JUDGE_DEFAULT_MOVE_SPEED, 1e-3f
    );

    // Pointer motion turns the rotation target while moving forward.
    test_simulation_press(&platform, BUTTON_TYPE_W, BUTTON_TYPE_NONE);
    platform.pointer_delta_x = 100.0;
    platform.pointer_delta_y = -50.0;
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(actor->velocity[AXIS_Y][judge_row], JUDGE_DEFAULT_MOVE_SPEED, 1e-5f);
    TEST_CHECK_F32(
        actor->rotation_target[AXIS_Z][judge_row],
        90.0f - 100.0f * CAMERA_SENSITIVITY_X,
        1e-4f);
    TEST_CHECK_F32(actor->rotation_target[AXIS_X][judge_row], 50.0f * CAMERA_SENSITIVITY_Y, 1e-4f);
    TEST_CHECK_F32(control.rotation.z, actor->rotation_target[AXIS_Z][judge_row], 0.0f);

    // Pitch is limited.
    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    platform.pointer_delta_y = -10000.0;
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(actor->rotation_target[AXIS_X][judge_row], CAMERA_PITCH_LIMIT, 0.0f);

    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    platform.pointer_delta_y = 30000.0;
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(actor->rotation_target[AXIS_X][judge_row], -CAMERA_PITCH_LIMIT, 0.0f);

    // Pointer motion below the dead zone is ignored.
    Vec3 before = actor_table_get_rotation_target(actor, judge_row);
    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    platform.pointer_delta_x = 0.000001;
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(actor->rotation_target[AXIS_Z][judge_row], before.z, 0.0f);

    // A jump needs the actor to be grounded and fires on the press only.
    actor->is_grounded[judge_row] = 0;
    test_simulation_press(&platform, BUTTON_TYPE_SPACE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(actor->velocity[AXIS_Z][judge_row], 0.0f, 0.0f);

    actor->is_grounded[judge_row] = 1;
    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);
    test_simulation_press(&platform, BUTTON_TYPE_SPACE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(actor->velocity[AXIS_Z][judge_row], ACTOR_DEFAULT_JUMP_SPEED, 0.0f);

    actor->velocity[AXIS_Z][judge_row] = 1.0f;
    test_simulation_press(&platform, BUTTON_TYPE_SPACE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(actor->velocity[AXIS_Z][judge_row], 1.0f, 0.0f);

    // Asking for the free camera lets go of the judge, which stops where it stands.
    is_flying = true;
    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_S32(control.actor_id, TABLE_KEY_NONE);
    TEST_CHECK_F32(actor->move_speed[judge_row], 0.0f, 0.0f);
    TEST_CHECK_F32(actor->velocity[AXIS_Z][judge_row], 0.0f, 0.0f);
    TEST_CHECK_S32(actor->motion[judge_row], ACTOR_MOTION_GRID);

    // The free camera flies: E raises it, W moves it along its forward
    // direction, and the judge is no longer driven.
    before = control.position;
    test_simulation_press(&platform, BUTTON_TYPE_E, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(control.position.z - before.z, DEBUG_CONTROL_SPEED * FIXED_FRAME_TIME_32, 1e-5f);
    TEST_CHECK_F32(control.position.x, before.x, 1e-5f);

    before = control.position;
    test_simulation_press(&platform, BUTTON_TYPE_W, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(
        vec3_length(vec3_subtract(control.position, before)),
        DEBUG_CONTROL_SPEED * FIXED_FRAME_TIME_32, 1e-4f
    );
    TEST_CHECK_F32(
        vec3_dot(
            vec3_normalize(vec3_subtract(control.position, before)),
            quaternion_get_forward(control.orientation)),
        1.0f, 1e-4f
    );
    TEST_CHECK_F32(actor->velocity[AXIS_Y][judge_row], 0.0f, 0.0f);

    test_simulation_press(&platform, BUTTON_TYPE_Q, BUTTON_TYPE_NONE);
    platform.pointer_delta_x = 10.0;
    before = control.rotation;
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(control.rotation.z, before.z - 10.0f * CAMERA_SENSITIVITY_X, 1e-4f);

    // Leaving it takes the judge back and restores its speed.
    is_flying = false;
    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_S32(control.actor_id, population->judge_id);
    TEST_CHECK_F32(actor->move_speed[judge_row], JUDGE_DEFAULT_MOVE_SPEED, 0.0f);
    TEST_CHECK_F32(control.position.z, actor->position[AXIS_Z][judge_row] + 0.7f, 0.0f);
    TEST_CHECK_S32(actor->motion[judge_row], ACTOR_MOTION_PHYSICS);

    // Driving the judge, E and Q say which way it climbs, for as long as they are
    // held, unless the menu holds the player's input.
    test_simulation_press(&platform, BUTTON_TYPE_E, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);
    TEST_CHECK_F32(actor->climb_direction[judge_row], 1.0f, 0.0f);

    test_simulation_press(&platform, BUTTON_TYPE_Q, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);
    TEST_CHECK_F32(actor->climb_direction[judge_row], -1.0f, 0.0f);

    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);
    TEST_CHECK_F32(actor->climb_direction[judge_row], 0.0f, 0.0f);

    test_simulation_press(&platform, BUTTON_TYPE_E, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, false, is_flying, 1.0f);
    TEST_CHECK_F32(actor->climb_direction[judge_row], 0.0f, 0.0f);

    // Releasing the judge in the middle of a climb leaves it holding still.
    control_update(&control, &platform, population, true, is_flying, 1.0f);
    TEST_CHECK_F32(actor->climb_direction[judge_row], 1.0f, 0.0f);

    is_flying = true;
    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_S32(control.actor_id, TABLE_KEY_NONE);
    TEST_CHECK_F32(actor->climb_direction[judge_row], 0.0f, 0.0f);

    // The free camera does not wait for the menu to let go of the input.
    is_flying = false;
    control_update(&control, &platform, population, false, is_flying, 1.0f);
    TEST_CHECK_S32(control.actor_id, population->judge_id);

    is_flying = true;
    control_update(&control, &platform, population, false, is_flying, 1.0f);
    TEST_CHECK_S32(control.actor_id, TABLE_KEY_NONE);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_clock
// Purpose:  Checks the world clock: a game starts in the morning, a whole day and
//           night takes DAY_STEPS, the daylight blends without a jump all the way
//           round, midday is the brightest and the night dims the world without
//           blacking it out.
// Params:   none
// Returns:  nothing
// Reads:    clock_get_day_share, clock_get_daylight
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_clock(void)
{
    Clock clock;
    clock_init(&clock);

    const f32 start = clock_get_day_share(&clock);

    TEST_CHECK_F32(start, (f32)CALENDAR_START_HOUR / (f32)CALENDAR_HOURS_PER_DAY, 1e-4f);

    // The game begins on the first day of the first year, early in the morning.
    const CalendarDate begun = clock_get_date(&clock);

    TEST_CHECK_S32(begun.year, CALENDAR_FIRST_YEAR);
    TEST_CHECK_S32(begun.month, 0);
    TEST_CHECK_S32(begun.day, 0);
    TEST_CHECK_S32(begun.week_day, 0);
    TEST_CHECK_S32(begun.hour, CALENDAR_START_HOUR);
    TEST_CHECK_S32(begun.minute, 0);
    TEST_CHECK_S32(DAY_STEPS, 9000);

    for (s32 step = 0; step < DAY_STEPS; ++step)
    {
        clock_advance(&clock);
    }

    TEST_CHECK_F32(clock_get_day_share(&clock), start, 1e-4f);
    TEST_CHECK_F32((f32)clock_get_seconds(&clock), (f32)DAY_LENGTH_SECONDS, 1e-3f);

    // A whole day of steps is a whole day of the world.
    TEST_CHECK_S32(clock_get_date(&clock).day, 1);
    TEST_CHECK_S32(clock_get_date(&clock).hour, CALENDAR_START_HOUR);
    TEST_CHECK(
        clock_get_world_seconds(&clock) ==
        (u64)(CALENDAR_START_HOUR + CALENDAR_HOURS_PER_DAY) * 3600u);

    // The step at a time is the first that reaches it.
    const u64 noon = (u64)CALENDAR_SECONDS_PER_DAY + 12u * 3600u + 7u;
    const u64 noon_step = clock_get_step_at(noon);
    Clock probe;
    probe.step = noon_step;
    TEST_CHECK(clock_get_world_seconds(&probe) >= noon);
    probe.step = noon_step - 1;
    TEST_CHECK(clock_get_world_seconds(&probe) < noon);
    TEST_CHECK(clock_get_step_at(0) == 0);

    // Moving to a time of day goes forward to it, and never back.
    const u64 before = clock.step;

    clock_move_to_day_share(&clock, 0.75f);
    TEST_CHECK_F32(clock_get_day_share(&clock), 0.75f, 1e-4f);
    TEST_CHECK(clock.step >= before);

    clock_move_to_day_share(&clock, 0.25f);
    TEST_CHECK_F32(clock_get_day_share(&clock), 0.25f, 1e-4f);
    TEST_CHECK(clock.step > before + (u64)(DAY_STEPS / 2));

    const s32 sample_count = 1000;
    f32 brightest = 0.0f;
    f32 brightest_share = 0.0f;
    f32 darkest = 1.0f;
    s32 smooth_count = 0;
    Daylight previous = clock_get_daylight(-1.0f / (f32)sample_count);

    TEST_TALLY_BEGIN();
    for (s32 sample = 0; sample < sample_count; ++sample)
    {
        const f32 share = (f32)sample / (f32)sample_count;
        const Daylight daylight = clock_get_daylight(share);
        const f32 light = (daylight.light.r + daylight.light.g + daylight.light.b) / 3.0f;
        const f32 change = f32_abs(daylight.light.r - previous.light.r) + f32_abs(
            daylight.cloud_bright.g - previous.cloud_bright.g);

        if (change < 0.02f)
        {
            ++smooth_count;
        }

        if (light > brightest)
        {
            brightest = light;
            brightest_share = share;
        }

        darkest = light < darkest ? light : darkest;

        // The clouds are brighter than their shadows at every moment.
        TEST_CHECK(daylight.cloud_bright.r >= daylight.cloud_dark.r);

        previous = daylight;
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(smooth_count, sample_count);
    TEST_CHECK(brightest_share > 0.45f && brightest_share < 0.65f);
    TEST_CHECK(darkest >= 0.6f);
    TEST_CHECK(darkest <= 0.75f);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_calendar
// Purpose:  Checks the calendar: its months, weeks and New Year Month, leap years,
//           and that a date written from a count of seconds counts back to the
//           same seconds, year after year.
// Params:   none
// Returns:  nothing
// Reads:    calendar_from_seconds, calendar_to_seconds, calendar_format
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_calendar(void)
{
    TEST_CHECK_S32(CALENDAR_MONTH_COUNT, 14);
    TEST_CHECK_S32(CALENDAR_DAYS_PER_WEEK, 7);
    TEST_CHECK_S32(CALENDAR_DAYS_PER_MONTH, 28);
    TEST_CHECK_S32(CALENDAR_DAYS_PER_YEAR, 365);
    TEST_CHECK_S32(calendar_get_month_days(1, CALENDAR_NEW_YEAR_MONTH), 1);
    TEST_CHECK_S32(calendar_get_month_days(4, CALENDAR_NEW_YEAR_MONTH), 2);
    TEST_CHECK(!calendar_is_leap_year(1) && calendar_is_leap_year(4) && calendar_is_leap_year(8));

    // The last moment of the first year, and the first of the second.
    const u64 year_end = (u64)CALENDAR_DAYS_PER_YEAR * (u64)CALENDAR_SECONDS_PER_DAY;
    const CalendarDate last = calendar_from_seconds(year_end - 1u);
    const CalendarDate next = calendar_from_seconds(year_end);

    TEST_CHECK_S32(last.year, 1);
    TEST_CHECK_S32(last.month, CALENDAR_NEW_YEAR_MONTH);
    TEST_CHECK_S32(last.day, 0);
    TEST_CHECK_S32(last.week_day, -1);
    TEST_CHECK_S32(last.hour, 23);
    TEST_CHECK_S32(last.minute, 59);
    TEST_CHECK_S32(last.second, 59);
    TEST_CHECK_S32(next.year, 2);
    TEST_CHECK_S32(next.month, 0);
    TEST_CHECK_S32(next.day, 0);
    TEST_CHECK_S32(next.week_day, 0);

    // Every month starts a week.
    CalendarDate date = next;
    date.month = 5;
    date.day = CALENDAR_DAYS_PER_WEEK + 3;
    TEST_CHECK_S32(calendar_from_seconds(calendar_to_seconds(date)).week_day, 3);

    // The New Year Month of a leap year has a second day.
    date.year = 4;
    date.month = CALENDAR_NEW_YEAR_MONTH;
    date.day = 1;
    date.hour = 6;
    const CalendarDate leap_day = calendar_from_seconds(calendar_to_seconds(date));
    TEST_CHECK_S32(leap_day.year, 4);
    TEST_CHECK_S32(leap_day.month, CALENDAR_NEW_YEAR_MONTH);
    TEST_CHECK_S32(leap_day.day, 1);
    TEST_CHECK_S32(
        calendar_from_seconds(calendar_to_seconds(date) + (u64)CALENDAR_SECONDS_PER_DAY).year,
        5);

    // Dates count back to the seconds they came from, across many years.
    s32 round_trip_count = 0;
    const s32 sample_count = 2000;

    for (s32 sample = 0; sample < sample_count; ++sample)
    {
        const u64 seconds = (u64)sample * 1234567u + (u64)sample * (u64)sample;

        if (calendar_to_seconds(calendar_from_seconds(seconds)) == seconds)
        {
            ++round_trip_count;
        }
    }

    TEST_CHECK_S32(round_trip_count, sample_count);

    char text[CALENDAR_TEXT_CAPACITY];

    calendar_format(next, text, sizeof(text));
    TEST_CHECK(strcmp(text, "Week Day 1, Day 1 of Month 1, Year 2, 00:00") == 0);

    calendar_format(last, text, sizeof(text));
    TEST_CHECK(strcmp(text, "Day 1 of New Year Month, Year 1, 23:59") == 0);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_fast_forward
// Purpose:  Checks fast forwarding: the target starts a day ahead on the hour,
//           its fields move and wrap as the menu moves them, a target that is
//           not ahead does not start, a run goes no faster than its pace, stops
//           exactly at its target and can be stopped part way.
//           It runs a world of its own, so that the shared one stays as the
//           other suites expect it.
// Params:   none
// Returns:  nothing
// Reads:    fast_forward_*
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_fast_forward(void)
{
    static World own_world;
    static Population own_population;
    static Action action;
    World *world = &own_world;
    Population *population = &own_population;

    memset(world, 0, sizeof(*world));
    memset(population, 0, sizeof(*population));
    world_init(world);
    test_init_population(population);
    FastForward fast_forward;
    char line[FAST_FORWARD_STATUS_LINE_COUNT][FAST_FORWARD_STATUS_LINE_CAPACITY];

    action_init(&action);
    fast_forward_init(&fast_forward, &world->clock);

    const CalendarDate now = clock_get_date(&world->clock);
    const u64 now_seconds = clock_get_world_seconds(&world->clock);
    const u64 target_seconds = calendar_to_seconds(fast_forward.target);

    TEST_CHECK(!fast_forward.is_running);
    TEST_CHECK_S32(fast_forward.target.minute, 0);
    TEST_CHECK_S32(fast_forward.target.hour, now.hour);
    TEST_CHECK(target_seconds > now_seconds);
    TEST_CHECK(target_seconds <= now_seconds + (u64)CALENDAR_SECONDS_PER_DAY);

    // Fields wrap within their range, and a day keeps within its month.
    FastForward adjusted = fast_forward;
    adjusted.target.hour = 23;
    fast_forward_adjust_target(&adjusted, FAST_FORWARD_FIELD_HOUR, 1);
    TEST_CHECK_S32(adjusted.target.hour, 0);
    adjusted.target.month = 0;
    fast_forward_adjust_target(&adjusted, FAST_FORWARD_FIELD_MONTH, -1);
    TEST_CHECK_S32(adjusted.target.month, CALENDAR_NEW_YEAR_MONTH);
    adjusted.target.year = 3;
    adjusted.target.month = 12;
    adjusted.target.day = 20;
    fast_forward_adjust_target(&adjusted, FAST_FORWARD_FIELD_MONTH, 1);
    TEST_CHECK_S32(adjusted.target.day, 0);
    adjusted.target.year = CALENDAR_FIRST_YEAR;
    fast_forward_adjust_target(&adjusted, FAST_FORWARD_FIELD_YEAR, -1);
    TEST_CHECK_S32(adjusted.target.year, CALENDAR_FIRST_YEAR);

    // A target behind the clock does not start a run.
    FastForward behind = fast_forward;
    behind.target = calendar_from_seconds(now_seconds > 3600u ? now_seconds - 3600u : 0u);
    TEST_CHECK(!fast_forward_start(&behind, &world->clock));
    TEST_CHECK(!behind.is_running);

    // A run an hour ahead.
    fast_forward.target = calendar_from_seconds(now_seconds - now_seconds % 3600u + 3600u);

    TEST_CHECK(fast_forward_start(&fast_forward, &world->clock));
    TEST_CHECK(fast_forward.is_running);
    TEST_CHECK(fast_forward.target_step > world->clock.step);

    const u64 total = fast_forward.target_step - world->clock.step;

    // A tenth of a second of a run held to its pace takes a twentieth of the steps
    // of a two second run.
    const s32 first = fast_forward_run(&fast_forward, &action, world, population, 0.1, 10.0);
    TEST_CHECK(first >= (s32)(total / 20u) - 1 && first <= (s32)(total / 20u) + 1);

    // The day now stands alone on the first line, its day, month and year only; then
    // the target with its time, the speed as a multiple of real time, and the share
    // of the run complete.
    {
        char now[CALENDAR_TEXT_CAPACITY];
        char complete[FAST_FORWARD_STATUS_LINE_CAPACITY];

        calendar_format_day(clock_get_date(&world->clock), now, sizeof(now));
        fast_forward_format_status(&fast_forward, &world->clock, line);
        SDL_snprintf(
            complete,
            sizeof(complete),
            "%d%% complete",
            (int)(fast_forward_get_progress(&fast_forward, &world->clock) * 100.0f));

        TEST_CHECK(strcmp(line[0], now) == 0);
        TEST_CHECK(strchr(line[0], ':') == NULL);
        TEST_CHECK(strncmp(line[1], "Target:", 7) == 0 && strchr(line[1] + 7, ':') != NULL);
        TEST_CHECK(strstr(line[2], "x real time") != NULL && strstr(line[2], "steps") == NULL);
        TEST_CHECK(strcmp(line[3], complete) == 0);
    }
    TEST_CHECK(fast_forward_get_progress(&fast_forward, &world->clock) > 0.0f);

    // Given time enough, it goes the rest of the way and stops exactly there.
    while (fast_forward.is_running)
    {
        fast_forward_run(&fast_forward, &action, world, population, 10.0, 10.0);
    }

    TEST_CHECK(world->clock.step == fast_forward.target_step);
    TEST_CHECK(clock_get_world_seconds(&world->clock) >= calendar_to_seconds(fast_forward.target));
    TEST_CHECK_F32(fast_forward_get_progress(&fast_forward, &world->clock), 1.0f, 1e-6f);

    // A run can be stopped part way.
    fast_forward_init(&fast_forward, &world->clock);
    TEST_CHECK(fast_forward_start(&fast_forward, &world->clock));
    fast_forward_run(&fast_forward, &action, world, population, 0.01, 10.0);
    fast_forward_stop(&fast_forward);
    TEST_CHECK(!fast_forward.is_running);
    TEST_CHECK(world->clock.step < fast_forward.target_step);

    population_quit(population);
    world_quit(world);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_heap_blocks
// Purpose:  Counts the blocks of the system's heap in use, where the platform tells.
// Params:   none
// Returns:  The number of blocks, or the bytes in use where only that is told; -1
//           where the platform tells neither.
// Reads:    the system's allocator
// Writes:   nothing
// ----------------------------------------------------------------------------
static s64
test_simulation_heap_blocks(void)
{
#if defined(__APPLE__)
    malloc_statistics_t statistics;

    malloc_zone_statistics(NULL, &statistics);

    return (s64)statistics.blocks_in_use;
#elif defined(__GLIBC__)
    const struct mallinfo2 info = mallinfo2();

    return (s64)info.uordblks;
#else
    return -1;
#endif
}

// ----------------------------------------------------------------------------
// Function: test_simulation_memory
// Purpose:  Tests that the simulation takes all of its memory when it starts and
//           none while it runs: through minutes of play, with every tribe at work,
//           the raiders placed and arriving, fights fought and buildings raised,
//           no arena takes another block and the system's heap holds no more than
//           it did once play was under way.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_memory(void)
{
    static World world;
    static Population population;
    static Action action;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));

    world_init(&world);
    test_init_population(&population);
    action_init(&action);

    // The tribes build as well as scavenge, held to no limit, so that rooms are carved
    // and areas added all along.
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        population.nation_plating[nation] = TEST_SIMULATION_MEMORY_PLATING;
        population.nation_structure_limit[nation] = STRUCTURE_CAPACITY;
    }

    // The first steps place the raiders and settle the log's buffers.
    for (s32 step = 0; step < TEST_SIMULATION_MEMORY_WARM_STEPS; ++step)
    {
        action_update(&action, &world, &population);
    }

    const u64 arena_blocks = memory_get_block_count();
    const s64 heap_blocks = test_simulation_heap_blocks();
    const s32 structure_count = population.structure.row_count;

    for (s32 step = 0; step < TEST_SIMULATION_MEMORY_STEPS; ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(memory_get_block_count() == arena_blocks);
    TEST_CHECK(heap_blocks < 0 || test_simulation_heap_blocks() == heap_blocks);

    // There was work for the memory to do.
    TEST_CHECK(population.structure.row_count > structure_count);
    TEST_CHECK(population.actor.row_count > TEST_SPAWN_COUNT);

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_rest
// Purpose:  Tests the actors physics leaves out: a box standing still on a block is
//           left exactly as it is, to the bit, for as long as it stands; once the
//           block under it is gone it falls.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_rest(void)
{
    static World world;

    world_quit(&world);
    memset(&world, 0, sizeof(world));
    world_init_tables(&world);
    ActorTable actor;
    actor_table_init(&actor, test_get_arena(), 64);

    // A slab whose top is at z = 11.
    world_set_shape(
        &world,
        STRUCTURE_SHAPE_CUBE,
        ivec3_make(40, 40, 10),
        ivec3_make(10, 10, 1),
        BLOCK_TYPE_SMOOTH1);

    const s32 stander = test_simulation_add_actor(&actor, vec3_make(45.5f, 45.5f, 13.0f));

    // It lands, and stands.
    for (s32 step = 0; step < STEPS_FROM_SECONDS(2); ++step)
    {
        physics_update_actor(&world, &actor, stander);
    }

    TEST_CHECK_F32(actor.position[AXIS_Z][stander], 11.0f + 0.90f, 0.0f);
    TEST_CHECK_S32(actor.is_grounded[stander], 1);

    const Vec3 rest = actor_table_get_position(&actor, stander);

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < STEPS_FROM_SECONDS(10); ++step)
    {
        physics_update_actor(&world, &actor, stander);

        TEST_CHECK(memcmp(&actor.position[AXIS_X][stander], &rest.x, sizeof(f32)) == 0);
        TEST_CHECK(memcmp(&actor.position[AXIS_Y][stander], &rest.y, sizeof(f32)) == 0);
        TEST_CHECK(memcmp(&actor.position[AXIS_Z][stander], &rest.z, sizeof(f32)) == 0);
        TEST_CHECK_F32(actor.velocity[AXIS_Z][stander], 0.0f, 0.0f);
        TEST_CHECK_S32(actor.is_grounded[stander], 1);
    }
    TEST_TALLY_END();

    // Take the block from under it, and it falls.
    world_set_block(&world, 45, 45, 10, BLOCK_TYPE_NONE);

    for (s32 step = 0; step < STEPS_FROM_MILLISECONDS(500); ++step)
    {
        physics_update_actor(&world, &actor, stander);
    }

    TEST_CHECK(actor.position[AXIS_Z][stander] < 11.0f);
    TEST_CHECK_S32(actor.is_grounded[stander], 0);

    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_facing
// Purpose:  Tests turning: an actor turns to its target, comes to rest on it exactly
//           and is then left alone; a new target sets it turning again.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_facing(void)
{
    static Population population;

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);

    ActorTable *actor = &population.actor;
    const s32 turner = test_simulation_add_actor(actor, vec3_make(10.5f, 10.5f, 10.0f));
    s32 steps = 0;

    actor->rotation_target[AXIS_Z][turner] = 90.0f;

    for (; steps < STEPS_FROM_SECONDS(30) && actor->movement_yaw[turner] != 90.0f; ++steps)
    {
        work_orient(NULL, &population);
    }

    // It came to rest exactly on its heading, after turning a while.
    TEST_CHECK(steps > 1);
    TEST_CHECK_F32(actor->movement_yaw[turner], 90.0f, 0.0f);

    // At rest, it stays so.
    work_orient(NULL, &population);
    TEST_CHECK_F32(actor->movement_yaw[turner], 90.0f, 0.0f);

    // A new target sets it turning.
    actor->rotation_target[AXIS_Z][turner] = 180.0f;
    work_orient(NULL, &population);

    TEST_CHECK(actor->movement_yaw[turner] > 90.0f && actor->movement_yaw[turner] < 180.0f);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_remember
// Purpose:  Tests what is kept to draw between steps: after a step, an actor's
//           previous position and heading are where the step found it.
// Params:   world - the generated world, needed to run the schedule
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_remember(World *world)
{
    static Population population;
    static Action action;

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    action_init(&action);

    ActorTable *actor = &population.actor;
    const s32 walker = test_simulation_add_actor(
        actor,
        vec3_make(100.5f, 100.5f, (f32)ROOF_Z + 1.9f));

    // A new actor is drawn where it is.
    TEST_CHECK_F32(actor->previous_position[AXIS_X][walker], 100.5f, 0.0f);

    actor->velocity[AXIS_X][walker] = 1.0f;
    actor->rotation_target[AXIS_Z][walker] = 45.0f;

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < 3; ++step)
    {
        const Vec3 before = actor_table_get_position(actor, walker);
        const f32 yaw_before = actor->movement_yaw[walker];

        action_update(&action, world, &population);

        TEST_CHECK_F32(actor->previous_position[AXIS_X][walker], before.x, 0.0f);
        TEST_CHECK_F32(actor->previous_position[AXIS_Z][walker], before.z, 0.0f);
        TEST_CHECK_F32(actor->previous_yaw[walker], yaw_before, 0.0f);
        TEST_CHECK(actor->position[AXIS_X][walker] > before.x);
    }
    TEST_TALLY_END();

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_deciding
// Purpose:  Tests the decision steps: in any DECISION_STEPS steps in a row every
//           actor decides exactly once, and the actors' decisions are spread across
//           the steps rather than all made on one.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_deciding(void)
{
    s32 per_step[DECISION_STEPS];

    memset(per_step, 0, sizeof(per_step));

    TEST_TALLY_BEGIN();
    for (s32 actor_id = 0; actor_id < 64; ++actor_id)
    {
        s32 decisions = 0;

        for (u64 step = 1000; step < 1000 + DECISION_STEPS; ++step)
        {
            if (population_is_deciding(step, actor_id))
            {
                ++decisions;
                ++per_step[step - 1000];
            }
        }

        TEST_CHECK_S32(decisions, 1);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < DECISION_STEPS; ++step)
    {
        TEST_CHECK(per_step[step] <= 64 / DECISION_STEPS + 1);
    }
    TEST_TALLY_END();
}

// ----------------------------------------------------------------------------
// Function: test_simulation_length_squared
// Purpose:  Gives the squared length of a vector across the floor.
// Params:   dx - its length along X
//           dy - its length along Y
// Returns:  dx * dx + dy * dy.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
test_simulation_length_squared(const f32 dx,
                               const f32 dy)
{
    return dx * dx + dy * dy;
}

// ----------------------------------------------------------------------------
// Function: test_simulation_trader
// Purpose:  Tests the trader going back aboard: at its post it faces the tower; when
//           the ship starts loading it turns round where it stands, and then walks
//           back to the ship facing it.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_trader(void)
{
    static Population population;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    ShipTable *ship = &population.ship;
    const ActorTable *actor = &population.actor;
    const s32 row = 0;
    const s32 trader = actor_table_find_row(actor, ship->trader_id[row]);
    const s32 turn_steps = (s32)f32_ceil(TRADER_TURN_SHARE * (f32)SHIP_TRADER_WALK_STEPS);

    // The trader is one of its nation's people: in its look, a merchant in the cap of
    // its calling, moved by its ship and nothing else. It is not one of the nation's
    // agents, so nothing counts it among them or plans for it.
    TEST_CHECK(trader != TABLE_ROW_NONE);
    TEST_CHECK_S32(actor->actor_type[trader], ACTOR_TYPE_TRADER);
    TEST_CHECK_S32(actor->nation_type[trader], (NationType)row);
    TEST_CHECK_S32(actor->specialization[trader], SPECIALIZATION_ECONOMIC);
    TEST_CHECK_S32(actor->is_kinematic[trader], 1);
    TEST_CHECK_S32(actor->collision_enabled[trader], 0);
    TEST_CHECK_S32(task_table_find_row(&population.tasks, actor->actor_id[trader]), TABLE_ROW_NONE);
    TEST_CHECK_S32(need_table_find_row(&population.need, actor->actor_id[trader]), TABLE_ROW_NONE);
    TEST_CHECK_S32(population.nation_agent_count[row], INITIAL_POPULATION_SIZE);

    {
        const s32 equipment_row = equipment_table_find_row(
            &population.equipment,
            actor->actor_id[trader]);
        const Item *hat = equipment_table_get_worn(
            &population.equipment,
            equipment_row,
            EQUIPMENT_SLOT_HEAD);

        TEST_CHECK(hat != NULL && hat->type == SPECIALIZATION_HAT[SPECIALIZATION_ECONOMIC]);
    }

    // Each nation has its own.
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const s32 other = actor_table_find_row(actor, ship->trader_id[nation]);

        TEST_CHECK_S32(actor->nation_type[other], nation);
        TEST_CHECK_S32(actor->actor_type[other], ACTOR_TYPE_TRADER);
    }

    // The ship starts loading, its trader at its post facing the tower.
    ship->phase[row] = (u8)SHIP_PHASE_OPEN;
    ship->steps_left[row] = 1;
    trade_update_ships(&population);

    TEST_CHECK_S32(ship->phase[row], SHIP_PHASE_LOADING);

    const f32 post_x = actor->position[AXIS_X][trader];
    const f32 post_y = actor->position[AXIS_Y][trader];
    const f32 facing_ship = ship->yaw[row];

    TEST_CHECK_F32(
        f32_abs(angle_get_shortest_delta(actor->movement_yaw[trader], facing_ship)),
        180.0f,
        1e-3f);

    TEST_TALLY_BEGIN();
    // It turns round where it stands, and only then sets off.
    for (s32 step = 1; step <= turn_steps; ++step)
    {
        trade_update_ships(&population);

        if ((f32)step <= TRADER_TURN_SHARE * (f32)SHIP_TRADER_WALK_STEPS)
        {
            TEST_CHECK_F32(actor->position[AXIS_X][trader], post_x, 1e-4f);
            TEST_CHECK_F32(actor->position[AXIS_Y][trader], post_y, 1e-4f);
            TEST_CHECK(
                f32_abs(angle_get_shortest_delta(actor->movement_yaw[trader], facing_ship)) > 0.0f);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK_F32(angle_get_shortest_delta(actor->movement_yaw[trader], facing_ship), 0.0f, 1e-3f);

    // Then it walks back aboard facing the ship, getting nearer it every step.
    f32 last = test_simulation_length_squared(
        actor->position[AXIS_X][trader] - ship->position[AXIS_X][row],
        actor->position[AXIS_Y][trader] - ship->position[AXIS_Y][row]);

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < 5; ++step)
    {
        trade_update_ships(&population);

        const f32 now = test_simulation_length_squared(
            actor->position[AXIS_X][trader] - ship->position[AXIS_X][row],
            actor->position[AXIS_Y][trader] - ship->position[AXIS_Y][row]);

        TEST_CHECK(now < last);
        TEST_CHECK_F32(
            angle_get_shortest_delta(actor->movement_yaw[trader], facing_ship),
            0.0f,
            1e-3f);
        last = now;
    }
    TEST_TALLY_END();

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_task_rounds
// Purpose:  Tests that an agent loses no step between tasks: tasks that finish in a
//           step hand on to the next in the same step, so two short pauses and the
//           start of a longer one all pass in one step.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_task_rounds(World *world)
{
    static Population population;

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);

    const s32 agent = test_simulation_add_actor(
        &population.actor,
        vec3_make(100.5f, 100.5f, (f32)ROOF_Z + 1.9f));
    const s32 row = task_table_insert(&population.tasks, population.actor.actor_id[agent]);

    task_table_append(&population.tasks, row, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, 1);
    task_table_append(&population.tasks, row, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, 1);
    task_table_append(&population.tasks, row, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, 10);

    task_update(world, &population);

    TEST_CHECK_S32(population.tasks.task_count[row], 1);
    TEST_CHECK_S32(population.tasks.counter[row * TASK_CAPACITY], 9);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_choose_nation
// Purpose:  Tests the start of a game: until the player chooses a tribe every judge
//           rules for itself and none is the player's; choosing one gives the player
//           that tribe's judge, standing at its home, and leaves the others to rule.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_choose_nation(void)
{
    static Population population;

    memset(&population, 0, sizeof(population));
    population_init(&population);

    TEST_CHECK_S32(population.judge_id, TABLE_KEY_NONE);

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        TEST_CHECK_S32(population.nation_judge_is_ai[nation], 1);
    }
    TEST_TALLY_END();

    population_choose_nation(&population, NATION_TYPE_EAGLE);

    const s32 row = actor_table_find_row(&population.actor, population.judge_id);

    TEST_CHECK(row != TABLE_ROW_NONE);
    TEST_CHECK_S32(population.actor.actor_type[row], ACTOR_TYPE_JUDGE);
    TEST_CHECK_S32(population.actor.nation_type[row], NATION_TYPE_EAGLE);
    TEST_CHECK_S32(rule_get_judge_nation(&population), NATION_TYPE_EAGLE);
    TEST_CHECK_S32(
        population.nation_scavenge_floor[NATION_TYPE_EAGLE],
        ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE);

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        TEST_CHECK_S32(population.nation_judge_is_ai[nation], nation != NATION_TYPE_EAGLE);
    }
    TEST_TALLY_END();

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_same_game
// Purpose:  Checks that two games stand exactly alike: the clock, the blocks of the
//           world, and where every actor is and which way it is headed.
// Params:   world        - one game's world
//           population   - its population
//           other_world  - the other game's world
//           other_population - its population
// Returns:  nothing
// Reads:    the worlds and populations
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_same_game(const World *world,
                          const Population *population,
                          const World *other_world,
                          const Population *other_population)
{
    const ActorTable *actor = &population->actor;
    const ActorTable *other = &other_population->actor;
    const size_t cell_byte_count = (size_t)WORLD_VOLUME_IN_CELLS * sizeof(BlockType);

    TEST_CHECK(world->clock.step == other_world->clock.step);
    TEST_CHECK(test_hash_bytes(test_hash_begin(), world->cell.block_type, cell_byte_count) ==
               test_hash_bytes(test_hash_begin(), other_world->cell.block_type, cell_byte_count));
    TEST_CHECK_S32(other->row_count, actor->row_count);
    TEST_CHECK_S32(other_population->judge_id, population->judge_id);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < actor->row_count && row < other->row_count; ++row)
    {
        TEST_CHECK_S32(other->actor_id[row], actor->actor_id[row]);
        TEST_CHECK_F32(other->position[AXIS_X][row], actor->position[AXIS_X][row], 0.0f);
        TEST_CHECK_F32(other->position[AXIS_Y][row], actor->position[AXIS_Y][row], 0.0f);
        TEST_CHECK_F32(other->position[AXIS_Z][row], actor->position[AXIS_Z][row], 0.0f);
        TEST_CHECK_F32(other->movement_yaw[row], actor->movement_yaw[row], 0.0f);
    }
    TEST_TALLY_END();
}

// ----------------------------------------------------------------------------
// Function: test_simulation_save
// Purpose:  Tests saved games: a game saved part way through and read into another
//           world and population, at other places in memory, is the same game, and
//           goes on exactly as the one saved does. A file cut short is refused
//           without touching the game in hand. A game written to a file is listed in
//           its directory, with its tribe and date, and loads from there.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters; a file in a directory of its own, removed after
// ----------------------------------------------------------------------------
static void
test_simulation_save(void)
{
    static World world;
    static Population population;
    static Action action;
    static Culture culture;
    static World other_world;
    static Population other_population;
    static Action other_action;
    static Culture other_culture;
    const char *directory = "test_saves/";
    char name[SAVE_NAME_CAPACITY];
    char path[CULTURE_PATH_CAPACITY];
    NationType nation = NATION_TYPE_COUNT;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    memset(&other_world, 0, sizeof(other_world));
    memset(&other_population, 0, sizeof(other_population));
    memset(&other_action, 0, sizeof(other_action));
    memset(&other_culture, 0, sizeof(other_culture));

    world_init(&world);
    test_init_population(&population);
    action_init(&action);
    culture_init(&culture, test_get_asset_directory());

    for (s32 step = 0; step < TEST_SIMULATION_SAVE_STEPS; ++step)
    {
        action_update(&action, &world, &population);
    }

    SDL_IOStream *stream = SDL_IOFromDynamicMem();

    TEST_CHECK(save_write_stream(stream, NATION_TYPE_LION, &action, &world, &population, &culture));

    // Read back from its start, it is the same game, in tables of its own.
    SDL_SeekIO(stream, 0, SDL_IO_SEEK_SET);
    TEST_CHECK_S32(
        save_read_stream(
            stream,
            &other_action,
            &other_world,
            &other_population,
            &other_culture,
            &nation),
        SAVE_READ_DONE);
    TEST_CHECK_S32(nation, NATION_TYPE_LION);
    TEST_CHECK(other_world.memory.base != world.memory.base);
    TEST_CHECK(other_population.memory.base != population.memory.base);
    TEST_CHECK(
        (u8 *)other_population.actor.position[AXIS_X] >= other_population.memory.base &&
        (u8 *)other_population.actor.position[AXIS_X] <
        other_population.memory.base + other_population.memory.capacity);
    TEST_CHECK(memcmp(&other_culture, &culture, sizeof(culture)) == 0);
    TEST_CHECK(other_action.tick_count == action.tick_count);

    test_simulation_same_game(&world, &population, &other_world, &other_population);

    // Both go on alike: every random stream and every table came across.
    for (s32 step = 0; step < TEST_SIMULATION_SAVE_STEPS; ++step)
    {
        action_update(&action, &world, &population);
        action_update(&other_action, &other_world, &other_population);
    }

    test_simulation_same_game(&world, &population, &other_world, &other_population);

    // A file cut short is refused, and the game in hand stays as it is.
    {
        const Sint64 size = SDL_GetIOSize(stream);
        const void *bytes = SDL_GetPointerProperty(
            SDL_GetIOProperties(stream),
            SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER,
            NULL);
        SDL_IOStream *short_stream = SDL_IOFromConstMem(bytes, (size_t)size - 1);
        const u8 *base = other_population.memory.base;

        TEST_CHECK_S32(
            save_read_stream(
                short_stream,
                &other_action,
                &other_world,
                &other_population,
                &other_culture,
                &nation),
            SAVE_READ_REFUSED);
        TEST_CHECK(other_population.memory.base == base);

        test_simulation_same_game(&world, &population, &other_world, &other_population);

        SDL_CloseIO(short_stream);
    }

    SDL_CloseIO(stream);

    // Written to a file, it is listed with its tribe and date, and loads.
    {
        SaveList list;

        save_make_name(name, sizeof(name), NATION_TYPE_LION, 0);
        SDL_snprintf(path, sizeof(path), "%s%s", directory, name);

        TEST_CHECK(SDL_strncmp(name, "lion_", 5) == 0);
        TEST_CHECK(save_write_game(path, NATION_TYPE_LION, &action, &world, &population, &culture));

        save_list_scan(&list, directory);

        TEST_CHECK_S32(list.row_count, 1);
        TEST_CHECK(strcmp(list.name[0], name) == 0);
        TEST_CHECK_S32(list.nation[0], NATION_TYPE_LION);
        TEST_CHECK(SDL_strstr(list.date[0], "Year") != NULL);

        TEST_CHECK_S32(
            save_read_game(
                path,
                &other_action,
                &other_world,
                &other_population,
                &other_culture,
                &nation),
            SAVE_READ_DONE);
        test_simulation_same_game(&world, &population, &other_world, &other_population);

        // No directory, no games.
        save_list_scan(&list, NULL);
        TEST_CHECK_S32(list.row_count, 0);

        SDL_RemovePath(path);
        SDL_RemovePath(directory);
    }

    population_quit(&population);
    world_quit(&world);
    population_quit(&other_population);
    world_quit(&other_world);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_headless
// Purpose:  Tests the headless run, which balancing depends on: its command line,
//           good and bad; two short runs with the raiders kept out, which end
//           alike, cover exactly their days, lose nobody and account for every
//           agent; and one with the raiders in, whose tallies of the killed match
//           the bodies lying in the tower and whose births match the children.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_headless(void)
{
    static World world;
    static Population population;
    static Action action;
    HeadlessOptions options;
    HeadlessReport first;
    HeadlessReport second;
    char error[128];

    {
        char *plain[] = { "lastditch" };
        char *full[] = {
            "lastditch",
            "--headless",
            "--days",
            "10",
            "--months",
            "1",
            "--report-days",
            "2",
            "--nation",
            "eagle",
            "--no-raiders"
        };
        char *zero[] = { "lastditch", "--headless", "--days", "0" };
        char *missing[] = { "lastditch", "--headless", "--years" };
        char *nation[] = { "lastditch", "--headless", "--nation", "cat" };
        char *unknown[] = { "lastditch", "--headless", "--fast" };

        TEST_CHECK(!headless_is_requested(1, plain));
        TEST_CHECK(headless_is_requested(11, full));

        TEST_CHECK(headless_parse_options(&options, 1, plain, error, sizeof(error)));
        TEST_CHECK_S32(options.days, HEADLESS_DEFAULT_DAYS);
        TEST_CHECK_S32(options.report_days, HEADLESS_DEFAULT_REPORT_DAYS);
        TEST_CHECK_S32(options.player_nation, NATION_TYPE_NONE);
        TEST_CHECK(options.raiders_are_enabled);

        TEST_CHECK(headless_parse_options(&options, 11, full, error, sizeof(error)));
        TEST_CHECK_S32(options.days, 10 + CALENDAR_DAYS_PER_MONTH);
        TEST_CHECK_S32(options.report_days, 2);
        TEST_CHECK_S32(options.player_nation, NATION_TYPE_EAGLE);
        TEST_CHECK(!options.raiders_are_enabled);

        TEST_CHECK(
            !headless_parse_options(&options, 4, zero, error, sizeof(error)) &&
            error[0] != '\0');
        TEST_CHECK(!headless_parse_options(&options, 3, missing, error, sizeof(error)));
        TEST_CHECK(!headless_parse_options(&options, 4, nation, error, sizeof(error)));
        TEST_CHECK(!headless_parse_options(&options, 3, unknown, error, sizeof(error)));
    }

    headless_set_default_options(&options);
    options.days = 2;
    options.report_days = 1;
    options.raiders_are_enabled = false;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    headless_run(&options, &world, &population, &action, NULL, &first);
    population_quit(&population);
    world_quit(&world);

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    headless_run(&options, &world, &population, &action, NULL, &second);
    population_quit(&population);
    world_quit(&world);

    TEST_CHECK(first.step_count == (u64)(2 * DAY_STEPS));
    TEST_CHECK_S32(first.raider_count, 0);
    TEST_CHECK_S32(first.raider_killed_count, 0);
    TEST_CHECK(memcmp(first.nation, second.nation, sizeof(first.nation)) == 0);

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const HeadlessNationTally *tally = &first.nation[nation];

        TEST_CHECK_S32(tally->killed_count, 0);
        TEST_CHECK_S32(
            tally->agent_count + tally->killed_count + tally->old_age_count - tally->born_count,
            INITIAL_POPULATION_SIZE);
        TEST_CHECK(tally->agent_count >= INITIAL_POPULATION_SIZE);
    }
    TEST_TALLY_END();

    // With the raiders in for long enough that some fall, and too short a time for
    // any body to decay, every death and birth is still to be seen in the tower.
    options.days = TEST_SIMULATION_HEADLESS_FIGHT_DAYS;
    options.report_days = options.days;
    options.raiders_are_enabled = true;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    headless_run(&options, &world, &population, &action, NULL, &first);

    {
        const ActorTable *actor = &population.actor;
        s32 dead[NATION_TYPE_COUNT] = { 0 };
        s32 children[NATION_TYPE_COUNT] = { 0 };
        s32 dead_raiders = 0;

        for (s32 row = 0; row < actor->row_count; ++row)
        {
            const int is_agent = (
                actor->actor_type[row] == ACTOR_TYPE_AGENT &&
                actor->nation_type[row] < NATION_TYPE_COUNT
            );

            if (actor->condition[row] == ACTOR_CONDITION_DEAD)
            {
                dead_raiders += actor->actor_type[row] == ACTOR_TYPE_RAIDER;
                dead[
                    actor->nation_type[row] < NATION_TYPE_COUNT
                    ? actor->nation_type[row]
                    : 0
                ] += is_agent;
            }

            if (is_agent && actor->mother_id[row] != TABLE_KEY_NONE)
            {
                ++children[actor->nation_type[row]];
            }
        }

        TEST_CHECK(first.raider_killed_count > 0);
        TEST_CHECK_S32(first.raider_killed_count, dead_raiders);

        TEST_TALLY_BEGIN();
        for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
        {
            TEST_CHECK_S32(first.nation[nation].killed_count, dead[nation]);
            TEST_CHECK_S32(first.nation[nation].born_count, children[nation]);
            TEST_CHECK(first.nation[nation].old_age_count >= 0);
        }
        TEST_TALLY_END();
    }

    population_quit(&population);
    world_quit(&world);
}

// ----------------------------------------------------------------------------
// Function: test_simulation_determinism
// Purpose:  Tests that the simulation is deterministic: two games begun alike, the
//           raiders and every system at work, stand exactly alike after minutes of
//           play.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_simulation_determinism(void)
{
    static World world;
    static Population population;
    static Action action;
    static World other_world;
    static Population other_population;
    static Action other_action;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    memset(&other_world, 0, sizeof(other_world));
    memset(&other_population, 0, sizeof(other_population));

    world_init(&world);
    test_init_population(&population);
    action_init(&action);
    world_init(&other_world);
    test_init_population(&other_population);
    action_init(&other_action);

    for (s32 step = 0; step < STEPS_FROM_SECONDS(120); ++step)
    {
        action_update(&action, &world, &population);
        action_update(&other_action, &other_world, &other_population);
    }

    test_simulation_same_game(&world, &population, &other_world, &other_population);

    population_quit(&population);
    world_quit(&world);
    population_quit(&other_population);
    world_quit(&other_world);
}

// Documented in tests/test.h.
void
test_simulation_run(void)
{
    static Population population;
    World *world = test_get_world();

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    test_simulation_population(&population);
    test_simulation_clock();
    test_simulation_calendar();
    test_simulation_fast_forward();
    test_simulation_physics();
    test_simulation_rest();
    test_simulation_facing();
    test_simulation_remember(world);
    test_simulation_task_rounds(world);
    test_simulation_deciding();
    test_simulation_trader();
    test_simulation_capsule();
    test_simulation_ladder(world);
    test_simulation_unsteered(world);

    // The schedule runs on the shared world, which the tribes must not change: they
    // stay at home and wander.
    test_keep_tribes_home(&population);
    test_simulation_schedule(world, &population);

    population_quit(&population);

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    test_simulation_control(&population);

    population_quit(&population);

    test_simulation_choose_nation();
    test_simulation_save();
    test_simulation_determinism();
    test_simulation_headless();

    test_simulation_memory();
}
