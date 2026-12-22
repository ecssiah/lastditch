#include "test.h"

#include <string.h>

#include "app/clock.h"
#include "app/combat.h"
#include "app/item.h"
#include "app/life.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/survival.h"

#define TEST_LIFE_CENTURY_YEARS 120
#define TEST_LIFE_LOOK_DAYS 30

static s64
test_life_start(void)
{
    Clock clock;

    clock_init(&clock);

    return (s64)clock_get_world_seconds(&clock);
}

static s32
test_life_count_living(const Population *population,
                       s32 *children)
{
    s32 count = 0;
    s32 child_count = 0;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        if (
            agent->role == AGENT_ROLE_MEMBER &&
            agent->condition == AGENT_CONDITION_ALIVE)
        {
            ++count;
            child_count += agent->is_child;
        }
    }

    if (children != NULL)
    {
        *children = child_count;
    }

    return count;
}

static void
test_life_ages(void)
{
    static Population population;
    static Population again;
    const s64 start = test_life_start();

    memset(&population, 0, sizeof(population));
    memset(&again, 0, sizeof(again));
    test_init_population(&population);
    test_init_population(&again);

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < population.agents.count; ++index)
    {
        const Agent *agent = &population.agents.agent[index];
        const Agent *other = &again.agents.agent[index];
        const s32 age = life_get_age(&population, agent, start);
        const AgentRole type = agent->role;

        if (type == AGENT_ROLE_MEMBER)
        {
            TEST_CHECK(age >= LIFE_AGENT_AGE_MIN && age <= LIFE_AGENT_AGE_MAX);
        }
        else if (type == AGENT_ROLE_JUDGE)
        {
            TEST_CHECK(age >= LIFE_JUDGE_AGE_MIN && age <= LIFE_JUDGE_AGE_MAX);
        }
        else if (type == AGENT_ROLE_TRADER)
        {
            TEST_CHECK(age >= LIFE_TRADER_AGE_MIN && age <= LIFE_TRADER_AGE_MAX);
        }

        TEST_CHECK(agent->is_child == 0);
        TEST_CHECK_S32(agent->mother_id, AGENT_ID_NONE);
        TEST_CHECK(agent->birth_seconds == other->birth_seconds);
    }
    TEST_TALLY_END();

    population_quit(&population);
    population_quit(&again);
}

static void
test_life_children(void)
{
    static Population population;
    const s64 start = test_life_start();
    AgentList *agents = &population.agents;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);
    population.raiders_are_enabled = 0;

    s32 women = 0;

    for (s32 index = 0; index < agents->count; ++index)
    {
        women += (
            agents->agent[index].role == AGENT_ROLE_MEMBER &&
            agents->agent[index].gender == (u8)GENDER_FEMALE
        );
    }

    const s32 before = agents->count;

    life_update(&population, start, 100 * LIFE_YEAR_SECONDS);

    TEST_CHECK_S32(agents->count, before + women);

    TEST_TALLY_BEGIN();
    for (s32 index = before; index < agents->count; ++index)
    {
        const Agent *agent = &agents->agent[index];
        const Agent *mother = agent_list_find(agents, agent->mother_id);
        const Agent *father = agent_list_find(agents, agent->father_id);

        TEST_CHECK_S32(agent->role, AGENT_ROLE_MEMBER);
        TEST_CHECK_S32(agent->is_child, 1);
        TEST_CHECK_S32(life_get_age(&population, agent, start), 0);
        TEST_CHECK(mother != NULL && father != NULL);
        TEST_CHECK(
            mother != NULL &&
            mother->gender == (u8)GENDER_FEMALE &&
            mother->nation_type == agent->nation_type);
        TEST_CHECK(
            father != NULL &&
            father->gender == (u8)GENDER_MALE &&
            father->nation_type == agent->nation_type);
        TEST_CHECK(mother != NULL && mother->last_birth_seconds == start);
        TEST_CHECK_F32(agent->collider_radius.z, LIFE_CHILD_HALF_HEIGHT, 0.0f);
        TEST_CHECK(equipment_get_worn(agent, EQUIPMENT_SLOT_WAIST) == NULL);
        TEST_CHECK(nation_get_personal_name(agent->nation_type, agent->name) != NULL);
        TEST_CHECK(agent_has_tasks(agent));
        TEST_CHECK_S32(survival_choose_activity(&population, agent), ACTIVITY_REST);
        TEST_CHECK_S32(agent->specialization, SPECIALIZATION_NONE);
    }
    TEST_TALLY_END();

    life_update(&population, start, 100 * LIFE_YEAR_SECONDS);
    TEST_CHECK_S32(agents->count, before + women);

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        while (rule_remove_specialization(
            NULL,
            &population,
            (NationType)nation,
            SPECIALIZATION_MILITARY))
        {
        }
    }

    TEST_TALLY_BEGIN();
    for (s32 index = before; index < agents->count; ++index)
    {
        TEST_CHECK_S32(agents->agent[index].specialization, SPECIALIZATION_NONE);
    }
    TEST_TALLY_END();

    const Agent *child = &agents->agent[before];
    const f32 feet = child->position.z - child->collider_radius.z;

    life_update(&population, start + (s64)LIFE_ADULT_AGE * LIFE_YEAR_SECONDS, 1);

    TEST_CHECK_S32(child->is_child, 0);
    TEST_CHECK_F32(child->collider_radius.z, LIFE_ADULT_HALF_HEIGHT, 0.0f);
    TEST_CHECK_F32(child->position.z - child->collider_radius.z, feet, 1e-5f);
    TEST_CHECK(equipment_get_worn(child, EQUIPMENT_SLOT_WAIST) != NULL);

    population_quit(&population);
}

