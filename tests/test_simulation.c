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

#define TEST_SPAWN_COUNT 36
#define TEST_SPAWN_NATION_JUDGE_INDEX 32
#define TEST_SPAWN_LION_JUDGE_INDEX 34
#define TEST_SIMULATION_STEP_COUNT STEPS_FROM_SECONDS(30)
#define TEST_SIMULATION_MEMORY_WARM_STEPS STEPS_FROM_SECONDS(10)
#define TEST_SIMULATION_MEMORY_STEPS STEPS_FROM_SECONDS(300)
#define TEST_SIMULATION_MEMORY_PLATING 100000
#define TEST_SIMULATION_SAVE_STEPS STEPS_FROM_SECONDS(10)
#define TEST_SIMULATION_HEADLESS_FIGHT_DAYS (2 * CALENDAR_DAYS_PER_WEEK)

typedef struct TestSpawnRecord
{
    s32 actor_id;
    NationType nation_type;
    s32 x;
    s32 y;
    s32 z;
} TestSpawnRecord;

static const TestSpawnRecord TEST_SPAWN_RECORD[TEST_SPAWN_COUNT] =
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

static u64
test_simulation_hash_blocks(const World *world)
{
    u64 hash = test_hash_begin();

    for (s32 index = 0; index < WORLD_VOLUME_IN_CELLS; ++index)
    {
        hash = test_hash_bytes(hash, &world->cell[index].block_type, sizeof(BlockType));
    }

    return hash;
}

static void
test_simulation_population(const Population *population)
{
    const AgentList *agents = &population->agents;

    s32 gender_count[NATION_TYPE_COUNT][GENDER_COUNT];

    memset(gender_count, 0, sizeof(gender_count));

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < agents->count; ++index)
    {
        const Agent *agent = &agents->agent[index];
        const NationType nation = agent->nation_type;

        TEST_CHECK(nation < NATION_TYPE_COUNT);
        TEST_CHECK(nation_get_personal_name(nation, agent->name) != NULL);
        TEST_CHECK(agent->gender < GENDER_COUNT);
        TEST_CHECK_S32(NATION_PERSONAL_NAME_GENDER[nation][agent->name], agent->gender);

        ++gender_count[nation][agent->gender];

        for (s32 other_index = index + 1; other_index < agents->count; ++other_index)
        {
            const Agent *other = &agents->agent[other_index];

            TEST_CHECK(
                other->nation_type != nation ||
                other->name != agent->name);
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

    TEST_CHECK_S32(agents->count, TEST_SPAWN_COUNT + NATION_TYPE_COUNT);
    TEST_CHECK_S32(
        TEST_SPAWN_COUNT,
        NATION_TYPE_COUNT + NATION_TYPE_COUNT * INITIAL_POPULATION_SIZE);

    s32 task_agent_count = 0;

    for (s32 index = 0; index < agents->count; ++index)
    {
        task_agent_count += agent_has_tasks(&agents->agent[index]);
    }

    TEST_CHECK_S32(task_agent_count, agents->count - 2 * NATION_TYPE_COUNT);

    TEST_TALLY_BEGIN();
    for (s32 index = TEST_SPAWN_COUNT; index < agents->count; ++index)
    {
        const Agent *agent = &agents->agent[index];
        const s32 nation = index - TEST_SPAWN_COUNT;

        TEST_CHECK_S32(agent->role, AGENT_ROLE_TRADER);
        TEST_CHECK_S32(agent->nation_type, nation);
        TEST_CHECK_S32(population->ship[nation].trader_id, agent->id);
    }
    TEST_TALLY_END();
    TEST_CHECK_S32(population->judge_id, TEST_SPAWN_RECORD[TEST_SPAWN_LION_JUDGE_INDEX].actor_id);

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < agents->count && index < TEST_SPAWN_COUNT; ++index)
    {
        const Agent *agent = &agents->agent[index];
        const TestSpawnRecord *spawn = &TEST_SPAWN_RECORD[index];
        const int is_judge = index >= TEST_SPAWN_NATION_JUDGE_INDEX;

        TEST_CHECK_S32(agent->id, spawn->actor_id);
        TEST_CHECK_S32(agent->nation_type, spawn->nation_type);
        TEST_CHECK_F32(agent->position.x, (f32)spawn->x, 0.0f);
        TEST_CHECK_F32(agent->position.y, (f32)spawn->y, 0.0f);
        TEST_CHECK_F32(agent->position.z, (f32)spawn->z, 0.0f);
        TEST_CHECK_S32(agent->role, is_judge ? AGENT_ROLE_JUDGE : AGENT_ROLE_MEMBER);
        TEST_CHECK_F32(
            agent->move_speed,
            is_judge ? JUDGE_DEFAULT_MOVE_SPEED : ACTOR_DEFAULT_MOVE_SPEED,
            0.0f);
        TEST_CHECK_F32(agent->position_target.x, agent->position.x, 0.0f);
        TEST_CHECK_F32(agent->rotation_target.z, agent->movement_yaw, 0.0f);
        TEST_CHECK(agent->movement_yaw >= 0.0f && agent->movement_yaw <= 360.0f);
        TEST_CHECK_S32(agent->collision_enabled, 1);
        TEST_CHECK_S32(agent->is_grounded, 0);
    }
    TEST_TALLY_END();

    s32 judge_count[NATION_TYPE_COUNT];
    memset(judge_count, 0, sizeof(judge_count));

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < agents->count; ++index)
    {
        const Agent *agent = &agents->agent[index];
        const Item *worn = equipment_get_worn(agent, EQUIPMENT_SLOT_HEAD);

        if (agent->role == AGENT_ROLE_JUDGE)
        {
            ++judge_count[agent->nation_type];

            TEST_CHECK(worn != NULL);

            if (worn != NULL)
            {
                TEST_CHECK_S32(worn->type, ITEM_TYPE_JUDGE_CROWN);
                TEST_CHECK_S32(worn->nation_type, agent->nation_type);
            }
        }
        else if (agent->specialization < SPECIALIZATION_COUNT)
        {
            TEST_CHECK(
                worn != NULL &&
                worn->type == SPECIALIZATION_HAT[agent->specialization]);
        }
        else
        {
            TEST_CHECK(worn == NULL);
        }
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < NATION_TYPE_COUNT; ++i)
    {
        TEST_CHECK_S32(judge_count[i], 1);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < agents->count; ++index)
    {
        const Agent *agent = &agents->agent[index];

        if (agent_has_tasks(agent))
        {
            TEST_CHECK(agent->id != population->judge_id);
            TEST_CHECK_S32(agent->task_count, 0);
            TEST_CHECK_S32(agent->role, AGENT_ROLE_MEMBER);
        }
    }
    TEST_TALLY_END();
}

