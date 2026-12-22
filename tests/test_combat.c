#include <string.h>

#include "app/action.h"
#include "app/combat.h"
#include "app/debug.h"
#include "app/navigation.h"
#include "app/population.h"
#include "app/raider.h"
#include "app/world.h"
#include "test.h"

#define TEST_COMBAT_FIGHT_STEPS STEPS_FROM_SECONDS(60)
#define TEST_COMBAT_FIGHT_DISTANCE 4
#define TEST_COMBAT_ROAM_STEPS STEPS_FROM_SECONDS(240)
#define TEST_COMBAT_ARRIVAL_STEPS \
    (RAIDER_ARRIVAL_STEPS + \
     SHUTTLE_FLIGHT_STEPS * 2 + \
     SHUTTLE_UNLOAD_STEPS + \
     STEPS_FROM_SECONDS(2))
#define TEST_COMBAT_TURNOVER_STAY_STEPS STEPS_FROM_SECONDS(120)
#define TEST_COMBAT_TURNOVER_STEPS STEPS_FROM_SECONDS(360)
#define TEST_COMBAT_SURPLUS_STEPS STEPS_FROM_SECONDS(180)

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

    test_keep_tribes_home(population);
}

static Agent *
test_combat_find_agent(Population *population,
                       const ClassType class_type)
{
    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];

        if (
            (agent->role == AGENT_ROLE_MEMBER) &&
            (agent->class_type == (u8)class_type) &&
            (agent->condition == AGENT_CONDITION_ALIVE))
        {
            return agent;
        }
    }

    return NULL;
}

static void
test_combat_place(Population *population,
                  Agent *agent,
                  const s32 x,
                  const s32 y,
                  const s32 floor_number,
                  const f32 yaw)
{
    agent->position.x = (f32)x + 0.5f;
    agent->position.y = (f32)y + 0.5f;
    agent->position.z = (
        (f32)(world_get_height(floor_number) + 1) +
        agent->collider_radius.z
    );
    agent->velocity.x = 0.0f;
    agent->velocity.y = 0.0f;
    agent->velocity.z = 0.0f;
    agent->movement_yaw = yaw;
    agent->rotation_target.z = yaw;
    agent->is_kinematic = 0;

    if (agent_has_tasks(agent))
    {
        navigation_stop(population, agent);

        agent->task_count = 0;
        task_append(agent, TASK_TYPE_IDLE, 0, 0, floor_number, 0);
    }
}

static void
test_combat_find_lane(const World *world,
                      const s32 floor_number,
                      s32 *near_x,
                      s32 *near_y,
                      s32 *far_x,
                      s32 *far_y,
                      f32 *yaw)
{
    const Breach *breach = world->breach;
    const s32 breach_index = floor_number * BREACHES_PER_FLOOR;
    const s32 *normal = DIRECTION_NORMAL[breach[breach_index].direction];

    *near_x = breach[breach_index].x;
    *near_y = breach[breach_index].y;
    *far_x = breach[breach_index].x - normal[AXIS_X] * TEST_COMBAT_FIGHT_DISTANCE;
    *far_y = breach[breach_index].y - normal[AXIS_Y] * TEST_COMBAT_FIGHT_DISTANCE;
    *yaw = f32_to_degrees(f32_atan2((f32)-normal[AXIS_Y], (f32)-normal[AXIS_X]));
    *yaw = *yaw < 0.0f ? *yaw + 360.0f : *yaw;
}

static void
test_combat_gear(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    s32 soldiers = 0;

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < population.agents.count; ++index)
    {
        Agent *agent = &population.agents.agent[index];
        const Item *shield = combat_get_worn(agent, ITEM_TYPE_SHIELD);
        const Item *firearm = combat_get_worn(agent, ITEM_TYPE_FIREARM);
        const int is_soldier = agent->class_type == (u8)CLASS_WARRIOR;

        TEST_CHECK_S32(agent->condition, AGENT_CONDITION_ALIVE);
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

    Agent *soldier = test_combat_find_agent(&population, CLASS_WARRIOR);

    population_set_class(&population, soldier, CLASS_CRAFTSMAN);
    TEST_CHECK(combat_get_worn(soldier, ITEM_TYPE_FIREARM) == NULL);

    population_set_class(&population, soldier, CLASS_WARRIOR);
    TEST_CHECK(combat_get_worn(soldier, ITEM_TYPE_FIREARM) != NULL);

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

static void
test_combat_breaches(void)
{
    const World *world = test_get_world();
    const Breach *breach = world->breach;

    TEST_CHECK_S32(world->breach_count, TOWER_FLOOR_COUNT * BREACHES_PER_FLOOR);

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < world->breach_count; ++i)
    {
        const s32 floor_number = breach[i].floor_number;
        const s32 floor_z = world_get_height(floor_number);
        const s32 *normal = DIRECTION_NORMAL[breach[i].direction];
        const int runs_y = normal[AXIS_X] != 0;

        TEST_CHECK_S32(floor_number, i / BREACHES_PER_FLOOR);
        TEST_CHECK(breach[i].direction < DIRECTION_UP);

        for (s32 other = i - i % BREACHES_PER_FLOOR; other < i; ++other)
        {
            TEST_CHECK(breach[other].direction != breach[i].direction);
        }

        for (s32 width = 0; width < BREACH_WIDTH; ++width)
        {
            const s32 wall_x = breach[i].x + normal[AXIS_X] + (runs_y ? 0 : width);
            const s32 wall_y = breach[i].y + normal[AXIS_Y] + (runs_y ? width : 0);

            TEST_CHECK(wall_x == TOWER_BORDER || wall_x == TOWER_BORDER + TOWER_SIZE - 1 ||
                       wall_y == TOWER_BORDER || wall_y == TOWER_BORDER + TOWER_SIZE - 1);

            for (s32 z = floor_z + 1; z < floor_z + FLOOR_HEIGHT; ++z)
            {
                TEST_CHECK(!world_is_solid(world, wall_x, wall_y, z));
            }
        }

        TEST_CHECK(world_is_standable(world, breach[i].x, breach[i].y, floor_number));
        TEST_CHECK(
            world_find_area(world, breach[i].x, breach[i].y, floor_number) != NULL);
    }
    TEST_TALLY_END();
}

