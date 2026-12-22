#include "app/life.h"

#include <SDL3/SDL.h>

#include "app/agent.h"
#include "app/combat.h"
#include "app/constants.h"
#include "app/home.h"
#include "app/family_tree.h"
#include "app/population.h"
#include "core/geometry.h"

static f32
life_get_lowest_need(const Agent *agent)
{
    if (!agent_has_needs(agent))
    {
        return 0.0f;
    }

    return f32_min(agent->food, f32_min(agent->water, agent->energy));
}

static int
life_is_players(const Population *population,
                const Agent *agent)
{
    const Agent *judge = agent_list_find(&population->agents, population->judge_id);

    return (
        judge != NULL &&
        judge->nation_type == agent->nation_type
    );
}

void
life_init_age(Population *population,
              Agent *agent,
              const s64 now)
{
    const AgentRole role = agent->role;
    Random stream;
    s32 age_min = LIFE_AGENT_AGE_MIN;
    s32 age_max = LIFE_AGENT_AGE_MAX;

    (void)population;

    if (role == AGENT_ROLE_JUDGE)
    {
        age_min = LIFE_JUDGE_AGE_MIN;
        age_max = LIFE_JUDGE_AGE_MAX;
    }
    else if (role == AGENT_ROLE_TRADER)
    {
        age_min = LIFE_TRADER_AGE_MIN;
        age_max = LIFE_TRADER_AGE_MAX;
    }

    random_seed(&stream, LIFE_SEED + (u32)agent->id * 2654435761u);

    const s64 years = (s64)random_uniform_s32(&stream, age_min, age_max);
    const s64 into_year = (s64)random_uniform_s32(&stream, 0, (s32)(LIFE_YEAR_SECONDS - 1));

    agent->birth_seconds = now - years * LIFE_YEAR_SECONDS - into_year;
    agent->last_birth_seconds = agent->birth_seconds;
}

s32
life_get_age(const Population *population,
             const Agent *agent,
             const s64 now)
{
    const s64 lived = now - agent->birth_seconds;

    (void)population;

    return lived <= 0 ? 0 : (s32)(lived / LIFE_YEAR_SECONDS);
}

void
life_make_child(Population *population,
                Agent *agent)
{
    (void)population;

    agent->position.z -= agent->collider_radius.z - LIFE_CHILD_HALF_HEIGHT;
    agent->collider_radius.x = LIFE_CHILD_RADIUS;
    agent->collider_radius.y = LIFE_CHILD_RADIUS;
    agent->collider_radius.z = LIFE_CHILD_HALF_HEIGHT;
    agent->is_child = 1;

    for (s32 slot = 0; slot < EQUIPMENT_SLOT_COUNT; ++slot)
    {
        equipment_take_off(agent, (EquipmentSlot)slot);
    }
}

static void
life_grow_up(Population *population,
             Agent *agent)
{
    agent->position.z += LIFE_ADULT_HALF_HEIGHT - agent->collider_radius.z;
    agent->collider_radius.x = LIFE_ADULT_RADIUS;
    agent->collider_radius.y = LIFE_ADULT_RADIUS;
    agent->collider_radius.z = LIFE_ADULT_HALF_HEIGHT;
    agent->is_child = 0;

    equipment_wear(agent, combat_make_shield(COMBAT_TRIBAL_LEVEL));
    population_set_class(population, agent, (ClassType)agent->class_type);
}

static int
life_has_room_for_child(const Population *population,
                        const Agent *mother)
{
    s32 child_ids[LIFE_CHILDREN_PER_WOMAN_MAX];
    const s32 children = family_tree_find_relatives(
        &population->family_tree[mother->nation_type],
        mother->id,
        KIN_RELATION_CHILD,
        child_ids,
        LIFE_CHILDREN_PER_WOMAN_MAX);

    return (
        children < LIFE_CHILDREN_PER_WOMAN_MAX &&
        (
            mother->household_id == INDEX_NONE ||
            home_count_members(population, mother->household_id) < HOUSEHOLD_SIZE_MAX
        )
    );
}

static void
life_bear_child(Population *population,
                Agent *mother,
                const Agent *father,
                const s64 now)
{
    const NationType nation = mother->nation_type;
    const IVec3 home = nation_get_home(nation);
    Agent *agent = population_spawn_agent(
        population,
        nation,
        vec3_make((f32)home.x + 0.5f, (f32)home.y + 0.5f, (f32)home.z),
        0.0f
    );

    life_make_child(population, agent);

    agent->birth_seconds = now;
    agent->last_birth_seconds = now;
    agent->household_id = mother->household_id;
    family_tree_set_parents(
        &population->family_tree[agent->nation_type],
        agent->id,
        mother->id,
        father->id);
    mother->last_birth_seconds = now;

    if (life_is_players(population, agent))
    {
        char text[MESSAGE_TEXT_CAPACITY];
        char child[MESSAGE_TEXT_CAPACITY];

        population_write_name(population, agent, child, sizeof(child));
        const char *mother_name = nation_get_personal_name(nation, mother->name);
        const char *father_name = nation_get_personal_name(nation, father->name);

        SDL_snprintf(
            text,
            sizeof(text),
            "%s is born to %s and %s.",
            child[0] != '\0' ? child : "A child",
            mother_name != NULL ? mother_name : "a mother",
            father_name != NULL ? father_name : "a father"
        );
        message_log_send(&population->message, text);
    }
}