static Agent *
test_simulation_add_actor(AgentList *agents,
                          const Vec3 position)
{
    Agent *agent = agent_list_add(agents, AGENT_ROLE_NONE, NATION_TYPE_WOLF, position, 0.0f);

    agent->move_speed = 1.0f;
    agent->turn_speed = 5.0f;
    agent->collider_radius = vec3_make(0.30f, 0.30f, 0.90f);

    return agent;
}

static void
test_simulation_physics(void)
{
    static World world;

    world_quit(&world);
    memset(&world, 0, sizeof(world));
    world_init_lists(&world);
    AgentList agents;
    agent_list_init(&agents, test_get_arena(), 64);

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

    Agent *faller = test_simulation_add_actor(&agents, vec3_make(55.5f, 70.5f, 14.0f));
    Agent *walker = test_simulation_add_actor(&agents, vec3_make(55.5f, 60.5f, 11.9f));
    Agent *jumper = test_simulation_add_actor(&agents, vec3_make(45.5f, 45.5f, 11.9f));
    Agent *diver = test_simulation_add_actor(&agents, vec3_make(50.5f, 70.5f, 200.0f));
    Agent *ghost = test_simulation_add_actor(&agents, vec3_make(70.5f, 70.5f, 14.0f));

    walker->velocity.x = 6.0f;
    jumper->velocity.z = ACTOR_DEFAULT_JUMP_SPEED;
    diver->velocity.z = -MAX_VELOCITY;
    ghost->collision_enabled = 0;

    physics_update_actor(&world, faller);

    TEST_CHECK_F32(
        faller->velocity.z,
        FIXED_FRAME_TIME_32 * FALLING_GRAVITY_MODIFIER * GRAVITY,
        1e-5f);
    TEST_CHECK(faller->position.z < 14.0f);
    TEST_CHECK_S32(faller->is_grounded, 0);

    for (s32 step = 0; step < STEPS_FROM_SECONDS(4); ++step)
    {
        physics_update_actor(&world, faller);
        physics_update_actor(&world, walker);
        physics_update_actor(&world, jumper);
        physics_update_actor(&world, diver);
        physics_update_actor(&world, ghost);
    }

    TEST_CHECK_F32(faller->position.z, 11.0f + 0.90f, 0.0f);
    TEST_CHECK_F32(faller->position.x, 55.5f, 0.0f);
    TEST_CHECK_F32(faller->velocity.z, 0.0f, 0.0f);
    TEST_CHECK_S32(faller->is_grounded, 1);

    TEST_CHECK(walker->position.x < 60.0f && walker->position.x > 59.0f);
    TEST_CHECK_F32(walker->velocity.x, 0.0f, 0.0f);
    TEST_CHECK_F32(walker->position.z, 11.9f, 1e-5f);
    TEST_CHECK_S32(walker->is_grounded, 1);

    TEST_CHECK_F32(jumper->position.z, 11.9f, 1e-5f);
    TEST_CHECK_S32(jumper->is_grounded, 1);

    TEST_CHECK_F32(diver->position.z, 11.9f, 1e-5f);
    TEST_CHECK_S32(diver->is_grounded, 1);

    TEST_CHECK(ghost->position.z < 0.0f);
    TEST_CHECK_S32(ghost->is_grounded, 0);

    jumper->velocity.z = ACTOR_DEFAULT_JUMP_SPEED;
    physics_update_actor(&world, jumper);
    physics_update_actor(&world, jumper);
    physics_update_actor(&world, jumper);
    physics_update_actor(&world, jumper);

    TEST_CHECK(jumper->position.z <= 15.0f - 0.90f + 1e-5f);
    TEST_CHECK(jumper->velocity.z <= 0.0f);

    world_set_shape(
        &world,
        STRUCTURE_SHAPE_CUBE,
        ivec3_make(30, 0, 11),
        ivec3_make(1, 40, 2),
        BLOCK_TYPE_SMOOTH4);

    Agent *glider = test_simulation_add_actor(&agents, vec3_make(28.0f, 20.5f, 13.2f + 0.90f));

    glider->velocity.x = 90.0f;
    glider->velocity.z = -60.0f;

    physics_update_actor(&world, glider);

    TEST_CHECK(glider->position.x < 30.0f);
    TEST_CHECK_F32(glider->velocity.x, 0.0f, 0.0f);
    TEST_CHECK(glider->position.z - 0.90f < 13.0f);

    world_quit(&world);
}

