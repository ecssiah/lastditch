// ============================================================================
// File:    src/app/life.c
// Layer:   app
// Purpose: Implementation of the actors' lives declared in app/life.h.
// ============================================================================

#include "app/life.h"

#include <SDL3/SDL.h>

#include "app/agent.h"
#include "app/combat.h"
#include "app/constants.h"
#include "app/population.h"
#include "app/rule.h"
#include "core/geometry.h"

// Finds an agent's lowest need. Returns its food, water or rest, whichever is lowest; 0 for an
// agent without needs.
static f32
life_get_lowest_need(const Agent *agent)
{
    if (!agent_has_needs(agent))
    {
        return 0.0f;
    }

    return f32_min(agent->food, f32_min(agent->water, agent->energy));
}

// Tests whether an agent is of the nation of the judge the player is. Returns true when it is.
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

// Gives an agent born before the game its age at the start: a whole number of years in its role's
// range and a time within the year, drawn from a stream of its own seeded with LIFE_SEED and its
// id, so that it shifts no other draw. Members are in their twenties, judges in their early forties
// and traders between LIFE_TRADER_AGE_MIN and LIFE_TRADER_AGE_MAX. Raiders, who come and go, are
// given no age.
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

// Tells an agent's age in whole years.
s32
life_get_age(const Population *population,
             const Agent *agent,
             const s64 now)
{
    const s64 lived = now - agent->birth_seconds;

    (void)population;

    return lived <= 0 ? 0 : (s32)(lived / LIFE_YEAR_SECONDS);
}

// Makes an agent a child: smaller, its collider shrunk to the child's body with its feet where they
// were, and wearing nothing.
void
life_make_child(Population *population,
                Agent *agent)
{
    (void)population;

    // The feet stay where they were as the middle comes down.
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

// Makes a child grown: its collider an agent's, its feet where they were, and wearing the personal
// shield.
static void
life_grow_up(Agent *agent)
{
    agent->position.z += LIFE_ADULT_HALF_HEIGHT - agent->collider_radius.z;
    agent->collider_radius.x = LIFE_ADULT_RADIUS;
    agent->collider_radius.y = LIFE_ADULT_RADIUS;
    agent->collider_radius.z = LIFE_ADULT_HALF_HEIGHT;
    agent->is_child = 0;

    equipment_wear(agent, combat_make_shield(COMBAT_TRIBAL_LEVEL));
}

// Brings a child of a mother and father into their tribe, at its home: a new agent, of the gender
// the tribe has fewer of, named, born now, a child. The player hears of it if it is its own tribe.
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
    agent->mother_id = mother->id;
    agent->father_id = father->id;
    mother->last_birth_seconds = now;

    if (life_is_players(population, agent))
    {
        char text[MESSAGE_TEXT_CAPACITY];
        const char *child = nation_get_personal_name(nation, agent->name);
        const char *mother_name = nation_get_personal_name(nation, mother->name);
        const char *father_name = nation_get_personal_name(nation, father->name);

        SDL_snprintf(
            text,
            sizeof(text),
            "%s is born to %s and %s.",
            child != NULL ? child : "A child",
            mother_name != NULL ? mother_name : "a mother",
            father_name != NULL ? father_name : "a father"
        );
        message_log_send(&population->message, text);
    }
}

// Runs the agents' lives over the world time since the last look. Children of LIFE_ADULT_AGE grow
// up: their collider grows to an agent's, their feet where they were, and they put on the personal
// shield. Old age may take a tribe's agent of LIFE_OLD_AGE_START or more, its chance in a year
// rising with the square of its years past it to certainty at LIFE_OLD_AGE_END; it is gone, as one
// buried. A tribe's woman of LIFE_FERTILE_AGE_MIN to LIFE_MOTHER_AGE_MAX who is well, whose last
// child was at least LIFE_BIRTH_SPACING_YEARS ago, and who has a man of LIFE_FERTILE_AGE_MIN to
// LIFE_FATHER_AGE_MAX in her tribe, may have a child by him, as often as her focus's
// births_per_woman over her fertile years, while there is room for another agent. The player hears
// of each birth and death in its own tribe. Last, every body that has lain LIFE_BODY_DECAY_SECONDS
// since its death has decayed, and is gone with what it carried.
void
life_update(Population *population,
            const s64 now,
            const s64 seconds)
{
    static s32 taken[AGENT_CAPACITY];
    static s32 decayed[AGENT_CAPACITY];
    static Agent *men[NATION_TYPE_COUNT][AGENT_CAPACITY];

    AgentList *agents = &population->agents;
    const s32 agent_count = agents->count;
    const f32 years = (f32)seconds / (f32)LIFE_YEAR_SECONDS;
    s32 taken_count = 0;
    s32 decayed_count = 0;
    s32 man_count[NATION_TYPE_COUNT] = { 0 };

    // The bodies that have lain long enough have decayed. They go at the end, by id.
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

    // Children grow up, old age takes whom it takes, and the men who could father a
    // child are found. The ids of those taken are kept, since the list shifts as each goes.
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
            life_grow_up(agent);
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

        const int is_father = (
            !agent->is_child &&
            agent->gender == (u8)GENDER_MALE &&
            age >= LIFE_FERTILE_AGE_MIN &&
            age <= LIFE_FATHER_AGE_MAX
        );

        if (is_father)
        {
            men[agent->nation_type][man_count[agent->nation_type]++] = agent;
        }
    }

    // Women who can have a child may.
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

        const NationType nation = agent->nation_type;
        const s32 age = life_get_age(population, agent, now);
        int is_taken = false;

        for (s32 taken_index = 0; taken_index < taken_count && !is_taken; ++taken_index)
        {
            is_taken = taken[taken_index] == agent->id;
        }

        if (
            is_taken ||
            age < LIFE_FERTILE_AGE_MIN ||
            age > LIFE_MOTHER_AGE_MAX ||
            man_count[nation] == 0 ||
            now - agent->last_birth_seconds <
                (s64)LIFE_BIRTH_SPACING_YEARS * LIFE_YEAR_SECONDS ||
            life_get_lowest_need(agent) < NEED_WEAK_BELOW ||
            !population_has_room_for_actor(population)
        )
        {
            continue;
        }

        const f32 per_year =
            FOCUS_TABLE[population->nation_focus[nation]].births_per_woman /
            (f32)(LIFE_MOTHER_AGE_MAX - LIFE_FERTILE_AGE_MIN);

        if (random_uniform_f32(&population->life_random, 0.0f, 1.0f) < per_year * years)
        {
            const s32 father_index = random_uniform_s32(
                &population->life_random,
                0,
                man_count[nation] - 1
            );
            const Agent *father = men[nation][father_index];

            life_bear_child(population, agent, father, now);
        }
    }

    // Those old age took are gone. The list shifts as each is removed, so they go by id.
    for (s32 index = 0; index < taken_count; ++index)
    {
        const Agent *agent = agent_list_find(agents, taken[index]);

        if (life_is_players(population, agent))
        {
            char text[MESSAGE_TEXT_CAPACITY];
            const char *name = nation_get_personal_name(agent->nation_type, agent->name);

            SDL_snprintf(
                text,
                sizeof(text),
                "%s has died of old age, at %d.",
                name != NULL ? name : "One of your people",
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
