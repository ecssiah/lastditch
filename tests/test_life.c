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

// ----------------------------------------------------------------------------
// Constants: life test sizes
// Purpose:   Lengths of the runs the life checks make.
// ----------------------------------------------------------------------------
// Years of the century run.
#define TEST_LIFE_CENTURY_YEARS 120
// Days of world time between the looks of the century run.
#define TEST_LIFE_LOOK_DAYS 30

// ----------------------------------------------------------------------------
// Function: test_life_start
// Purpose:  Tells the world time at which a game begins.
// Params:   none
// Returns:  Seconds since the world began.
// Reads:    nothing
// Writes:   nothing
// ----------------------------------------------------------------------------
static s64
test_life_start(void)
{
    Clock clock;

    clock_init(&clock);

    return (s64)clock_get_world_seconds(&clock);
}

// ----------------------------------------------------------------------------
// Function: test_life_count_living
// Purpose:  Counts the living agents of every nation, and the children among them.
// Params:   population - population database
//           children   - receives the number of children, or NULL
// Returns:  The number of living agents.
// Reads:    actor.actor_type, actor.condition, actor.is_child
// Writes:   children
// ----------------------------------------------------------------------------
static s32
test_life_count_living(const Population *population,
                       s32 *children)
{
    const ActorTable *actor = &population->actor;
    s32 count = 0;
    s32 child_count = 0;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (
            actor->actor_type[row] == ACTOR_TYPE_AGENT &&
            actor->condition[row] == ACTOR_CONDITION_ALIVE)
        {
            ++count;
            child_count += actor->is_child[row];
        }
    }

    if (children != NULL)
    {
        *children = child_count;
    }

    return count;
}

// ----------------------------------------------------------------------------
// Function: test_life_ages
// Purpose:  Checks the ages at the start: agents in their twenties, judges in their
//           early forties, traders in their range, the same every game.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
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
    for (s32 row = 0; row < population.actor.row_count; ++row)
    {
        const s32 age = life_get_age(&population, row, start);
        const ActorType type = (ActorType)population.actor.actor_type[row];

        if (type == ACTOR_TYPE_AGENT)
        {
            TEST_CHECK(age >= LIFE_AGENT_AGE_MIN && age <= LIFE_AGENT_AGE_MAX);
        }
        else if (type == ACTOR_TYPE_JUDGE)
        {
            TEST_CHECK(age >= LIFE_JUDGE_AGE_MIN && age <= LIFE_JUDGE_AGE_MAX);
        }
        else if (type == ACTOR_TYPE_TRADER)
        {
            TEST_CHECK(age >= LIFE_TRADER_AGE_MIN && age <= LIFE_TRADER_AGE_MAX);
        }

        TEST_CHECK(population.actor.is_child[row] == 0);
        TEST_CHECK_S32(population.actor.mother_id[row], TABLE_KEY_NONE);
        TEST_CHECK(population.actor.birth_seconds[row] == again.actor.birth_seconds[row]);
    }
    TEST_TALLY_END();

    population_quit(&population);
    population_quit(&again);
}