static void
test_simulation_capsule(void)
{
    static World world;

    world_quit(&world);
    memset(&world, 0, sizeof(world));
    world_init_lists(&world);
    AgentList agents;
    agent_list_init(&agents, test_get_arena(), 64);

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
    ladder_list_add_span(&world.ladder, 45, 45, 11, 16 + WALK_CLEARANCE_Z, DIRECTION_NORTH);

    const f32 offset = 0.35f;
    const f32 radius = 0.30f;
    Agent *faller = test_simulation_add_actor(&agents, vec3_make(55.5f, 70.5f, 14.0f));
    Agent *walker = test_simulation_add_actor(&agents, vec3_make(55.5f, 60.5f, 11.9f));
    Agent *diver = test_simulation_add_actor(&agents, vec3_make(50.5f, 70.5f, 200.0f));
    Agent *boxed = test_simulation_add_actor(&agents, vec3_make(45.5f + offset, 45.5f, 11.9f));
    Agent *climber = test_simulation_add_actor(&agents, vec3_make(45.5f + offset, 45.5f, 11.9f));

    faller->motion = AGENT_MOTION_PHYSICS;
    walker->motion = AGENT_MOTION_PHYSICS;
    diver->motion = AGENT_MOTION_PHYSICS;
    climber->motion = AGENT_MOTION_PHYSICS;
    boxed->climb_direction = 1.0f;
    climber->climb_direction = 1.0f;
    diver->velocity.z = -MAX_VELOCITY;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(4); ++step)
    {
        walker->velocity.x = 6.0f;

        physics_update_actor(&world, faller);
        physics_update_actor(&world, walker);
        physics_update_actor(&world, diver);
        physics_update_actor(&world, boxed);
        physics_update_actor(&world, climber);
    }

    TEST_CHECK_F32(faller->position.z, 11.0f + 0.90f, 1e-4f);
    TEST_CHECK_F32(faller->position.x, 55.5f, 1e-5f);
    TEST_CHECK_F32(faller->velocity.z, 0.0f, 1e-5f);
    TEST_CHECK_S32(faller->is_grounded, 1);

    TEST_CHECK_F32(walker->position.x, 60.0f - radius, 1e-4f);
    TEST_CHECK_F32(walker->position.z, 11.9f, 1e-4f);
    TEST_CHECK_S32(walker->is_grounded, 1);

    TEST_CHECK_F32(diver->position.z, 11.9f, 1e-4f);

    TEST_CHECK_F32(boxed->position.z, 16.0f + 0.90f, 1e-3f);
    TEST_CHECK_F32(boxed->position.x, 45.5f + offset, 0.0f);

    TEST_CHECK_F32(climber->position.z, 16.0f + 0.90f, 1e-3f);
    TEST_CHECK(climber->position.x + radius <= 46.0f + 1e-4f);
    TEST_CHECK(climber->position.x - radius >= 45.0f - 1e-4f);

    world_quit(&world);
}

static void
test_simulation_ladder(const World *world)
{
    const f32 center_x = (f32)ELEVATOR_LINK_X + 0.5f;
    const f32 center_y = (f32)ELEVATOR_LINK_Y + 0.5f;
    const f32 radius_z = 0.90f;
    const f32 roof_height = (f32)(ROOF_Z + 1) + radius_z;
    const f32 mid_height = (f32)(world_get_height(3) + 1) + radius_z;
    const f32 base_height = (f32)(world_get_height(0) + 1) + radius_z;

    AgentList agents;
    agent_list_init(&agents, test_get_arena(), 64);

    Agent *rider = test_simulation_add_actor(
        &agents,
        vec3_make(center_x, center_y - 3.0f, roof_height));

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < STEPS_FROM_SECONDS(1); ++step)
    {
        rider->velocity.x = 0.0f;
        rider->velocity.y = 3.0f;

        physics_update_actor(world, rider);

        TEST_CHECK_F32(rider->position.z, roof_height, 0.05f);
    }
    TEST_TALLY_END();

    TEST_CHECK_F32(rider->position.y, center_y, 1e-3f);
    TEST_CHECK(rider->is_grounded);

    rider->velocity.y = 0.0f;

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < STEPS_FROM_SECONDS(4); ++step)
    {
        physics_update_actor(world, rider);

        TEST_CHECK_F32(rider->position.z, roof_height, 0.05f);
        TEST_CHECK(rider->is_grounded);
    }
    TEST_TALLY_END();

    rider->climb_direction = 1.0f;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(2); ++step)
    {
        physics_update_actor(world, rider);
    }

    TEST_CHECK_F32(rider->position.z, roof_height, 1e-3f);

    rider->climb_direction = -1.0f;
    physics_update_actor(world, rider);
    TEST_CHECK_F32(
        rider->position.z,
        roof_height - LADDER_CLIMB_SPEED * FIXED_FRAME_TIME_32,
        1e-3f);

    for (
        s32 step = 0;
        step < STEPS_FROM_SECONDS(135) && rider->position.z > mid_height;
        ++step)
    {
        physics_update_actor(world, rider);
    }

    TEST_CHECK(rider->position.z <= mid_height);

    {
        const f32 held = rider->position.z;

        rider->climb_direction = 0.0f;

        for (s32 step = 0; step < STEPS_FROM_SECONDS(2); ++step)
        {
            physics_update_actor(world, rider);
        }

        TEST_CHECK_F32(rider->position.z, held, 1e-3f);
    }

    rider->climb_direction = -1.0f;

    for (s32 step = 0; step < STEPS_FROM_MILLISECONDS(66667); ++step)
    {
        physics_update_actor(world, rider);
    }

    TEST_CHECK_F32(rider->position.z, base_height, 1e-3f);

    rider->climb_direction = 1.0f;

    for (s32 step = 0; step < STEPS_FROM_MILLISECONDS(66667); ++step)
    {
        physics_update_actor(world, rider);
    }

    TEST_CHECK_F32(rider->position.z, roof_height, 1e-3f);
    TEST_CHECK_F32(rider->position.x, center_x, 1e-3f);

    for (s32 step = 0; step < STEPS_FROM_SECONDS(1); ++step)
    {
        rider->velocity.y = -3.0f;

        physics_update_actor(world, rider);
    }

    TEST_CHECK(rider->position.y + 0.30f < (f32)ELEVATOR_LINK_Y);
    TEST_CHECK_F32(rider->position.z, roof_height, 0.05f);

    rider->velocity.y = 0.0f;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(1); ++step)
    {
        physics_update_actor(world, rider);
    }

    TEST_CHECK_F32(rider->position.z, roof_height, 0.05f);

    rider->climb_direction = 0.0f;
    rider->position.y = center_y;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(1); ++step)
    {
        rider->velocity.y = 3.0f;

        physics_update_actor(world, rider);
    }

    TEST_CHECK(rider->position.y - 0.30f > (f32)(ELEVATOR_LINK_Y + 1));
    TEST_CHECK(rider->position.z < roof_height - 1.0f);
}

