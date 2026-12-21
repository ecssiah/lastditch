// ============================================================================
// File:    tests/test_life.c
// Layer:   test
// Purpose: Checks of the actors' lives: their ages at the start, children born to a
//          tribe's women and men, children growing up and doing no work, old age, the
//          decay of bodies, and how a tribe's numbers go over a century under each
//          focus.
// ============================================================================

#include "test.h"

#include <string.h>

#include "app/clock.h"
#include "app/combat.h"
#include "app/item.h"
#include "app/life.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/survival.h"

// Lengths of the runs the life checks make.
// Years of the century run.
#define TEST_LIFE_CENTURY_YEARS 120
// Days of world time between the looks of the century run.
#define TEST_LIFE_LOOK_DAYS 30

// Tells the world time at which a game begins.
static s64
test_life_start(void)
{
    Clock clock;

    clock_init(&clock);

    return (s64)clock_get_world_seconds(&clock);
}

// Counts the living agents of every nation, and the children among them.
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

// Checks the ages at the start: agents in their twenties, judges in their early forties, traders in
// their range, the same every game.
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

// Checks births and growing up. Given years enough at one look, every woman who can has a child by
// a man of her tribe: a newborn child of her nation, small, wearing nothing, named, with a task
// list of its own. She has no other within LIFE_BIRTH_SPACING_YEARS. A child only rests and is
// given no calling; at LIFE_ADULT_AGE it grows up, its feet where they were, and puts on the
// shield.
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

    // A hundred years at one look make every chance a certainty; ages are taken at
    // the look, so nobody grows older.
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

    // No woman has another within the year, and no child is given a calling.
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

    // Grown at LIFE_ADULT_AGE: an agent's collider, the feet where they were, and the
    // shield on.
    const Agent *child = &agents->agent[before];
    const f32 feet = child->position.z - child->collider_radius.z;

    life_update(&population, start + (s64)LIFE_ADULT_AGE * LIFE_YEAR_SECONDS, 1);

    TEST_CHECK_S32(child->is_child, 0);
    TEST_CHECK_F32(child->collider_radius.z, LIFE_ADULT_HALF_HEIGHT, 0.0f);
    TEST_CHECK_F32(child->position.z - child->collider_radius.z, feet, 1e-5f);
    TEST_CHECK(equipment_get_worn(child, EQUIPMENT_SLOT_WAIST) != NULL);

    population_quit(&population);
}

// Checks old age: it never takes anyone younger than LIFE_OLD_AGE_START, and takes one past
// LIFE_OLD_AGE_END within the year, leaving nothing of it.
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

    // A whole year at once: no women may have children here, so that only old age acts.
    for (s32 index = 0; index < agents->count; ++index)
    {
        agents->agent[index].last_birth_seconds = start;
    }

    life_update(&population, start, LIFE_YEAR_SECONDS);

    TEST_CHECK(agent_list_find(agents, elder_id) == NULL);
    TEST_CHECK(agent_list_find(agents, younger_id) != NULL);

    population_quit(&population);
}

// Runs a century and more of lives, every tribe under one focus, its people kept well, for each
// focus in turn. Everyone of the first generation is gone by the end and nobody outlives
// LIFE_OLD_AGE_END by far. Stability holds the tribes near the number they started with, Devotion
// grows them, and Expansion grows them most of all.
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
                // Born in the game, and not far past the end of old age.
                TEST_CHECK(agent->birth_seconds >= start);
                TEST_CHECK(life_get_age(&population, agent, now) <= LIFE_OLD_AGE_END + 2);
            }
        }
        TEST_TALLY_END();

    }

    {
        const s32 first = INITIAL_POPULATION_SIZE * NATION_TYPE_COUNT;

        // Replacement holds the tribes about steady; more children grow them.
        TEST_CHECK(living[FOCUS_STABILITY] * 2 >= first && living[FOCUS_STABILITY] <= first * 2);
        TEST_CHECK(living[FOCUS_DEVOTION] > living[FOCUS_STABILITY]);
        TEST_CHECK(living[FOCUS_EXPANSION] > living[FOCUS_DEVOTION]);
        TEST_CHECK(living[FOCUS_EXPANSION] > first * 3);
    }
}

// Kills one agent and lets time pass: its body, with what it carried, lies until
// LIFE_BODY_DECAY_SECONDS after its death and is gone at the first look after; the living are
// untouched.
static void
test_life_bodies_decay(void)
{
    static Population population;
    const s64 start = test_life_start();
    // A minute of world time.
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

    // A moment short of three months it still lies there, with all it had.
    life_update(
        &population,
        start + LIFE_BODY_DECAY_SECONDS - look,
        LIFE_BODY_DECAY_SECONDS - look);

    TEST_CHECK(agent_list_find(agents, body_id) != NULL);

    // At three months it is gone, and what it had with it.
    life_update(&population, start + LIFE_BODY_DECAY_SECONDS, look);

    TEST_CHECK(agent_list_find(agents, body_id) == NULL);
    TEST_CHECK(agent_list_find(agents, living_id) != NULL);

    population_quit(&population);
}

// Runs the checks of the actors' lives: their ages at the start, children born, growing up and only
// resting, old age, and how many a tribe grows or holds to over a century under each focus.
void
test_life_run(void)
{
    test_life_ages();
    test_life_children();
    test_life_old_age();
    test_life_bodies_decay();
    test_life_century();
}