static void
test_combat_placing(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    const AgentList *agents = &population.agents;
    const s32 tribal_count = agents->count;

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
    TEST_CHECK_S32(agents->count, tribal_count + total);

    TEST_TALLY_BEGIN();
    for (s32 index = tribal_count; index < agents->count; ++index)
    {
        Agent *agent = &population.agents.agent[index];
        const s32 floor_number = agent->home_floor;
        const Item *firearm = combat_get_worn(agent, ITEM_TYPE_FIREARM);
        const Item *shield = combat_get_worn(agent, ITEM_TYPE_SHIELD);

        TEST_CHECK_S32(agent->role, AGENT_ROLE_RAIDER);
        TEST_CHECK_S32(agent->nation_type, NATION_TYPE_NONE);
        TEST_CHECK_S32(world_get_floor((s32)f32_floor(agent->position.z)), floor_number);
        TEST_CHECK_S32(agent->level, raider_get_floor_level(floor_number));
        TEST_CHECK(firearm != NULL && shield != NULL);
        TEST_CHECK_F32(
            firearm != NULL ? firearm->strength : 0.0f,
            combat_make_firearm(agent->level).strength,
            0.0f);
        TEST_CHECK_F32(
            shield != NULL ? shield->strength : 0.0f,
            combat_make_shield(agent->level).strength,
            0.0f);
    }
    TEST_TALLY_END();

    population_quit(&population);
    world_quit(&world);
}

static void
test_combat_shield(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    population.raiders_are_enabled = 0;

    Agent *agent = test_combat_find_agent(&population, CLASS_PROPHET);
    Agent *shooter = raider_spawn(
        &population,
        ROOF_FLOOR_NUMBER - 1,
        world.breach[0].x,
        world.breach[0].y,
        0.0f);
    Item *shield = combat_get_worn(agent, ITEM_TYPE_SHIELD);
    const f32 strength = shield->strength;

    for (s32 step = 0; step < STEPS_FROM_MILLISECONDS(333); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(agent->task_count > 0);

    combat_strike(&population, agent, shooter, strength * 0.25f, 0);
    TEST_CHECK_F32(shield->amount, 0.75f, 1e-5f);
    TEST_CHECK_S32(agent->condition, AGENT_CONDITION_ALIVE);

    combat_strike(&population, agent, shooter, strength, 0);
    TEST_CHECK_F32(shield->amount, 0.0f, 0.0f);
    TEST_CHECK_S32(agent->condition, AGENT_CONDITION_ALIVE);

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
    TEST_CHECK_S32(agent->condition, AGENT_CONDITION_ALIVE);

    combat_strike(&population, agent, shooter, 1.0f, 0);
    TEST_CHECK_S32(agent->condition, AGENT_CONDITION_DEAD);
    TEST_CHECK_S32(agent->task_count, 0);

    const Vec3 where = agent->position;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(4); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_S32(agent->task_count, 0);
    TEST_CHECK_F32(agent->position.x, where.x, 1e-4f);
    TEST_CHECK_F32(agent->position.y, where.y, 1e-4f);

    population_quit(&population);
    world_quit(&world);
}

static void
test_combat_fight(const s32 floor_number,
                  const int raider_wins)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    population.raiders_are_enabled = 0;

    s32 near_x;
    s32 near_y;
    s32 far_x;
    s32 far_y;
    f32 yaw;

    test_combat_find_lane(&world, floor_number, &near_x, &near_y, &far_x, &far_y, &yaw);

    TEST_CHECK(world_is_standable(&world, far_x, far_y, floor_number));

    Agent *soldier = test_combat_find_agent(&population, CLASS_WARRIOR);
    Agent *raider = raider_spawn(&population, floor_number, near_x, near_y, yaw);

    test_combat_place(&population, soldier, far_x, far_y, floor_number, yaw + 180.0f);
    test_combat_place(&population, raider, near_x, near_y, floor_number, yaw);

    int saw_projectile = false;
    s32 step = 0;

    for (; step < TEST_COMBAT_FIGHT_STEPS; ++step)
    {
        action_update(&action, &world, &population);

        for (s32 slot = 0; slot < PROJECTILE_CAPACITY; ++slot)
        {
            saw_projectile = saw_projectile || population.projectile[slot].is_active;
        }

        if (
            (soldier->condition != AGENT_CONDITION_ALIVE) ||
            (raider->condition != AGENT_CONDITION_ALIVE))
        {
            break;
        }
    }

    TEST_CHECK(saw_projectile);
    TEST_CHECK(step < TEST_COMBAT_FIGHT_STEPS);
    TEST_CHECK_S32(
        raider->condition,
        raider_wins ? AGENT_CONDITION_ALIVE : AGENT_CONDITION_DEAD);
    TEST_CHECK_S32(
        soldier->condition,
        raider_wins ? AGENT_CONDITION_DEAD : AGENT_CONDITION_ALIVE);

    const Item *shield = combat_get_worn(raider_wins ? raider : soldier,
        ITEM_TYPE_SHIELD);

    TEST_CHECK(shield != NULL && shield->amount < 1.0f);

    population_quit(&population);
    world_quit(&world);
}