static void
test_simulation_unsteered(World *world)
{
    static Population population;
    static Action action;

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_lists(&population);
    random_seed(&population.random, POPULATION_SEED);

    Agent *bystander = test_simulation_add_actor(
        &population.agents,
        vec3_make(100.5f, 100.5f, (f32)ROOF_Z + 1.9f));
    Agent *turner = test_simulation_add_actor(
        &population.agents,
        vec3_make(110.5f, 100.5f, (f32)ROOF_Z + 1.9f));

    population.judge_id = bystander->id;

    bystander->velocity.x = 0.25f;
    turner->rotation_target.z = 90.0f;

    action_init(&action);

    const s32 turning_steps = STEPS_FROM_MILLISECONDS(800);
    const s32 total_steps = STEPS_FROM_SECONDS(1);

    for (s32 step = 0; step < turning_steps; ++step)
    {
        action_update(&action, world, &population);
    }

    TEST_CHECK(turner->movement_yaw > 60.0f && turner->movement_yaw < 90.0f);
    TEST_CHECK_F32(bystander->movement_yaw, 0.0f, 0.0f);

    for (s32 step = turning_steps; step < total_steps; ++step)
    {
        action_update(&action, world, &population);
    }

    TEST_CHECK_F32(bystander->velocity.x, 0.25f, 0.0f);
    TEST_CHECK_F32(
        bystander->position.x,
        100.5f + (f32)total_steps * FIXED_FRAME_TIME_32 * 0.25f,
        1e-4f);
    TEST_CHECK_S32(bystander->is_grounded, 1);

    population_quit(&population);
}