static void
test_life_old_age(void)
{
    static Population population;
    const s64 start = test_life_start();
    AgentList *agents = &population.agents;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    Agent *elder = NULL;
    Agent *younger = NULL;

    for (s32 index = 0; index < agents->count; ++index)
    {
        Agent *agent = &agents->agent[index];

        if (agent->role == AGENT_ROLE_MEMBER && agent->gender == (u8)GENDER_MALE)
        {
            younger = elder != NULL && younger == NULL ? agent : younger;
            elder = elder == NULL ? agent : elder;
        }
    }

    TEST_CHECK(elder != NULL && younger != NULL);

    const s32 elder_id = elder->id;
    const s32 younger_id = younger->id;

    elder->birth_seconds = start - (s64)(LIFE_OLD_AGE_END + 5) * LIFE_YEAR_SECONDS;
    younger->birth_seconds = start - (s64)(LIFE_OLD_AGE_START - 1) * LIFE_YEAR_SECONDS;

    for (s32 index = 0; index < agents->count; ++index)
    {
        agents->agent[index].last_birth_seconds = start;
    }

    life_update(&population, start, LIFE_YEAR_SECONDS);

    TEST_CHECK(agent_list_find(agents, elder_id) == NULL);
    TEST_CHECK(agent_list_find(agents, younger_id) != NULL);

    population_quit(&population);
}

static void
test_life_century(void)
{
    static Population population;
    const s64 start = test_life_start();
    const s64 look = (s64)TEST_LIFE_LOOK_DAYS * (s64)CALENDAR_SECONDS_PER_DAY;
    s32 living[FOCUS_COUNT];

    for (s32 focus = 0; focus < FOCUS_COUNT; ++focus)
    {
        memset(&population, 0, sizeof(population));
        test_init_population(&population);
        population.raiders_are_enabled = 0;

        for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
        {
            population.nation_focus[nation] = (u8)focus;
        }

        s64 now = start;

        for (; now < start + (s64)TEST_LIFE_CENTURY_YEARS * LIFE_YEAR_SECONDS; now += look)
        {
            life_update(&population, now, look);
        }

        living[focus] = test_life_count_living(&population, NULL);

        TEST_TALLY_BEGIN();
        for (s32 index = 0; index < population.agents.count; ++index)
        {
            const Agent *agent = &population.agents.agent[index];

            if (agent->role == AGENT_ROLE_MEMBER)
            {
                TEST_CHECK(agent->birth_seconds >= start);
                TEST_CHECK(life_get_age(&population, agent, now) <= LIFE_OLD_AGE_END + 2);
            }
        }
        TEST_TALLY_END();
    }

    {
        const s32 first = INITIAL_POPULATION_SIZE * NATION_TYPE_COUNT;

        TEST_CHECK(living[FOCUS_STABILITY] * 2 >= first && living[FOCUS_STABILITY] <= first * 2);
        TEST_CHECK(living[FOCUS_DEVOTION] > living[FOCUS_STABILITY]);
        TEST_CHECK(living[FOCUS_EXPANSION] > living[FOCUS_DEVOTION]);
        TEST_CHECK(living[FOCUS_EXPANSION] > first * 3);
    }
}

static void
test_life_bodies_decay(void)
{
    static Population population;
    const s64 start = test_life_start();
    const s64 look = CALENDAR_SECONDS_PER_MINUTE;
    AgentList *agents = &population.agents;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    Agent *body = NULL;
    Agent *living = NULL;

    for (s32 index = 0; index < agents->count; ++index)
    {
        Agent *agent = &agents->agent[index];

        if (agent->role == AGENT_ROLE_MEMBER)
        {
            living = body != NULL && living == NULL ? agent : living;
            body = body == NULL ? agent : body;
        }
    }

    TEST_CHECK(body != NULL && living != NULL);

    const s32 body_id = body->id;
    const s32 living_id = living->id;

    combat_kill(&population, body, start);
    TEST_CHECK(body->death_seconds == start);

    life_update(
        &population,
        start + LIFE_BODY_DECAY_SECONDS - look,
        LIFE_BODY_DECAY_SECONDS - look);

    TEST_CHECK(agent_list_find(agents, body_id) != NULL);

    life_update(&population, start + LIFE_BODY_DECAY_SECONDS, look);

    TEST_CHECK(agent_list_find(agents, body_id) == NULL);
    TEST_CHECK(agent_list_find(agents, living_id) != NULL);

    population_quit(&population);
}

void
test_life_run(void)
{
    test_life_ages();
    test_life_children();
    test_life_old_age();
    test_life_bodies_decay();
    test_life_century();
}