void
life_update(Population *population,
            const s64 now,
            const s64 seconds)
{
    static s32 taken[AGENT_CAPACITY];
    static s32 decayed[AGENT_CAPACITY];

    AgentList *agents = &population->agents;
    const s32 agent_count = agents->count;
    const f32 years = (f32)seconds / (f32)LIFE_YEAR_SECONDS;
    s32 taken_count = 0;
    s32 decayed_count = 0;

    home_update_pairs(population, now, years);

    for (s32 index = 0; index < agent_count; ++index)
    {
        const Agent *agent = &agents->agent[index];
        const int has_decayed = (
            agent->condition == AGENT_CONDITION_DEAD &&
            now - agent->death_seconds >= LIFE_BODY_DECAY_SECONDS
        );

        if (has_decayed)
        {
            decayed[decayed_count++] = agent->id;
        }
    }

    for (s32 index = 0; index < agent_count; ++index)
    {
        Agent *agent = &agents->agent[index];
        const int is_living_agent = (
            agent->role == AGENT_ROLE_MEMBER &&
            agent->condition == AGENT_CONDITION_ALIVE &&
            agent->nation_type < NATION_TYPE_COUNT
        );

        if (!is_living_agent)
        {
            continue;
        }

        const s32 age = life_get_age(population, agent, now);

        if (agent->is_child && age >= LIFE_ADULT_AGE)
        {
            life_grow_up(population, agent);
        }

        if (age >= LIFE_OLD_AGE_START)
        {
            const f32 past = f32_min(
                1.0f,
                (f32)(age - LIFE_OLD_AGE_START) / (f32)(LIFE_OLD_AGE_END - LIFE_OLD_AGE_START)
            );

            if (random_uniform_f32(&population->life_random, 0.0f, 1.0f) < past * past * years)
            {
                taken[taken_count++] = agent->id;
                continue;
            }
        }
    }

    for (s32 index = 0; index < agent_count; ++index)
    {
        Agent *agent = &agents->agent[index];
        const int is_living_woman = (
            agent->role == AGENT_ROLE_MEMBER &&
            agent->condition == AGENT_CONDITION_ALIVE &&
            agent->nation_type < NATION_TYPE_COUNT &&
            !agent->is_child &&
            agent->gender == (u8)GENDER_FEMALE
        );

        if (!is_living_woman)
        {
            continue;
        }

        const s32 age = life_get_age(population, agent, now);
        const FamilyMember *member = family_tree_find(
            &population->family_tree[agent->nation_type],
            agent->id);
        const Agent *father = member == NULL
            ? NULL
            : agent_list_find(agents, member->partner_id);
        int is_taken = false;

        for (s32 taken_index = 0; taken_index < taken_count && !is_taken; ++taken_index)
        {
            is_taken = taken[taken_index] == agent->id;
        }

        if (
            is_taken ||
            age < LIFE_FERTILE_AGE_MIN ||
            age > LIFE_MOTHER_AGE_MAX ||
            father == NULL ||
            father->condition != AGENT_CONDITION_ALIVE ||
            life_get_age(population, father, now) > LIFE_FATHER_AGE_MAX ||
            now - agent->last_birth_seconds <
                (s64)LIFE_BIRTH_SPACING_YEARS * LIFE_YEAR_SECONDS ||
            life_get_lowest_need(agent) < NEED_WEAK_BELOW ||
            !population_has_room_for_actor(population, agent->nation_type) ||
            !life_has_room_for_child(population, agent)
        )
        {
            continue;
        }

        if (random_uniform_f32(&population->life_random, 0.0f, 1.0f) < LIFE_BIRTH_CHANCE_PER_YEAR * years)
        {
            life_bear_child(population, agent, father, now);
        }
    }

    for (s32 index = 0; index < taken_count; ++index)
    {
        const Agent *agent = agent_list_find(agents, taken[index]);

        if (life_is_players(population, agent))
        {
            char text[MESSAGE_TEXT_CAPACITY];
            char name[MESSAGE_TEXT_CAPACITY];

            population_write_name(population, agent, name, sizeof(name));

            SDL_snprintf(
                text,
                sizeof(text),
                "%s has died of old age, at %d.",
                name[0] != '\0' ? name : "One of your people",
                (int)life_get_age(population, agent, now)
            );
            message_log_send(&population->message, text);
        }

        population_remove_actor(population, taken[index]);
    }

    for (s32 index = 0; index < decayed_count; ++index)
    {
        population_remove_actor(population, decayed[index]);
    }
}