static void
test_simulation_schedule(World *world,
                         Population *population)
{
    static Action action;
    const AgentList *agents = &population->agents;
    const u64 block_hash_before = test_simulation_hash_blocks(world);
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

    TEST_CHECK(
        test_simulation_hash_blocks(world) == block_hash_before);
    TEST_CHECK(world->area.revision == area_revision_before);

    const Agent *judge = agent_list_find(agents, population->judge_id);
    const TestSpawnRecord *judge_spawn = &TEST_SPAWN_RECORD[TEST_SPAWN_LION_JUDGE_INDEX];

    TEST_CHECK_F32(judge->position.x, (f32)judge_spawn->x, 0.0f);
    TEST_CHECK_F32(judge->position.y, (f32)judge_spawn->y, 0.0f);
    TEST_CHECK(judge->position.z < (f32)judge_spawn->z);
    TEST_CHECK_S32(judge->is_grounded, 1);
    TEST_CHECK_F32(judge->movement_yaw, 90.0f, 0.0f);

    TEST_TALLY_BEGIN();
    for (s32 index = TEST_SPAWN_COUNT + NATION_TYPE_COUNT; index < agents->count; ++index)
    {
        const Agent *agent = &agents->agent[index];

        TEST_CHECK_S32(agent->name, ACTOR_NAME_NONE);
        TEST_CHECK(agent->gender < GENDER_COUNT);
        TEST_CHECK_S32(agent->role, AGENT_ROLE_RAIDER);
        TEST_CHECK(agent->position.z < (f32)ROOF_Z);
    }
    TEST_TALLY_END();

    TEST_CHECK(agents->count > TEST_SPAWN_COUNT);

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < TEST_SPAWN_COUNT; ++i)
    {
        const Agent *agent = &agents->agent[i];
        const Vec3 position = agent->position;
        const TestSpawnRecord *spawn = &TEST_SPAWN_RECORD[i];
        const IVec3 feet = world_position_to_cell_coordinate(
            position.x,
            position.y,
            position.z - agent->collider_radius.z - 0.5f);
        const IVec3 body = world_position_to_cell_coordinate(position.x, position.y, position.z);

        TEST_CHECK(world_cell_coordinate_is_valid(body.x, body.y, body.z));
        TEST_CHECK_S32(agent->is_grounded, 1);
        TEST_CHECK(!world_is_solid(world, body.x, body.y, body.z));
        TEST_CHECK(agent->movement_yaw >= 0.0f && agent->movement_yaw <= 360.0f);

        {
            const s32 min_x = (s32)f32_floor(position.x - agent->collider_radius.x);
            const s32 max_x = (s32)f32_floor(position.x + agent->collider_radius.x);
            const s32 min_y = (s32)f32_floor(position.y - agent->collider_radius.y);
            const s32 max_y = (s32)f32_floor(position.y + agent->collider_radius.y);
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

        if (i >= TEST_SPAWN_NATION_JUDGE_INDEX)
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

    TEST_CHECK(moved_count > (TEST_SPAWN_NATION_JUDGE_INDEX - 1) / 2);
}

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

static void
test_simulation_control(Population *population)
{
    static Platform platform;
    static Control control;
    Agent *judge = agent_list_find(&population->agents, population->judge_id);
    int is_flying = false;

    memset(&platform, 0, sizeof(platform));
    platform.aspect_ratio = 2.0f;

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

    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(control.position.x, judge->position.x, 0.0f);
    TEST_CHECK_F32(control.position.z, judge->position.z + 0.7f, 0.0f);
    TEST_CHECK_F32(
        control.projection_matrix.entry[1][1] / control.projection_matrix.entry[0][0],
        2.0f,
        1e-5f);
    TEST_CHECK_F32(judge->velocity.x, 0.0f, 0.0f);
    TEST_CHECK_F32(judge->velocity.y, 0.0f, 0.0f);

    TEST_CHECK_S32(judge->motion, AGENT_MOTION_PHYSICS);

    test_simulation_press(&platform, BUTTON_TYPE_W, BUTTON_TYPE_SPACE);
    control_update(&control, &platform, population, false, is_flying, 1.0f);
    TEST_CHECK_F32(judge->velocity.x, 0.0f, 0.0f);
    TEST_CHECK_F32(judge->velocity.y, 0.0f, 0.0f);
    TEST_CHECK_S32(control.actor_id, population->judge_id);

    test_simulation_press(&platform, BUTTON_TYPE_W, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(judge->velocity.x, 0.0f, 1e-5f);
    TEST_CHECK_F32(judge->velocity.y, JUDGE_DEFAULT_MOVE_SPEED, 1e-5f);

    test_simulation_press(&platform, BUTTON_TYPE_D, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(judge->velocity.x, JUDGE_DEFAULT_MOVE_SPEED, 1e-5f);
    TEST_CHECK_F32(judge->velocity.y, 0.0f, 1e-5f);

    test_simulation_press(&platform, BUTTON_TYPE_S, BUTTON_TYPE_A);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK(
        judge->velocity.x < 0.0f &&
        judge->velocity.y < 0.0f);
    TEST_CHECK_F32(
        judge->velocity.x * judge->velocity.x +
        judge->velocity.y * judge->velocity.y,
        JUDGE_DEFAULT_MOVE_SPEED * JUDGE_DEFAULT_MOVE_SPEED, 1e-3f
    );

    test_simulation_press(&platform, BUTTON_TYPE_W, BUTTON_TYPE_NONE);
    platform.pointer_delta_x = 100.0;
    platform.pointer_delta_y = -50.0;
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(judge->velocity.y, JUDGE_DEFAULT_MOVE_SPEED, 1e-5f);
    TEST_CHECK_F32(
        judge->rotation_target.z,
        90.0f - 100.0f * CAMERA_SENSITIVITY_X,
        1e-4f);
    TEST_CHECK_F32(judge->rotation_target.x, 50.0f * CAMERA_SENSITIVITY_Y, 1e-4f);
    TEST_CHECK_F32(control.rotation.z, judge->rotation_target.z, 0.0f);

    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    platform.pointer_delta_y = -10000.0;
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(judge->rotation_target.x, CAMERA_PITCH_LIMIT, 0.0f);

    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    platform.pointer_delta_y = 30000.0;
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(judge->rotation_target.x, -CAMERA_PITCH_LIMIT, 0.0f);

    Vec3 before = judge->rotation_target;
    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    platform.pointer_delta_x = 0.000001;
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(judge->rotation_target.z, before.z, 0.0f);

    judge->is_grounded = 0;
    test_simulation_press(&platform, BUTTON_TYPE_SPACE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(judge->velocity.z, 0.0f, 0.0f);

    judge->is_grounded = 1;
    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);
    test_simulation_press(&platform, BUTTON_TYPE_SPACE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(judge->velocity.z, ACTOR_DEFAULT_JUMP_SPEED, 0.0f);

    judge->velocity.z = 1.0f;
    test_simulation_press(&platform, BUTTON_TYPE_SPACE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(judge->velocity.z, 1.0f, 0.0f);

    is_flying = true;
    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_S32(control.actor_id, AGENT_ID_NONE);
    TEST_CHECK_F32(judge->move_speed, 0.0f, 0.0f);
    TEST_CHECK_F32(judge->velocity.z, 0.0f, 0.0f);
    TEST_CHECK_S32(judge->motion, AGENT_MOTION_GRID);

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
    TEST_CHECK_F32(judge->velocity.y, 0.0f, 0.0f);

    test_simulation_press(&platform, BUTTON_TYPE_Q, BUTTON_TYPE_NONE);
    platform.pointer_delta_x = 10.0;
    before = control.rotation;
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_F32(control.rotation.z, before.z - 10.0f * CAMERA_SENSITIVITY_X, 1e-4f);

    is_flying = false;
    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_S32(control.actor_id, population->judge_id);
    TEST_CHECK_F32(judge->move_speed, JUDGE_DEFAULT_MOVE_SPEED, 0.0f);
    TEST_CHECK_F32(control.position.z, judge->position.z + 0.7f, 0.0f);
    TEST_CHECK_S32(judge->motion, AGENT_MOTION_PHYSICS);

    test_simulation_press(&platform, BUTTON_TYPE_E, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);
    TEST_CHECK_F32(judge->climb_direction, 1.0f, 0.0f);

    test_simulation_press(&platform, BUTTON_TYPE_Q, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);
    TEST_CHECK_F32(judge->climb_direction, -1.0f, 0.0f);

    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);
    TEST_CHECK_F32(judge->climb_direction, 0.0f, 0.0f);

    test_simulation_press(&platform, BUTTON_TYPE_E, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, false, is_flying, 1.0f);
    TEST_CHECK_F32(judge->climb_direction, 0.0f, 0.0f);

    control_update(&control, &platform, population, true, is_flying, 1.0f);
    TEST_CHECK_F32(judge->climb_direction, 1.0f, 0.0f);

    is_flying = true;
    test_simulation_press(&platform, BUTTON_TYPE_NONE, BUTTON_TYPE_NONE);
    control_update(&control, &platform, population, true, is_flying, 1.0f);

    TEST_CHECK_S32(control.actor_id, AGENT_ID_NONE);
    TEST_CHECK_F32(judge->climb_direction, 0.0f, 0.0f);

    is_flying = false;
    control_update(&control, &platform, population, false, is_flying, 1.0f);
    TEST_CHECK_S32(control.actor_id, population->judge_id);

    is_flying = true;
    control_update(&control, &platform, population, false, is_flying, 1.0f);
    TEST_CHECK_S32(control.actor_id, AGENT_ID_NONE);
}

static void
test_simulation_clock(void)
{
    Clock clock;
    clock_init(&clock);

    const f32 start = clock_get_day_share(&clock);

    TEST_CHECK_F32(start, (f32)CALENDAR_START_HOUR / (f32)CALENDAR_HOURS_PER_DAY, 1e-4f);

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

    TEST_CHECK_S32(clock_get_date(&clock).day, 1);
    TEST_CHECK_S32(clock_get_date(&clock).hour, CALENDAR_START_HOUR);
    TEST_CHECK(
        clock_get_world_seconds(&clock) ==
        (u64)(CALENDAR_START_HOUR + CALENDAR_HOURS_PER_DAY) * 3600u);

    const u64 noon = (u64)CALENDAR_SECONDS_PER_DAY + 12u * 3600u + 7u;
    const u64 noon_step = clock_get_step_at(noon);
    Clock probe;
    probe.step = noon_step;
    TEST_CHECK(clock_get_world_seconds(&probe) >= noon);
    probe.step = noon_step - 1;
    TEST_CHECK(clock_get_world_seconds(&probe) < noon);
    TEST_CHECK(clock_get_step_at(0) == 0);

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

        TEST_CHECK(daylight.cloud_bright.r >= daylight.cloud_dark.r);

        previous = daylight;
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(smooth_count, sample_count);
    TEST_CHECK(brightest_share > 0.45f && brightest_share < 0.65f);
    TEST_CHECK(darkest >= 0.6f);
    TEST_CHECK(darkest <= 0.75f);
}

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

    CalendarDate date = next;
    date.month = 5;
    date.day = CALENDAR_DAYS_PER_WEEK + 3;
    TEST_CHECK_S32(calendar_from_seconds(calendar_to_seconds(date)).week_day, 3);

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

    FastForward behind = fast_forward;
    behind.target = calendar_from_seconds(now_seconds > 3600u ? now_seconds - 3600u : 0u);
    TEST_CHECK(!fast_forward_start(&behind, &world->clock));
    TEST_CHECK(!behind.is_running);

    fast_forward.target = calendar_from_seconds(now_seconds - now_seconds % 3600u + 3600u);

    TEST_CHECK(fast_forward_start(&fast_forward, &world->clock));
    TEST_CHECK(fast_forward.is_running);
    TEST_CHECK(fast_forward.target_step > world->clock.step);

    const u64 total = fast_forward.target_step - world->clock.step;

    const s32 first = fast_forward_run(&fast_forward, &action, world, population, 0.1, 10.0);
    TEST_CHECK(first >= (s32)(total / 20u) - 1 && first <= (s32)(total / 20u) + 1);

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

    while (fast_forward.is_running)
    {
        fast_forward_run(&fast_forward, &action, world, population, 10.0, 10.0);
    }

    TEST_CHECK(world->clock.step == fast_forward.target_step);
    TEST_CHECK(clock_get_world_seconds(&world->clock) >= calendar_to_seconds(fast_forward.target));
    TEST_CHECK_F32(fast_forward_get_progress(&fast_forward, &world->clock), 1.0f, 1e-6f);

    fast_forward_init(&fast_forward, &world->clock);
    TEST_CHECK(fast_forward_start(&fast_forward, &world->clock));
    fast_forward_run(&fast_forward, &action, world, population, 0.01, 10.0);
    fast_forward_stop(&fast_forward);
    TEST_CHECK(!fast_forward.is_running);
    TEST_CHECK(world->clock.step < fast_forward.target_step);

    population_quit(population);
    world_quit(world);
}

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

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        population.nation_plating[nation] = TEST_SIMULATION_MEMORY_PLATING;
        population.nation_structure_limit[nation] = STRUCTURE_CAPACITY;
    }

    for (s32 step = 0; step < TEST_SIMULATION_MEMORY_WARM_STEPS; ++step)
    {
        action_update(&action, &world, &population);
    }

    const u64 arena_blocks = memory_get_block_count();
    const s64 heap_blocks = test_simulation_heap_blocks();
    const s32 structure_count = population.structures.count;

    for (s32 step = 0; step < TEST_SIMULATION_MEMORY_STEPS; ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(memory_get_block_count() == arena_blocks);
    TEST_CHECK(heap_blocks < 0 || test_simulation_heap_blocks() == heap_blocks);

    TEST_CHECK(population.structures.count > structure_count);
    TEST_CHECK(population.agents.count > TEST_SPAWN_COUNT);

    population_quit(&population);
    world_quit(&world);
}

static void
test_simulation_rest(void)
{
    static World world;

    world_quit(&world);
    memset(&world, 0, sizeof(world));
    world_init_lists(&world);
    AgentList agents;
    agent_list_init(&agents, test_get_arena(), 64);

    world_set_shape(
        &world,
        STRUCTURE_SHAPE_CUBE,
        ivec3_make(40, 40, 10),
        ivec3_make(10, 10, 1),
        BLOCK_TYPE_SMOOTH1);

    Agent *stander = test_simulation_add_actor(&agents, vec3_make(45.5f, 45.5f, 13.0f));

    for (s32 step = 0; step < STEPS_FROM_SECONDS(2); ++step)
    {
        physics_update_actor(&world, stander);
    }

    TEST_CHECK_F32(stander->position.z, 11.0f + 0.90f, 0.0f);
    TEST_CHECK_S32(stander->is_grounded, 1);

    const Vec3 rest = stander->position;

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < STEPS_FROM_SECONDS(10); ++step)
    {
        physics_update_actor(&world, stander);

        TEST_CHECK(memcmp(&stander->position.x, &rest.x, sizeof(f32)) == 0);
        TEST_CHECK(memcmp(&stander->position.y, &rest.y, sizeof(f32)) == 0);
        TEST_CHECK(memcmp(&stander->position.z, &rest.z, sizeof(f32)) == 0);
        TEST_CHECK_F32(stander->velocity.z, 0.0f, 0.0f);
        TEST_CHECK_S32(stander->is_grounded, 1);
    }
    TEST_TALLY_END();

    world_set_block(&world, 45, 45, 10, BLOCK_TYPE_NONE);

    for (s32 step = 0; step < STEPS_FROM_MILLISECONDS(500); ++step)
    {
        physics_update_actor(&world, stander);
    }

    TEST_CHECK(stander->position.z < 11.0f);
    TEST_CHECK_S32(stander->is_grounded, 0);

    world_quit(&world);
}

static void
test_simulation_facing(void)
{
    static Population population;

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_lists(&population);

    Agent *turner = test_simulation_add_actor(&population.agents, vec3_make(10.5f, 10.5f, 10.0f));
    s32 steps = 0;

    turner->rotation_target.z = 90.0f;

    for (; steps < STEPS_FROM_SECONDS(30) && turner->movement_yaw != 90.0f; ++steps)
    {
        work_orient(NULL, &population);
    }

    TEST_CHECK(steps > 1);
    TEST_CHECK_F32(turner->movement_yaw, 90.0f, 0.0f);

    work_orient(NULL, &population);
    TEST_CHECK_F32(turner->movement_yaw, 90.0f, 0.0f);

    turner->rotation_target.z = 180.0f;
    work_orient(NULL, &population);

    TEST_CHECK(turner->movement_yaw > 90.0f && turner->movement_yaw < 180.0f);

    population_quit(&population);
}

static void
test_simulation_remember(World *world)
{
    static Population population;
    static Action action;

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_lists(&population);
    action_init(&action);

    Agent *walker = test_simulation_add_actor(
        &population.agents,
        vec3_make(100.5f, 100.5f, (f32)ROOF_Z + 1.9f));

    TEST_CHECK_F32(walker->previous_position.x, 100.5f, 0.0f);

    walker->velocity.x = 1.0f;
    walker->rotation_target.z = 45.0f;

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < 3; ++step)
    {
        const Vec3 before = walker->position;
        const f32 yaw_before = walker->movement_yaw;

        action_update(&action, world, &population);

        TEST_CHECK_F32(walker->previous_position.x, before.x, 0.0f);
        TEST_CHECK_F32(walker->previous_position.z, before.z, 0.0f);
        TEST_CHECK_F32(walker->previous_yaw, yaw_before, 0.0f);
        TEST_CHECK(walker->position.x > before.x);
    }
    TEST_TALLY_END();

    population_quit(&population);
}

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

