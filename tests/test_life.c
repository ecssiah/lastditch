#include "test.h"

#include <string.h>

#include "app/clock.h"
#include "app/combat.h"
#include "app/item.h"
#include "app/life.h"
#include "app/trade.h"
#include "app/debug.h"
#include "app/family_tree.h"
#include "app/home.h"
#include "app/immigration.h"
#include "app/action.h"
#include "app/population.h"
#include "app/survival.h"

#define TEST_LIFE_HOME_SECONDS 14400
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
        if (type == AGENT_ROLE_MEMBER)
        {
            TEST_CHECK_S32(
                family_tree_find(&population.family_tree[agent->nation_type], agent->id)
                    ->mother_id,
                AGENT_ID_NONE);
        }
        TEST_CHECK(agent->birth_seconds == other->birth_seconds);
    }
    TEST_TALLY_END();

    population_quit(&population);
    population_quit(&again);
}

static void
test_life_children(void)
{
    static World world;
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
        const FamilyMember *member = family_tree_find(
            &population.family_tree[agent->nation_type],
            agent->id);
        const Agent *mother = agent_list_find(agents, member->mother_id);
        const Agent *father = agent_list_find(agents, member->father_id);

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
        TEST_CHECK_S32(survival_choose_activity(&world, &population, agent), ACTIVITY_REST);
        TEST_CHECK(agent->class_type < CLASS_COUNT);
        TEST_CHECK(equipment_get_worn(agent, EQUIPMENT_SLOT_HEAD) == NULL);
    }
    TEST_TALLY_END();

    life_update(&population, start, 100 * LIFE_YEAR_SECONDS);
    TEST_CHECK_S32(agents->count, before + women);

    const Agent *child = &agents->agent[before];
    const f32 feet = child->position.z - child->collider_radius.z;

    life_update(&population, start + (s64)LIFE_ADULT_AGE * LIFE_YEAR_SECONDS, 1);

    TEST_CHECK_S32(child->is_child, 0);
    TEST_CHECK_F32(child->collider_radius.z, LIFE_ADULT_HALF_HEIGHT, 0.0f);
    TEST_CHECK_F32(child->position.z - child->collider_radius.z, feet, 1e-5f);
    TEST_CHECK(equipment_get_worn(child, EQUIPMENT_SLOT_WAIST) != NULL);
    TEST_CHECK_S32(
        equipment_get_worn(child, EQUIPMENT_SLOT_HEAD)->type,
        CLASS_HAT[child->class_type]);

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
test_life_cousins_stay_apart(Population *population,
                             const s64 now)
{
    Agent *spawned[6];

    for (s32 index = 0; index < 6; ++index)
    {
        spawned[index] = population_spawn_agent(
            population,
            NATION_TYPE_WOLF,
            vec3_make(0.0f, 0.0f, 0.0f),
            0.0f);
        spawned[index]->birth_seconds = now - 25 * (s64)LIFE_YEAR_SECONDS;
    }

    spawned[4]->gender = (u8)GENDER_FEMALE;
    spawned[5]->gender = (u8)GENDER_MALE;

    family_tree_set_parents(
        &population->family_tree[NATION_TYPE_WOLF],
        spawned[2]->id,
        spawned[0]->id,
        AGENT_ID_NONE);
    family_tree_set_parents(
        &population->family_tree[NATION_TYPE_WOLF],
        spawned[3]->id,
        spawned[0]->id,
        AGENT_ID_NONE);
    family_tree_set_parents(
        &population->family_tree[NATION_TYPE_WOLF],
        spawned[4]->id,
        spawned[2]->id,
        AGENT_ID_NONE);
    family_tree_set_parents(
        &population->family_tree[NATION_TYPE_WOLF],
        spawned[5]->id,
        spawned[3]->id,
        AGENT_ID_NONE);

    TEST_CHECK_S32(
        family_tree_get_relation(
            &population->family_tree[NATION_TYPE_WOLF],
            spawned[4]->id,
            spawned[5]->id),
        KIN_RELATION_COUSIN);

    home_update_pairs(population, now, 100.0f);

    TEST_CHECK(
        family_tree_find(
            &population->family_tree[NATION_TYPE_WOLF],
            spawned[4]->id)->partner_id != spawned[5]->id);
    TEST_CHECK(spawned[4]->household_id != INDEX_NONE);
    TEST_CHECK(spawned[5]->household_id != INDEX_NONE);
}