// ----------------------------------------------------------------------------
// Function: test_life_children
// Purpose:  Checks births and growing up. Given years enough at one look, every woman
//           who can has a child by a man of her tribe: a newborn child of her nation,
//           small, wearing nothing, named, with a task row of its own. She has no
//           other within LIFE_BIRTH_SPACING_YEARS. A child only rests and is given no
//           calling; at LIFE_ADULT_AGE it grows up, its feet where they were, and puts
//           on the shield.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_life_children(void)
{
    static Population population;
    const s64 start = test_life_start();
    ActorTable *actor = &population.actor;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);
    population.raiders_are_enabled = 0;

    s32 women = 0;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        women += (
            actor->actor_type[row] == ACTOR_TYPE_AGENT &&
            actor->gender[row] == (u8)GENDER_FEMALE
        );
    }

    const s32 before = actor->row_count;

    // A hundred years at one look make every chance a certainty; ages are taken at
    // the look, so nobody grows older.
    life_update(&population, start, 100 * LIFE_YEAR_SECONDS);

    TEST_CHECK_S32(actor->row_count, before + women);

    TEST_TALLY_BEGIN();
    for (s32 row = before; row < actor->row_count; ++row)
    {
        const s32 mother = actor_table_find_row(actor, actor->mother_id[row]);
        const s32 father = actor_table_find_row(actor, actor->father_id[row]);
        const s32 equipment_row = equipment_table_find_row(
            &population.equipment,
            actor->actor_id[row]);

        TEST_CHECK_S32(actor->actor_type[row], ACTOR_TYPE_AGENT);
        TEST_CHECK_S32(actor->is_child[row], 1);
        TEST_CHECK_S32(life_get_age(&population, row, start), 0);
        TEST_CHECK(mother != TABLE_ROW_NONE && father != TABLE_ROW_NONE);
        TEST_CHECK(
            mother != TABLE_ROW_NONE &&
            actor->gender[mother] == (u8)GENDER_FEMALE &&
            actor->nation_type[mother] == actor->nation_type[row]);
        TEST_CHECK(
            father != TABLE_ROW_NONE &&
            actor->gender[father] == (u8)GENDER_MALE &&
            actor->nation_type[father] == actor->nation_type[row]);
        TEST_CHECK(mother != TABLE_ROW_NONE && actor->last_birth_seconds[mother] == start);
        TEST_CHECK_F32(actor->collider_radius[AXIS_Z][row], LIFE_CHILD_HALF_HEIGHT, 0.0f);
        TEST_CHECK(
            equipment_table_get_worn(
                &population.equipment,
                equipment_row,
                EQUIPMENT_SLOT_WAIST) == NULL);
        TEST_CHECK(nation_get_personal_name(actor->nation_type[row], actor->name[row]) != NULL);
        TEST_CHECK(task_table_find_row(&population.tasks, actor->actor_id[row]) != TABLE_ROW_NONE);
        TEST_CHECK_S32(survival_choose_activity(&population, row), ACTIVITY_REST);
        TEST_CHECK_S32(actor->specialization[row], SPECIALIZATION_NONE);
    }
    TEST_TALLY_END();

    // No woman has another within the year, and no child is given a calling.
    life_update(&population, start, 100 * LIFE_YEAR_SECONDS);
    TEST_CHECK_S32(actor->row_count, before + women);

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
    for (s32 row = before; row < actor->row_count; ++row)
    {
        TEST_CHECK_S32(actor->specialization[row], SPECIALIZATION_NONE);
    }
    TEST_TALLY_END();

    // Grown at LIFE_ADULT_AGE: an agent's collider, the feet where they were, and the
    // shield on.
    const s32 child = before;
    const f32 feet = actor->position[AXIS_Z][child] - actor->collider_radius[AXIS_Z][child];

    life_update(&population, start + (s64)LIFE_ADULT_AGE * LIFE_YEAR_SECONDS, 1);

    TEST_CHECK_S32(actor->is_child[child], 0);
    TEST_CHECK_F32(actor->collider_radius[AXIS_Z][child], LIFE_ADULT_HALF_HEIGHT, 0.0f);
    TEST_CHECK_F32(
        actor->position[AXIS_Z][child] - actor->collider_radius[AXIS_Z][child],
        feet,
        1e-5f);
    TEST_CHECK(
        equipment_table_get_worn(
            &population.equipment,
            equipment_table_find_row(&population.equipment, actor->actor_id[child]),
            EQUIPMENT_SLOT_WAIST) != NULL
    );

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_life_old_age
// Purpose:  Checks old age: it never takes anyone younger than LIFE_OLD_AGE_START,
//           and takes one past LIFE_OLD_AGE_END within the year, leaving no row of it.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_life_old_age(void)
{
    static Population population;
    const s64 start = test_life_start();
    ActorTable *actor = &population.actor;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    s32 elder = TABLE_ROW_NONE;
    s32 younger = TABLE_ROW_NONE;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (actor->actor_type[row] == ACTOR_TYPE_AGENT && actor->gender[row] == (u8)GENDER_MALE)
        {
            younger = elder != TABLE_ROW_NONE && younger == TABLE_ROW_NONE ? row : younger;
            elder = elder == TABLE_ROW_NONE ? row : elder;
        }
    }

    TEST_CHECK(elder != TABLE_ROW_NONE && younger != TABLE_ROW_NONE);

    const s32 elder_id = actor->actor_id[elder];
    const s32 younger_id = actor->actor_id[younger];

    actor->birth_seconds[elder] = start - (s64)(LIFE_OLD_AGE_END + 5) * LIFE_YEAR_SECONDS;
    actor->birth_seconds[younger] = start - (s64)(LIFE_OLD_AGE_START - 1) * LIFE_YEAR_SECONDS;

    // A whole year at once: no women may have children here, so that only old age acts.
    for (s32 row = 0; row < actor->row_count; ++row)
    {
        actor->last_birth_seconds[row] = start;
    }

    life_update(&population, start, LIFE_YEAR_SECONDS);

    TEST_CHECK_S32(actor_table_find_row(actor, elder_id), TABLE_ROW_NONE);
    TEST_CHECK_S32(task_table_find_row(&population.tasks, elder_id), TABLE_ROW_NONE);
    TEST_CHECK(actor_table_find_row(actor, younger_id) != TABLE_ROW_NONE);

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_life_century
// Purpose:  Runs a century and more of lives, every tribe under one focus, its
//           people kept well, for each focus in turn. Everyone of the first
//           generation is gone by the end and nobody outlives LIFE_OLD_AGE_END by
//           far. Stability holds the tribes near the number they started with,
//           Devotion grows them, and Expansion grows them most of all.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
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
        for (s32 row = 0; row < population.actor.row_count; ++row)
        {
            if (population.actor.actor_type[row] == ACTOR_TYPE_AGENT)
            {
                // Born in the game, and not far past the end of old age.
                TEST_CHECK(population.actor.birth_seconds[row] >= start);
                TEST_CHECK(life_get_age(&population, row, now) <= LIFE_OLD_AGE_END + 2);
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

// ----------------------------------------------------------------------------
// Function: test_life_bodies_decay
// Purpose:  Kills one agent and lets time pass: its body, with what it carried, lies
//           until LIFE_BODY_DECAY_SECONDS after its death and is gone at the first
//           look after; the living are untouched.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_life_bodies_decay(void)
{
    static Population population;
    const s64 start = test_life_start();
    // A minute of world time.
    const s64 look = CALENDAR_SECONDS_PER_MINUTE;
    ActorTable *actor = &population.actor;

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    s32 body = TABLE_ROW_NONE;
    s32 living = TABLE_ROW_NONE;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (actor->actor_type[row] == ACTOR_TYPE_AGENT)
        {
            living = body != TABLE_ROW_NONE && living == TABLE_ROW_NONE ? row : living;
            body = body == TABLE_ROW_NONE ? row : body;
        }
    }

    TEST_CHECK(body != TABLE_ROW_NONE && living != TABLE_ROW_NONE);

    const s32 body_id = actor->actor_id[body];
    const s32 living_id = actor->actor_id[living];

    combat_kill(&population, body, start);
    TEST_CHECK(actor->death_seconds[body] == start);

    // A moment short of three months it still lies there, with all it had.
    life_update(
        &population,
        start + LIFE_BODY_DECAY_SECONDS - look,
        LIFE_BODY_DECAY_SECONDS - look);

    TEST_CHECK(actor_table_find_row(actor, body_id) != TABLE_ROW_NONE);
    TEST_CHECK(inventory_table_find_row(&population.inventory, body_id) != TABLE_ROW_NONE);
    TEST_CHECK(equipment_table_find_row(&population.equipment, body_id) != TABLE_ROW_NONE);

    // At three months it is gone, and what it had with it.
    life_update(&population, start + LIFE_BODY_DECAY_SECONDS, look);

    TEST_CHECK_S32(actor_table_find_row(actor, body_id), TABLE_ROW_NONE);
    TEST_CHECK_S32(inventory_table_find_row(&population.inventory, body_id), TABLE_ROW_NONE);
    TEST_CHECK_S32(equipment_table_find_row(&population.equipment, body_id), TABLE_ROW_NONE);
    TEST_CHECK(actor_table_find_row(actor, living_id) != TABLE_ROW_NONE);

    population_quit(&population);
}

// Documented in tests/test.h.
void
test_life_run(void)
{
    test_life_ages();
    test_life_children();
    test_life_old_age();
    test_life_bodies_decay();
    test_life_century();
}