static f32
test_simulation_length_squared(const f32 dx,
                               const f32 dy)
{
    return dx * dx + dy * dy;
}

static void
test_simulation_trader(void)
{
    static Population population;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    Ship *ship = population.ship;
    const s32 nation_index = 0;
    Agent *trader = agent_list_find(&population.agents, ship[nation_index].trader_id);
    const s32 turn_steps = (s32)f32_ceil(TRADER_TURN_SHARE * (f32)SHIP_TRADER_WALK_STEPS);

    TEST_CHECK(trader != NULL);
    TEST_CHECK_S32(trader->role, AGENT_ROLE_TRADER);
    TEST_CHECK_S32(trader->nation_type, (NationType)nation_index);
    TEST_CHECK_S32(trader->specialization, SPECIALIZATION_ECONOMIC);
    TEST_CHECK_S32(trader->is_kinematic, 1);
    TEST_CHECK_S32(trader->collision_enabled, 0);
    TEST_CHECK(!agent_has_tasks(trader));
    TEST_CHECK(!agent_has_needs(trader));
    TEST_CHECK_S32(population.nation_agent_count[nation_index], INITIAL_POPULATION_SIZE);

    {
        const Item *hat = equipment_get_worn(trader, EQUIPMENT_SLOT_HEAD);

        TEST_CHECK(hat != NULL && hat->type == SPECIALIZATION_HAT[SPECIALIZATION_ECONOMIC]);
    }

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const Agent *other = agent_list_find(&population.agents, ship[nation].trader_id);

        TEST_CHECK_S32(other->nation_type, nation);
        TEST_CHECK_S32(other->role, AGENT_ROLE_TRADER);
    }

    ship[nation_index].phase = (u8)SHIP_PHASE_OPEN;
    ship[nation_index].steps_left = 1;
    trade_update_ships(&population);

    TEST_CHECK_S32(ship[nation_index].phase, SHIP_PHASE_LOADING);

    const f32 post_x = trader->position.x;
    const f32 post_y = trader->position.y;
    const f32 facing_ship = ship[nation_index].yaw;

    TEST_CHECK_F32(
        f32_abs(angle_get_shortest_delta(trader->movement_yaw, facing_ship)),
        180.0f,
        1e-3f);

    TEST_TALLY_BEGIN();
    for (s32 step = 1; step <= turn_steps; ++step)
    {
        trade_update_ships(&population);

        if ((f32)step <= TRADER_TURN_SHARE * (f32)SHIP_TRADER_WALK_STEPS)
        {
            TEST_CHECK_F32(trader->position.x, post_x, 1e-4f);
            TEST_CHECK_F32(trader->position.y, post_y, 1e-4f);
            TEST_CHECK(
                f32_abs(angle_get_shortest_delta(trader->movement_yaw, facing_ship)) > 0.0f);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK_F32(angle_get_shortest_delta(trader->movement_yaw, facing_ship), 0.0f, 1e-3f);

    f32 last = test_simulation_length_squared(
        trader->position.x - ship[nation_index].position.x,
        trader->position.y - ship[nation_index].position.y);

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < 5; ++step)
    {
        trade_update_ships(&population);

        const f32 now = test_simulation_length_squared(
            trader->position.x - ship[nation_index].position.x,
            trader->position.y - ship[nation_index].position.y);

        TEST_CHECK(now < last);
        TEST_CHECK_F32(
            angle_get_shortest_delta(trader->movement_yaw, facing_ship),
            0.0f,
            1e-3f);
        last = now;
    }
    TEST_TALLY_END();

    population_quit(&population);
}