static void
test_life_families(void)
{
    static Population population;
    const s64 start = test_life_start();

    memset(&population, 0, sizeof(population));
    test_init_population(&population);

    s32 partnered = 0;

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const FamilyTree *tree = &population.family_tree[nation];

        TEST_CHECK(tree->count > 0);

        for (s32 index = 0; index < tree->count; ++index)
        {
            TEST_CHECK(
                nation_get_surname((NationType)nation, tree->member[index].surname) != NULL);

            for (s32 other = 0; other < index; ++other)
            {
                TEST_CHECK(tree->member[index].surname != tree->member[other].surname);
            }
        }
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < population.agents.count; ++index)
    {
        const Agent *agent = &population.agents.agent[index];

        if (agent->role != AGENT_ROLE_MEMBER)
        {
            continue;
        }

        const FamilyTree *tree = &population.family_tree[agent->nation_type];
        const FamilyMember *member = family_tree_find(tree, agent->id);
        const Agent *partner = agent_list_find(&population.agents, member->partner_id);

        if (partner != NULL)
        {
            ++partnered;

            TEST_CHECK(partner->gender != agent->gender);
            TEST_CHECK_S32(partner->nation_type, agent->nation_type);
            TEST_CHECK_S32(partner->household_id, agent->household_id);
            TEST_CHECK_S32(
                family_tree_get_relation(tree, agent->id, partner->id),
                KIN_RELATION_PARTNER);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(partnered, 0);
    TEST_CHECK_S32(population.household_count, INITIAL_POPULATION_SIZE * NATION_TYPE_COUNT);

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < population.agents.count; ++index)
    {
        const Agent *agent = &population.agents.agent[index];

        if (agent->role == AGENT_ROLE_MEMBER)
        {
            TEST_CHECK(agent->household_id != INDEX_NONE);
        }
    }
    TEST_TALLY_END();

    test_life_cousins_stay_apart(&population, start);

    life_update(&population, start, 100 * LIFE_YEAR_SECONDS);

    const Agent *child = &population.agents.agent[population.agents.count - 1];
    FamilyTree *tree = &population.family_tree[child->nation_type];
    const s32 mother_id = family_tree_find(tree, child->id)->mother_id;
    const s32 father_id = family_tree_find(tree, child->id)->father_id;
    const Agent *mother = agent_list_find(&population.agents, mother_id);
    const Agent *father = agent_list_find(&population.agents, father_id);

    TEST_CHECK(mother != NULL && father != NULL);
    TEST_CHECK_S32(child->household_id, mother->household_id);
    TEST_CHECK_S32(
        family_tree_find(tree, child->id)->surname,
        family_tree_find(tree, father_id)->surname);
    TEST_CHECK_S32(family_tree_get_relation(tree, child->id, mother->id), KIN_RELATION_PARENT);
    TEST_CHECK_S32(family_tree_get_relation(tree, father->id, child->id), KIN_RELATION_CHILD);

    Agent *sibling = population_spawn_agent(&population, child->nation_type, child->position, 0.0f);
    Agent *grandchild = population_spawn_agent(
        &population, child->nation_type, child->position, 0.0f);

    family_tree_set_parents(tree, sibling->id, mother_id, father_id);
    family_tree_set_parents(tree, grandchild->id, sibling->id, AGENT_ID_NONE);

    TEST_CHECK_S32(family_tree_get_relation(tree, child->id, sibling->id), KIN_RELATION_SIBLING);
    TEST_CHECK_S32(
        family_tree_get_relation(tree, grandchild->id, father_id),
        KIN_RELATION_GRANDPARENT);
    TEST_CHECK_S32(
        family_tree_get_relation(tree, grandchild->id, child->id),
        KIN_RELATION_PARENTS_SIBLING);
    TEST_CHECK_S32(
        family_tree_get_relation(tree, child->id, grandchild->id),
        KIN_RELATION_SIBLINGS_CHILD);
}