static void
test_combat_roaming(void)
{
    static World world;
    static Population population;
    static Action action;
    static f32 start_x[1024];
    static f32 start_y[1024];

    test_combat_start(&world, &population, &action);

    const AgentList *agents = &population.agents;
    const s32 tribal_count = agents->count;
    s32 wrong_floor_count = 0;
    s32 moved = 0;

    action_update(&action, &world, &population);

    for (s32 index = tribal_count; index < agents->count && index < 1024; ++index)
    {
        start_x[index] = agents->agent[index].position.x;
        start_y[index] = agents->agent[index].position.y;
    }

    for (s32 step = 0; step < TEST_COMBAT_ROAM_STEPS; ++step)
    {
        action_update(&action, &world, &population);

        for (s32 index = tribal_count;
             index < agents->count && step % STEPS_FROM_SECONDS(2) == 0;
             ++index)
        {
            const Agent *agent = &agents->agent[index];

            wrong_floor_count += (
                agent->is_grounded &&
                (
                    world_get_floor((s32)f32_floor(agent->position.z)) !=
                    agent->home_floor
                )
            );
        }
    }

    TEST_TALLY_BEGIN();
    for (s32 index = tribal_count; index < agents->count && index < 1024; ++index)
    {
        const Agent *agent = &agents->agent[index];
        const f32 dx = agent->position.x - start_x[index];
        const f32 dy = agent->position.y - start_y[index];

        moved += dx * dx + dy * dy > 4.0f;

        TEST_CHECK_S32(agent->condition, AGENT_CONDITION_ALIVE);
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(wrong_floor_count, 0);
    TEST_CHECK(moved > (agents->count - tribal_count) / 2);

    population_quit(&population);
    world_quit(&world);
}

static void
test_combat_arrival(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    const AgentList *agents = &population.agents;
    const s32 floor_number = ROOF_FLOOR_NUMBER - 1;

    action_update(&action, &world, &population);

    for (s32 index = 0; index < agents->count; ++index)
    {
        Agent *agent = &population.agents.agent[index];

        if (agent->role == AGENT_ROLE_RAIDER && agent->home_floor == floor_number)
        {
            combat_kill(&population, agent, 0);
        }
    }

    TEST_CHECK_S32(raider_count_on_floor(&population, floor_number), 0);

    const s32 last_id = agents->agent[agents->count - 1].id;
    Agent *newcomer = NULL;
    int saw_shuttle = false;
    int shuttle_was_near = false;
    int shuttle_was_down_street = false;
    int shuttle_left_street = false;
    int rider_was_aboard = false;
    int rider_walked_out = false;

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < TEST_COMBAT_ARRIVAL_STEPS && newcomer == NULL; ++step)
    {
        action_update(&action, &world, &population);

        for (s32 slot = 0; slot < SHUTTLE_CAPACITY; ++slot)
        {
            const s32 breach = population.shuttle[slot].breach;

            if (
                !population.shuttle[slot].is_active ||
                (world.breach[breach].floor_number != floor_number))
            {
                continue;
            }

            const f32 dx = (
                population.shuttle[slot].position.x -
                (f32)world.breach[breach].x
            );
            const f32 dy = (
                population.shuttle[slot].position.y -
                (f32)world.breach[breach].y
            );
            const s32 *normal = DIRECTION_NORMAL[world.breach[breach].direction];
            const f32 out = dx * (f32)normal[AXIS_X] + dy * (f32)normal[AXIS_Y];
            const f32 along = f32_abs(dy * (f32)normal[AXIS_X] - dx * (f32)normal[AXIS_Y]);

            saw_shuttle = true;
            shuttle_was_down_street = (
                shuttle_was_down_street ||
                (along > SHUTTLE_STREET_DISTANCE * 0.5f)
            );

            shuttle_left_street = (
                shuttle_left_street ||
                (out < SHUTTLE_STANDOFF) ||
                (out > (f32)SKYLINE_STREET_WIDTH)
            );

            TEST_CHECK(
                (population.shuttle[slot].phase == SHUTTLE_PHASE_LEAVING) ||
                population.shuttle[slot].has_rider);

            shuttle_was_near = (
                shuttle_was_near ||
                (dx * dx + dy * dy < (SHUTTLE_STANDOFF + 3.0f) * (SHUTTLE_STANDOFF + 3.0f))
            );

            if (population.shuttle[slot].phase != SHUTTLE_PHASE_UNLOADING)
            {
                continue;
            }

            const f32 floor_z = (f32)(world_get_height(floor_number) + 1);
            const f32 rider_x = (
                population.shuttle[slot].rider_position.x -
                ((f32)world.breach[breach].x + 0.5f)
            );
            const f32 rider_y = (
                population.shuttle[slot].rider_position.y -
                ((f32)world.breach[breach].y + 0.5f)
            );
            const f32 rider_out = rider_x * (f32)normal[AXIS_X] + rider_y * (f32)normal[AXIS_Y];

            TEST_CHECK_F32(
                population.shuttle[slot].position.z + SHUTTLE_DECK_HEIGHT,
                floor_z,
                1e-4f);
            TEST_CHECK_F32(
                population.shuttle[slot].rider_position.z,
                floor_z + RAIDER_CENTER_HEIGHT,
                1e-4f);

            rider_was_aboard = rider_was_aboard || rider_out > SHUTTLE_STANDOFF;
            rider_walked_out = (
                rider_walked_out ||
                (rider_x * rider_x + rider_y * rider_y < 0.25f * 0.25f)
            );
        }

        for (s32 index = 0; index < agents->count; ++index)
        {
            Agent *agent = &population.agents.agent[index];

            if (
                (agent->role == AGENT_ROLE_RAIDER) &&
                (agent->id > last_id) &&
                (agent->home_floor == floor_number))
            {
                newcomer = agent;
            }
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(saw_shuttle);
    TEST_CHECK(shuttle_was_near);
    TEST_CHECK(shuttle_was_down_street);
    TEST_CHECK(!shuttle_left_street);
    TEST_CHECK(rider_was_aboard);
    TEST_CHECK(rider_walked_out);
    TEST_CHECK(newcomer != NULL);
    TEST_CHECK_S32(raider_count_on_floor(&population, floor_number), 1);

    if (newcomer == NULL)
    {
        population_quit(&population);
        world_quit(&world);

        return;
    }

    int is_at_breach = false;

    for (s32 i = floor_number * BREACHES_PER_FLOOR;
         i < (floor_number + 1) * BREACHES_PER_FLOOR;
         ++i)
    {
        is_at_breach = (
            is_at_breach ||
            (
                ((s32)f32_floor(newcomer->position.x) == world.breach[i].x) &&
                ((s32)f32_floor(newcomer->position.y) == world.breach[i].y)
            )
        );
    }

    TEST_CHECK(is_at_breach);
    TEST_CHECK_S32(newcomer->level, raider_get_floor_level(floor_number));

    TEST_TALLY_BEGIN();
    for (s32 slot = 0; slot < SHUTTLE_CAPACITY; ++slot)
    {
        TEST_CHECK(
            !population.shuttle[slot].is_active ||
            (world.breach[population.shuttle[slot].breach].floor_number != floor_number) ||
            (
                (population.shuttle[slot].phase == SHUTTLE_PHASE_LEAVING) &&
                !population.shuttle[slot].has_rider
            ));
    }
    TEST_TALLY_END();

    for (s32 step = 0; step < SHUTTLE_FLIGHT_STEPS + 1; ++step)
    {
        action_update(&action, &world, &population);
    }

    int shuttle_left = true;

    for (s32 slot = 0; slot < SHUTTLE_CAPACITY; ++slot)
    {
        shuttle_left = (
            shuttle_left &&
            (
                !population.shuttle[slot].is_active ||
                (world.breach[population.shuttle[slot].breach].floor_number != floor_number)
            )
        );
    }

    TEST_CHECK(shuttle_left);

    population_quit(&population);
    world_quit(&world);
}

static void
test_combat_turnover(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    const AgentList *agents = &population.agents;
    Random random;
    s32 total_quota = 0;
    s32 fewest_total = AGENT_CAPACITY;
    int saw_pickup = false;
    int saw_carried = false;
    int saw_boarding = false;
    int saw_over = false;

    random_seed(&random, 7u);

    action_update(&action, &world, &population);

    const s32 agent_count = agents->count;
    const s32 last_first_id = agents->agent[agents->count - 1].id;

    for (s32 index = 0; index < agents->count; ++index)
    {
        if (agents->agent[index].role == AGENT_ROLE_RAIDER)
        {
            population.agents.agent[index].stay_steps = random_uniform_s32(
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

        for (s32 slot = 0; slot < SHUTTLE_CAPACITY; ++slot)
        {
            saw_pickup = (
                saw_pickup ||
                (
                    population.shuttle[slot].is_active &&
                    (population.shuttle[slot].passenger_id != AGENT_ID_NONE)
                )
            );

            saw_carried = (
                saw_carried ||
                (
                    population.shuttle[slot].is_active &&
                    (population.shuttle[slot].passenger_id != AGENT_ID_NONE) &&
                    (population.shuttle[slot].phase == SHUTTLE_PHASE_LEAVING) &&
                    population.shuttle[slot].has_rider
                )
            );

            TEST_CHECK(
                !population.shuttle[slot].is_active ||
                (population.shuttle[slot].passenger_id == AGENT_ID_NONE) ||
                (population.shuttle[slot].phase != SHUTTLE_PHASE_ARRIVING) ||
                !population.shuttle[slot].has_rider);

            if (population.shuttle[slot].is_active && population.shuttle[slot].has_rider &&
                population.shuttle[slot].passenger_id != AGENT_ID_NONE &&
                population.shuttle[slot].phase == SHUTTLE_PHASE_UNLOADING &&
                population.shuttle[slot].steps_left == SHUTTLE_UNLOAD_STEPS)
            {
                saw_boarding = true;

                TEST_CHECK_F32(
                    population.shuttle[slot].previous_rider_position.x,
                    population.shuttle[slot].rider_position.x,
                    0.0f);
                TEST_CHECK_F32(
                    population.shuttle[slot].previous_rider_position.y,
                    population.shuttle[slot].rider_position.y,
                    0.0f);
                TEST_CHECK_F32(
                    population.shuttle[slot].previous_rider_position.z,
                    population.shuttle[slot].rider_position.z,
                    0.0f);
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

            for (s32 index = 0; index < agents->count; ++index)
            {
                total += (
                    (agents->agent[index].role == AGENT_ROLE_RAIDER) &&
                    (agents->agent[index].condition == AGENT_CONDITION_ALIVE)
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

    TEST_CHECK(fewest_total * 5 >= total_quota * 3);

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < agents->count; ++index)
    {
        TEST_CHECK(
            agents->agent[index].role != AGENT_ROLE_RAIDER ||
            agents->agent[index].id > last_first_id);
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

    s32 steering_count = 0;

    for (s32 index = 0; index < agents->count; ++index)
    {
        steering_count += agent_has_tasks(&agents->agent[index]);
    }

    TEST_CHECK_S32(agents->count, agent_count);
    TEST_CHECK_S32(steering_count, agent_count - 2 * NATION_TYPE_COUNT);

    population_quit(&population);
    world_quit(&world);
}

static void
test_combat_surplus(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    const AgentList *agents = &population.agents;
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

    Agent *holder = raider_spawn(&population, floor_number, near_x, near_y, yaw);
    const s32 holder_id = holder->id;

    holder->stays_put = 1;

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
    TEST_CHECK(agent_list_find(agents, holder_id) != NULL);

    population_quit(&population);
    world_quit(&world);
}

static void
test_combat_looting(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    population.raiders_are_enabled = 0;

    Agent *soldier = test_combat_find_agent(&population, CLASS_WARRIOR);
    Agent *looter = test_combat_find_agent(&population, CLASS_PROPHET);

    soldier->item_count = 0;
    looter->item_count = 0;
    TEST_CHECK(inventory_add(soldier, item_make(ITEM_TYPE_RATION, 1.0f, 1.0f)));

    combat_get_worn(looter, ITEM_TYPE_SHIELD)->amount = 0.25f;

    combat_kill(&population, soldier, 0);

    TEST_CHECK(!combat_can_loot(&population, looter, looter));
    TEST_CHECK(combat_can_loot(&population, looter, soldier));
    TEST_CHECK_S32(combat_loot(&population, looter, soldier), 3);

    TEST_CHECK(combat_get_worn(looter, ITEM_TYPE_FIREARM) != NULL);
    TEST_CHECK_F32(combat_get_worn(looter, ITEM_TYPE_SHIELD)->amount, 1.0f, 0.0f);
    TEST_CHECK_F32(combat_get_worn(soldier, ITEM_TYPE_SHIELD)->amount, 0.25f, 0.0f);
    TEST_CHECK(combat_get_worn(soldier, ITEM_TYPE_FIREARM) == NULL);
    TEST_CHECK(inventory_find_type(looter, ITEM_TYPE_RATION) != INDEX_NONE);
    TEST_CHECK_S32(soldier->item_count, 0);

    const Item *cap = equipment_get_worn(soldier, EQUIPMENT_SLOT_HEAD);

    TEST_CHECK(cap != NULL && cap->type == ITEM_TYPE_MILITARY_CAP);

    TEST_CHECK(!combat_can_loot(&population, looter, soldier));

    const s32 floor_number = ROOF_FLOOR_NUMBER - 1;
    s32 near_x;
    s32 near_y;
    s32 far_x;
    s32 far_y;
    f32 yaw;

    test_combat_find_lane(&world, floor_number, &near_x, &near_y, &far_x, &far_y, &yaw);

    Agent *body = test_combat_find_agent(&population, CLASS_CRAFTSMAN);
    Agent *raider = raider_spawn(&population, floor_number, near_x, near_y, yaw);
    const f32 tribal_strength = combat_get_worn(body, ITEM_TYPE_SHIELD)->strength;

    test_combat_place(&population, body, far_x, far_y, floor_number, yaw);
    combat_kill(&population, body, 0);

    for (s32 step = 0;
         (
             (step < STEPS_FROM_SECONDS(60)) &&
             (combat_get_worn(raider, ITEM_TYPE_SHIELD)->strength != tribal_strength)
         );
         ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_F32(
        combat_get_worn(raider, ITEM_TYPE_SHIELD)->strength,
        tribal_strength,
        0.0f);
    TEST_CHECK_F32(
        combat_get_worn(body, ITEM_TYPE_SHIELD)->strength,
        combat_make_shield(raider->level).strength,
        0.0f);

    population_quit(&population);
    world_quit(&world);
}

static void
test_combat_flight(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    population.raiders_are_enabled = 0;

    const s32 floor_number = ROOF_FLOOR_NUMBER - 1;
    s32 near_x;
    s32 near_y;
    s32 far_x;
    s32 far_y;
    f32 yaw;

    test_combat_find_lane(&world, floor_number, &near_x, &near_y, &far_x, &far_y, &yaw);

    Agent *agent = test_combat_find_agent(&population, CLASS_CRAFTSMAN);
    Agent *soldier = test_combat_find_agent(&population, CLASS_WARRIOR);
    Agent *raider = raider_spawn(&population, floor_number, near_x, near_y, yaw);

    test_combat_place(&population, agent, far_x, far_y, floor_number, yaw + 180.0f);
    test_combat_place(&population, soldier, far_x, far_y + 1, floor_number, yaw + 180.0f);
    test_combat_place(&population, raider, near_x, near_y, floor_number, yaw);

    combat_kill(&population, soldier, 0);

    int fled = false;
    int reached_roof = false;

    for (s32 step = 0; step < TEST_COMBAT_FIGHT_STEPS * 2 && !reached_roof; ++step)
    {
        action_update(&action, &world, &population);

        fled = (
            fled ||
            (
                (agent->task_count > 0) &&
                (agent->task[0].type == TASK_TYPE_FLEE)
            )
        );
        reached_roof = (
            agent->is_grounded &&
            (world_get_floor((s32)f32_floor(agent->position.z)) == ROOF_FLOOR_NUMBER)
        );
    }

    TEST_CHECK(fled);
    TEST_CHECK(reached_roof);
    TEST_CHECK_S32(agent->condition, AGENT_CONDITION_ALIVE);

    TEST_CHECK(agent->task_count > 0);
    TEST_CHECK(
        (agent->task[0].type == TASK_TYPE_FLEE) ||
        (agent->task[0].type == TASK_TYPE_PAUSE));

    population_quit(&population);
    world_quit(&world);
    test_combat_start(&world, &population, &action);

    population.raiders_are_enabled = 0;

    Agent *fighter = test_combat_find_agent(&population, CLASS_WARRIOR);
    Agent *enemy = raider_spawn(&population, floor_number, near_x, near_y, yaw);

    test_combat_place(&population, fighter, far_x, far_y, floor_number, yaw + 180.0f);
    test_combat_place(&population, enemy, near_x, near_y, floor_number, yaw);

    TEST_TALLY_BEGIN();
    for (s32 step = 0;
         step < TEST_COMBAT_FIGHT_STEPS && enemy->condition == AGENT_CONDITION_ALIVE;
         ++step)
    {
        action_update(&action, &world, &population);

        const Item *held = combat_get_worn(fighter, ITEM_TYPE_SHIELD);

        if (held != NULL && held->amount >= COMBAT_RETREAT_SHARE)
        {
            TEST_CHECK(
                (fighter->task_count == 0) ||
                (fighter->task[0].type != TASK_TYPE_FLEE));
        }
    }
    TEST_TALLY_END();

    {
        Item *shield = combat_get_worn(fighter, ITEM_TYPE_SHIELD);
        Agent *other = raider_spawn(&population, floor_number, near_x, near_y, yaw);

        TEST_CHECK(shield != NULL);

        if (shield != NULL)
        {
            shield->amount = COMBAT_RETREAT_SHARE;
            combat_strike(&population, fighter, other, shield->strength * 0.1f, 0);

            TEST_CHECK_S32(fighter->condition, AGENT_CONDITION_ALIVE);
            TEST_CHECK(fighter->task_count > 0);
            TEST_CHECK_S32(fighter->task[0].type, TASK_TYPE_FLEE);
        }
    }

    population_quit(&population);
    world_quit(&world);
}

static void
test_combat_debug_spawn(void)
{
    static World world;
    static Population population;
    static Action action;
    static Debug debug;

    memset(&debug, 0, sizeof(debug));

    debug_run_command(&debug, "spawn block server3");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_BLOCK);
    TEST_CHECK_S32(debug.spawn_request.block_type, BLOCK_TYPE_SERVER3);

    debug_run_command(&debug, "spawn station metalcrafting");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_STATION);
    TEST_CHECK_S32(debug.spawn_request.block_type, BLOCK_TYPE_METALCRAFTING_STATION);

    debug_run_command(&debug, "SPAWN AGENT Lion Warrior");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_AGENT);
    TEST_CHECK_S32(debug.spawn_request.nation, NATION_TYPE_LION);
    TEST_CHECK_S32(debug.spawn_request.class_type, CLASS_WARRIOR);
    TEST_CHECK_S32(debug.spawn_request.stays_put, 1);

    debug_run_command(&debug, "spawn agent wolf free");
    TEST_CHECK_S32(debug.spawn_request.class_type, CLASS_NONE);
    TEST_CHECK_S32(debug.spawn_request.stays_put, 0);

    debug_run_command(&debug, "spawn raider 12 free");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_RAIDER);
    TEST_CHECK_S32(debug.spawn_request.level, 12);
    TEST_CHECK_S32(debug.spawn_request.stays_put, 0);

    debug_run_command(&debug, "spawn block none");
    TEST_CHECK(strcmp(debug.reply, "Usage: block <name>") == 0);
    debug_run_command(&debug, "spawn station forge");
    TEST_CHECK(strcmp(debug.reply, "Usage: station <name>") == 0);
    debug_run_command(&debug, "spawn agent orc");
    TEST_CHECK(strcmp(debug.reply, "Usage: agent <nation> [class] [free]") == 0);
    debug_run_command(&debug, "spawn raider strong");
    TEST_CHECK(strcmp(debug.reply, "Usage: raider [level] [free]") == 0);
    debug_run_command(&debug, "spawn");
    TEST_CHECK(strncmp(debug.reply, "Unknown command: spawn", 22) == 0);
    TEST_CHECK_S32(debug.spawn_request.level, 12);

    debug_run_command(&debug, "block server3");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_BLOCK);
    debug_run_command(&debug, "stat met");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_STATION);
    TEST_CHECK_S32(debug.spawn_request.block_type, BLOCK_TYPE_METALCRAFTING_STATION);
    debug_run_command(&debug, "ag wo cra fr");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_AGENT);
    TEST_CHECK_S32(debug.spawn_request.nation, NATION_TYPE_WOLF);
    TEST_CHECK_S32(debug.spawn_request.class_type, CLASS_CRAFTSMAN);
    TEST_CHECK_S32(debug.spawn_request.stays_put, 0);
    debug_run_command(&debug, "raider 7");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_RAIDER);
    TEST_CHECK_S32(debug.spawn_request.level, 7);
    TEST_CHECK_S32(debug.spawn_request.stays_put, 1);
    debug_run_command(&debug, "shut");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_SHUTTLE);

    debug_run_command(&debug, "spawn shuttle");
    TEST_CHECK_S32(debug.spawn_request.kind, DEBUG_SPAWN_KIND_SHUTTLE);

    test_combat_start(&world, &population, &action);

    population.raiders_are_enabled = 0;

    const AgentList *agents = &population.agents;
    const s32 floor_number = ROOF_FLOOR_NUMBER - 1;
    const s32 floor_top = world_get_height(floor_number) + 1;
    const Vec3 down = vec3_make(0.0f, 0.0f, -1.0f);
    s32 near_x;
    s32 near_y;
    s32 far_x;
    s32 far_y;
    f32 yaw;

    test_combat_find_lane(&world, floor_number, &near_x, &near_y, &far_x, &far_y, &yaw);

    const s32 *normal = DIRECTION_NORMAL[world.breach[floor_number * BREACHES_PER_FLOOR].direction];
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

    debug_run_command(&debug, "spawn block server3");
    debug_apply_spawn(
        &debug,
        &world,
        &population,
        vec3_make((f32)block_x + 0.5f, (f32)block_y + 0.5f, (f32)ROOF_Z + 3.5f),
        vec3_make(0.0f, 0.0f, 1.0f));
    TEST_CHECK(strcmp(debug.reply, "Look at a block within 48 cells") == 0);

    s32 shuttles_before = 0;
    s32 shuttles_after = 0;

    for (s32 slot = 0; slot < SHUTTLE_CAPACITY; ++slot)
    {
        shuttles_before += population.shuttle[slot].is_active;
    }

    debug_run_command(&debug, "spawn shuttle");
    debug_apply_spawn(
        &debug,
        &world,
        &population,
        vec3_make((f32)block_x + 0.5f, (f32)block_y + 0.5f, (f32)floor_top + 3.5f),
        down);

    TEST_TALLY_BEGIN();
    for (s32 slot = 0; slot < SHUTTLE_CAPACITY; ++slot)
    {
        shuttles_after += population.shuttle[slot].is_active;

        TEST_CHECK(
            !population.shuttle[slot].is_active ||
            (world.breach[population.shuttle[slot].breach].floor_number == floor_number));
        TEST_CHECK(!population.shuttle[slot].is_active || population.shuttle[slot].has_rider);
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(shuttles_after, shuttles_before + 1);

    const s32 before = agents->count;

    debug_run_command(&debug, "spawn agent lion warrior");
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

    TEST_CHECK_S32(agents->count, before + 2);

    Agent *soldier = &population.agents.agent[before];
    Agent *raider = &population.agents.agent[before + 1];

    TEST_CHECK_S32(soldier->role, AGENT_ROLE_MEMBER);
    TEST_CHECK_S32(soldier->nation_type, NATION_TYPE_LION);
    TEST_CHECK_S32(soldier->class_type, CLASS_WARRIOR);
    TEST_CHECK(combat_get_worn(soldier, ITEM_TYPE_FIREARM) != NULL);
    TEST_CHECK_S32(raider->role, AGENT_ROLE_RAIDER);
    TEST_CHECK_S32(raider->level, raider_get_floor_level(floor_number));
    TEST_CHECK(soldier->stays_put && raider->stays_put);

    soldier->movement_yaw = yaw;
    soldier->rotation_target.z = yaw;
    raider->movement_yaw = yaw + 180.0f;
    raider->rotation_target.z = yaw + 180.0f;

    s32 moved = 0;

    for (s32 step = 0;
         step < TEST_COMBAT_FIGHT_STEPS && raider->condition == AGENT_CONDITION_ALIVE;
         ++step)
    {
        action_update(&action, &world, &population);

        moved += (
            ((s32)f32_floor(raider->position.x) != near_x) ||
            ((s32)f32_floor(raider->position.y) != near_y)
        );
        moved += (
            ((s32)f32_floor(soldier->position.x) != far_x) ||
            ((s32)f32_floor(soldier->position.y) != far_y)
        );
    }

    TEST_CHECK_S32(raider->condition, AGENT_CONDITION_DEAD);
    TEST_CHECK_S32(soldier->condition, AGENT_CONDITION_ALIVE);
    TEST_CHECK_S32(moved, 0);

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

static void
test_combat_body_on_ladder(void)
{
    static World world;
    static Population population;
    static Action action;

    test_combat_start(&world, &population, &action);

    population.raiders_are_enabled = 0;

    const LadderList *ladder = &world.ladder;
    Agent *agent = test_combat_find_agent(&population, CLASS_PROPHET);
    s32 tallest = 0;

    for (s32 i = 1; i < ladder->count; ++i)
    {
        if (
            ladder->ladder[i].z_max - ladder->ladder[i].z_min >
            ladder->ladder[tallest].z_max - ladder->ladder[tallest].z_min)
        {
            tallest = i;
        }
    }

    TEST_CHECK(ladder->ladder[tallest].z_max - ladder->ladder[tallest].z_min >= FLOOR_SIZE_Z);

    test_combat_place(
        &population,
        agent,
        ladder->ladder[tallest].x,
        ladder->ladder[tallest].y,
        ROOF_FLOOR_NUMBER,
        0.0f);

    const f32 height = (f32)(ladder->ladder[tallest].z_min + ladder->ladder[tallest].z_max) * 0.5f;

    agent->position.z = height;
    agent->climb_direction = 0.0f;
    agent->is_grounded = 0;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(2); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_F32(agent->position.z, height, 1e-4f);

    combat_kill(&population, agent, 0);

    for (s32 step = 0; step < STEPS_FROM_SECONDS(4); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK(agent->position.z < height - 1.0f);
    TEST_CHECK(agent->is_grounded);

    population_quit(&population);
    world_quit(&world);
}

void
test_combat_run(void)
{
    test_combat_gear();
    test_combat_breaches();
    test_combat_placing();
    test_combat_shield();
    test_combat_body_on_ladder();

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