static void
test_simulation_task_rounds(World *world)
{
    static Population population;

    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_lists(&population);

    Agent *agent = test_simulation_add_actor(
        &population.agents,
        vec3_make(100.5f, 100.5f, (f32)ROOF_Z + 1.9f));

    agent->role = AGENT_ROLE_MEMBER;

    task_append(agent, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, 1);
    task_append(agent, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, 1);
    task_append(agent, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, 10);

    task_update(world, &population);

    TEST_CHECK_S32(agent->task_count, 1);
    TEST_CHECK_S32(agent->task[0].counter, 9);

    population_quit(&population);
}

static void
test_simulation_choose_nation(void)
{
    static Population population;

    memset(&population, 0, sizeof(population));
    population_init(&population);

    TEST_CHECK_S32(population.judge_id, AGENT_ID_NONE);

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        TEST_CHECK_S32(population.nation_judge_is_ai[nation], 1);
    }
    TEST_TALLY_END();

    population_choose_nation(&population, NATION_TYPE_EAGLE);

    const Agent *judge = agent_list_find(&population.agents, population.judge_id);

    TEST_CHECK(judge != NULL);
    TEST_CHECK_S32(judge->role, AGENT_ROLE_JUDGE);
    TEST_CHECK_S32(judge->nation_type, NATION_TYPE_EAGLE);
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