static void
test_life_homes(void)
{
    static World world;
    static Population population;
    static Action action;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    world_init(&world);
    test_init_population(&population);
    action_init(&action);
    population.raiders_are_enabled = 0;

    static Debug debug;

    debug_init(&debug, test_get_arena(), &world);

    const s32 start_vertex_count = debug.static_vertex_count;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(TEST_LIFE_HOME_SECONDS); ++step)
    {
        action_update(&action, &world, &population);
    }

    debug.is_visible = true;
    debug.option[DEBUG_OPTION_AREAS] = true;
    debug_update(&debug, &world, &population);

    TEST_CHECK(debug.static_vertex_count > start_vertex_count);

    s32 lived_in = 0;
    s32 furnished = 0;

    for (s32 index = 0; index < population.household_count; ++index)
    {
        const Structure *home = structure_list_find(
            &population.structures,
            population.household[index].structure_id);
        IVec3 store;
        IVec3 bed;

        if (home_count_members(&population, index) == 0)
        {
            continue;
        }

        ++lived_in;

        if (home != NULL)
        {
            const Area *room = area_list_find(&world.area, home->area_id);

            TEST_CHECK(room != NULL && room->area_type == AREA_TYPE_ROOM);
        }

        furnished += (
            home != NULL &&
            home->is_complete &&
            home_get_cell(home, HOME_SLOT_STORAGE, &store) &&
            world_get_block_type(&world, store.x, store.y, store.z) == BLOCK_TYPE_STORAGE &&
            home_get_cell(home, 1, &bed) &&
            world_get_block_type(&world, bed.x, bed.y, bed.z) == BLOCK_TYPE_BED
        );
    }

    TEST_CHECK(lived_in > 0);
    TEST_CHECK(furnished * 2 > lived_in);

    Agent *agent = NULL;

    for (s32 index = 0; index < population.agents.count && agent == NULL; ++index)
    {
        Agent *found = &population.agents.agent[index];

        IVec3 bed;

        agent = (
            found->role == AGENT_ROLE_MEMBER && home_find_bed(&world, &population, found, &bed)
            ? found
            : NULL
        );
    }

    TEST_CHECK(agent != NULL);

    agent->task_count = 0;
    agent->activity = (u8)ACTIVITY_REST;
    agent->energy = 0.1f;
    agent->food = 1.0f;
    agent->water = 1.0f;
    TEST_CHECK(home_append_sleep(&world, &population, agent));

    s32 slept = false;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(120) && agent->energy < NEED_REST_UNTIL; ++step)
    {
        action_update(&action, &world, &population);
        slept = slept || (agent->task_count > 0 && agent->task[0].type == TASK_TYPE_SLEEP);
    }

    TEST_CHECK(slept);
    TEST_CHECK(agent->energy >= NEED_REST_UNTIL);

    population_quit(&population);
    world_quit(&world);
}

static void
test_life_immigrants(void)
{
    static World world;
    static Population population;

    memset(&world, 0, sizeof(world));
    memset(&population, 0, sizeof(population));
    world_init(&world);
    test_init_population(&population);

    const NationType nation = NATION_TYPE_WOLF;
    ImmigrantShip *ship = &population.immigrant_ship[nation];
    const s32 before = population.agents.count;

    ship->steps_left = 1;
    immigration_update(&world, &population);
    TEST_CHECK_S32(ship->phase, SHIP_PHASE_AWAY);

    population.immigration_is_enabled = 1;
    population.ship[nation].phase = SHIP_PHASE_AWAY;
    population.ship[nation].steps_left = SHIP_AWAY_STEPS;
    ship->steps_left = 1;
    immigration_update(&world, &population);
    TEST_CHECK_S32(ship->phase, SHIP_PHASE_ARRIVING);

    const s32 passengers = ship->passenger_count;

    TEST_CHECK(passengers >= 1 && passengers <= IMMIGRANT_GROUP_MAX);

    ship->steps_left = 1;
    immigration_update(&world, &population);
    TEST_CHECK_S32(ship->phase, SHIP_PHASE_OPEN);
    TEST_CHECK_S32(population.agents.count, before + passengers);
    TEST_CHECK_S32(population.nation_joined_count[nation], passengers);

    const Agent *agent = &population.agents.agent[population.agents.count - 1];

    TEST_CHECK_S32(agent->role, AGENT_ROLE_MEMBER);
    TEST_CHECK_S32(agent->nation_type, nation);
    TEST_CHECK_S32(agent->is_child, 0);
    TEST_CHECK(family_tree_find(&population.family_tree[nation], agent->id) != NULL);
    TEST_CHECK_S32(
        family_tree_find(&population.family_tree[nation], agent->id)->mother_id,
        AGENT_ID_NONE);

    life_update(&population, test_life_start(), 1);
    TEST_CHECK(agent->household_id != INDEX_NONE);

    static Action action;

    action_init(&action);
    population.raiders_are_enabled = 0;

    for (s32 step = 0; step < STEPS_FROM_SECONDS(10); ++step)
    {
        action_update(&action, &world, &population);
    }

    TEST_CHECK_S32(world_get_floor((s32)f32_floor(agent->position.z)), ROOF_FLOOR_NUMBER);

    population_quit(&population);
    world_quit(&world);
}

static void
test_life_century(void)
{
    static Population population;
    const s64 start = test_life_start();
    const s64 look = (s64)TEST_LIFE_LOOK_DAYS * (s64)CALENDAR_SECONDS_PER_DAY;

    {
        memset(&population, 0, sizeof(population));
        test_init_population(&population);
        population.raiders_are_enabled = 0;

        s64 now = start;

        for (; now < start + (s64)TEST_LIFE_CENTURY_YEARS * LIFE_YEAR_SECONDS; now += look)
        {
            life_update(&population, now, look);
        }

        const s32 living = test_life_count_living(&population, NULL);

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

        const s32 first = INITIAL_POPULATION_SIZE * NATION_TYPE_COUNT;

        TEST_CHECK(living * 2 >= first && living <= first * 3);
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
    test_life_families();
    test_life_homes();
    test_life_immigrants();
    test_life_century();
}