static void
test_simulation_same_game(const World *world,
                          const Population *population,
                          const World *other_world,
                          const Population *other_population)
{
    const AgentList *agents = &population->agents;
    const AgentList *others = &other_population->agents;

    TEST_CHECK(world->clock.step == other_world->clock.step);
    TEST_CHECK(test_simulation_hash_blocks(world) == test_simulation_hash_blocks(other_world));
    TEST_CHECK_S32(others->count, agents->count);
    TEST_CHECK_S32(other_population->judge_id, population->judge_id);

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < agents->count && index < others->count; ++index)
    {
        const Agent *agent = &agents->agent[index];
        const Agent *other = &others->agent[index];

        TEST_CHECK_S32(other->id, agent->id);
        TEST_CHECK_F32(other->position.x, agent->position.x, 0.0f);
        TEST_CHECK_F32(other->position.y, agent->position.y, 0.0f);
        TEST_CHECK_F32(other->position.z, agent->position.z, 0.0f);
        TEST_CHECK_F32(other->movement_yaw, agent->movement_yaw, 0.0f);
    }
    TEST_TALLY_END();
}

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
        (u8 *)other_population.agents.agent >= other_population.memory.base &&
        (u8 *)other_population.agents.agent <
        other_population.memory.base + other_population.memory.capacity);
    TEST_CHECK(memcmp(&other_culture, &culture, sizeof(culture)) == 0);
    TEST_CHECK(other_action.tick_count == action.tick_count);

    test_simulation_same_game(&world, &population, &other_world, &other_population);

    for (s32 step = 0; step < TEST_SIMULATION_SAVE_STEPS; ++step)
    {
        action_update(&action, &world, &population);
        action_update(&other_action, &other_world, &other_population);
    }

    test_simulation_same_game(&world, &population, &other_world, &other_population);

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

    {
        SaveList list;

        save_make_name(name, sizeof(name), NATION_TYPE_LION, 0);
        SDL_snprintf(path, sizeof(path), "%s%s", directory, name);

        TEST_CHECK(SDL_strncmp(name, "lion_", 5) == 0);
        TEST_CHECK(save_write_game(path, NATION_TYPE_LION, &action, &world, &population, &culture));

        save_list_scan(&list, directory);

        TEST_CHECK_S32(list.count, 1);
        TEST_CHECK(strcmp(list.save[0].name, name) == 0);
        TEST_CHECK_S32(list.save[0].nation, NATION_TYPE_LION);
        TEST_CHECK(SDL_strstr(list.save[0].date, "Year") != NULL);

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

        save_list_scan(&list, NULL);
        TEST_CHECK_S32(list.count, 0);

        SDL_RemovePath(path);
        SDL_RemovePath(directory);
    }

    population_quit(&population);
    world_quit(&world);
    population_quit(&other_population);
    world_quit(&other_world);
}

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

    options.days = TEST_SIMULATION_HEADLESS_FIGHT_DAYS;
    options.report_days = options.days;
    options.raiders_are_enabled = true;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    headless_run(&options, &world, &population, &action, NULL, &first);

    {
        const AgentList *agents = &population.agents;
        s32 dead[NATION_TYPE_COUNT] = { 0 };
        s32 children[NATION_TYPE_COUNT] = { 0 };
        s32 dead_raiders = 0;

        for (s32 index = 0; index < agents->count; ++index)
        {
            const Agent *agent = &agents->agent[index];
            const int is_agent = (
                agent->role == AGENT_ROLE_MEMBER &&
                agent->nation_type < NATION_TYPE_COUNT
            );

            if (agent->condition == AGENT_CONDITION_DEAD)
            {
                dead_raiders += agent->role == AGENT_ROLE_RAIDER;
                dead[
                    agent->nation_type < NATION_TYPE_COUNT
                    ? agent->nation_type
                    : 0
                ] += is_agent;
            }

            if (is_agent && agent->mother_id != AGENT_ID_NONE)
            {
                ++children[agent->nation_type];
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
