// ============================================================================
// File:    src/app/life.c
// Layer:   app
// Purpose: Implementation of the actors' lives declared in app/life.h.
// ============================================================================

#include "app/life.h"

#include <SDL3/SDL.h>

#include "app/combat.h"
#include "app/constants.h"
#include "app/population.h"
#include "app/rule.h"
#include "core/geometry.h"

// ----------------------------------------------------------------------------
// Function: life_get_lowest_need
// Purpose:  Finds an agent's lowest need.
// Params:   population - population database
//           actor_id   - the agent
// Returns:  Its food, water or rest, whichever is lowest; 0 with no need row.
// Reads:    population.need
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
life_get_lowest_need(const Population *population,
                     const s32 actor_id)
{
    const NeedTable *need = &population->need;
    const s32 row = need_table_find_row(need, actor_id);

    if (row == TABLE_ROW_NONE)
    {
        return 0.0f;
    }

    return f32_min(need->food[row], f32_min(need->water[row], need->energy[row]));
}

// ----------------------------------------------------------------------------
// Function: life_is_players
// Purpose:  Tests whether an actor is of the nation of the judge the player is.
// Params:   population - population database
//           row        - row of the actor in the actor table
// Returns:  true when it is.
// Reads:    population.judge_id, actor.nation_type
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
life_is_players(const Population *population,
                const s32 row)
{
    const s32 judge_row = actor_table_find_row(&population->actor, population->judge_id);

    return (
        judge_row != TABLE_ROW_NONE &&
        population->actor.nation_type[judge_row] == population->actor.nation_type[row]
    );
}

// Documented in src/app/life.h.
void
life_init_age(Population *population,
              const s32 row,
              const s64 now)
{
    ActorTable *actor = &population->actor;
    const ActorType type = (ActorType)actor->actor_type[row];
    Random stream;
    s32 age_min = LIFE_AGENT_AGE_MIN;
    s32 age_max = LIFE_AGENT_AGE_MAX;

    if (type == ACTOR_TYPE_JUDGE)
    {
        age_min = LIFE_JUDGE_AGE_MIN;
        age_max = LIFE_JUDGE_AGE_MAX;
    }
    else if (type == ACTOR_TYPE_TRADER)
    {
        age_min = LIFE_TRADER_AGE_MIN;
        age_max = LIFE_TRADER_AGE_MAX;
    }

    random_seed(&stream, LIFE_SEED + (u32)actor->actor_id[row] * 2654435761u);

    const s64 years = (s64)random_uniform_s32(&stream, age_min, age_max);
    const s64 into_year = (s64)random_uniform_s32(&stream, 0, (s32)(LIFE_YEAR_SECONDS - 1));

    actor->birth_seconds[row] = now - years * LIFE_YEAR_SECONDS - into_year;
    actor->last_birth_seconds[row] = actor->birth_seconds[row];
}

// Documented in src/app/life.h.
s32
life_get_age(const Population *population,
             const s32 row,
             const s64 now)
{
    const s64 lived = now - population->actor.birth_seconds[row];

    return lived <= 0 ? 0 : (s32)(lived / LIFE_YEAR_SECONDS);
}

// Documented in src/app/life.h.
void
life_make_child(Population *population,
                const s32 row)
{
    ActorTable *actor = &population->actor;
    const s32 equipment_row =
        equipment_table_find_row(&population->equipment, actor->actor_id[row]);

    // The feet stay where they were as the middle comes down.
    actor->position[AXIS_Z][row] -= actor->collider_radius[AXIS_Z][row] - LIFE_CHILD_HALF_HEIGHT;
    actor->collider_radius[AXIS_X][row] = LIFE_CHILD_RADIUS;
    actor->collider_radius[AXIS_Y][row] = LIFE_CHILD_RADIUS;
    actor->collider_radius[AXIS_Z][row] = LIFE_CHILD_HALF_HEIGHT;
    actor->is_child[row] = 1;

    for (s32 slot = 0; slot < EQUIPMENT_SLOT_COUNT && equipment_row != TABLE_ROW_NONE; ++slot)
    {
        equipment_table_take_off(&population->equipment, equipment_row, (EquipmentSlot)slot);
    }
}

// ----------------------------------------------------------------------------
// Function: life_grow_up
// Purpose:  Makes a child grown: its collider an agent's, its feet where they were,
//           and wearing the personal shield.
// Params:   population - population database
//           row        - row of the actor in the actor table
// Returns:  nothing
// Reads:    actor.collider_radius
// Writes:   actor.is_child, actor.collider_radius, actor.position, population.equipment
// ----------------------------------------------------------------------------
static void
life_grow_up(Population *population,
             const s32 row)
{
    ActorTable *actor = &population->actor;
    const s32 equipment_row =
        equipment_table_find_row(&population->equipment, actor->actor_id[row]);

    actor->position[AXIS_Z][row] += LIFE_ADULT_HALF_HEIGHT - actor->collider_radius[AXIS_Z][row];
    actor->collider_radius[AXIS_X][row] = LIFE_ADULT_RADIUS;
    actor->collider_radius[AXIS_Y][row] = LIFE_ADULT_RADIUS;
    actor->collider_radius[AXIS_Z][row] = LIFE_ADULT_HALF_HEIGHT;
    actor->is_child[row] = 0;

    if (equipment_row != TABLE_ROW_NONE)
    {
        equipment_table_wear(
            &population->equipment,
            equipment_row,
            combat_make_shield(COMBAT_TRIBAL_LEVEL)
        );
    }
}

// ----------------------------------------------------------------------------
// Function: life_bear_child
// Purpose:  Brings a child of a mother and father into their tribe, at its home: a
//           new agent, of the gender the tribe has fewer of, named, born now, a child.
//           The player hears of it if it is its own tribe.
// Params:   population - population database
//           mother     - row of the mother in the actor table
//           father     - row of the father in the actor table
//           now        - world time, in seconds since the world began
// Returns:  nothing
// Reads:    actor, NATION_DIRECTION
// Writes:   actor, population.message; see population_spawn_agent
// ----------------------------------------------------------------------------
static void
life_bear_child(Population *population,
                const s32 mother,
                const s32 father,
                const s64 now)
{
    ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[mother];
    const IVec3 home = nation_get_home(nation);
    const s32 row = population_spawn_agent(
        population,
        nation,
        vec3_make((f32)home.x + 0.5f, (f32)home.y + 0.5f, (f32)home.z),
        0.0f
    );

    life_make_child(population, row);

    actor->birth_seconds[row] = now;
    actor->last_birth_seconds[row] = now;
    actor->mother_id[row] = actor->actor_id[mother];
    actor->father_id[row] = actor->actor_id[father];
    actor->last_birth_seconds[mother] = now;

    if (life_is_players(population, row))
    {
        char text[MESSAGE_TEXT_CAPACITY];
        const char *child = nation_get_personal_name(nation, actor->name[row]);
        const char *mother_name = nation_get_personal_name(nation, actor->name[mother]);
        const char *father_name = nation_get_personal_name(nation, actor->name[father]);

        SDL_snprintf(
            text,
            sizeof(text),
            "%s is born to %s and %s.",
            child != NULL ? child : "A child",
            mother_name != NULL ? mother_name : "a mother",
            father_name != NULL ? father_name : "a father"
        );
        message_table_send(&population->message, text);
    }
}

// Documented in src/app/life.h.
void
life_update(Population *population,
            const s64 now,
            const s64 seconds)
{
    static s32 taken[ACTOR_CAPACITY];
    static s32 decayed[ACTOR_CAPACITY];
    static s32 men[NATION_TYPE_COUNT][ACTOR_CAPACITY];

    ActorTable *actor = &population->actor;
    const s32 row_count = actor->row_count;
    const f32 years = (f32)seconds / (f32)LIFE_YEAR_SECONDS;
    s32 taken_count = 0;
    s32 decayed_count = 0;
    s32 man_count[NATION_TYPE_COUNT] = { 0 };

    // The bodies that have lain long enough have decayed. They go at the end, by key.
    for (s32 row = 0; row < row_count; ++row)
    {
        const int has_decayed = (
            actor->condition[row] == ACTOR_CONDITION_DEAD &&
            now - actor->death_seconds[row] >= LIFE_BODY_DECAY_SECONDS
        );

        if (has_decayed)
        {
            decayed[decayed_count++] = actor->actor_id[row];
        }
    }

    // Children grow up, old age takes whom it takes, and the men who could father a
    // child are found.
    for (s32 row = 0; row < row_count; ++row)
    {
        const int is_living_agent = (
            actor->actor_type[row] == ACTOR_TYPE_AGENT &&
            actor->condition[row] == ACTOR_CONDITION_ALIVE &&
            actor->nation_type[row] < NATION_TYPE_COUNT
        );

        if (!is_living_agent)
        {
            continue;
        }

        const s32 age = life_get_age(population, row, now);

        if (actor->is_child[row] && age >= LIFE_ADULT_AGE)
        {
            life_grow_up(population, row);
        }

        if (age >= LIFE_OLD_AGE_START)
        {
            const f32 past = f32_min(
                1.0f,
                (f32)(age - LIFE_OLD_AGE_START) / (f32)(LIFE_OLD_AGE_END - LIFE_OLD_AGE_START)
            );

            if (random_uniform_f32(&population->life_random, 0.0f, 1.0f) < past * past * years)
            {
                taken[taken_count++] = row;
                continue;
            }
        }

        const int is_father = (
            !actor->is_child[row] &&
            actor->gender[row] == (u8)GENDER_MALE &&
            age >= LIFE_FERTILE_AGE_MIN &&
            age <= LIFE_FATHER_AGE_MAX
        );

        if (is_father)
        {
            men[actor->nation_type[row]][man_count[actor->nation_type[row]]++] = row;
        }
    }

    // Women who can have a child may.
    for (s32 row = 0; row < row_count; ++row)
    {
        const int is_living_woman = (
            actor->actor_type[row] == ACTOR_TYPE_AGENT &&
            actor->condition[row] == ACTOR_CONDITION_ALIVE &&
            actor->nation_type[row] < NATION_TYPE_COUNT &&
            !actor->is_child[row] &&
            actor->gender[row] == (u8)GENDER_FEMALE
        );

        if (!is_living_woman)
        {
            continue;
        }

        const NationType nation = actor->nation_type[row];
        const s32 age = life_get_age(population, row, now);
        int is_taken = false;

        for (s32 index = 0; index < taken_count && !is_taken; ++index)
        {
            is_taken = taken[index] == row;
        }

        if (
            is_taken ||
            age < LIFE_FERTILE_AGE_MIN ||
            age > LIFE_MOTHER_AGE_MAX ||
            man_count[nation] == 0 ||
            now - actor->last_birth_seconds[row] <
                (s64)LIFE_BIRTH_SPACING_YEARS * LIFE_YEAR_SECONDS ||
            life_get_lowest_need(population, actor->actor_id[row]) < NEED_WEAK_BELOW ||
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
            const s32 father = men[nation][father_index];

            life_bear_child(population, row, father, now);
        }
    }

    // Those old age took are gone. Rows move as each is removed, so they go by key.
    for (s32 index = 0; index < taken_count; ++index)
    {
        taken[index] = actor->actor_id[taken[index]];
    }

    for (s32 index = 0; index < taken_count; ++index)
    {
        const s32 row = actor_table_find_row(actor, taken[index]);

        if (life_is_players(population, row))
        {
            char text[MESSAGE_TEXT_CAPACITY];
            const char *name = nation_get_personal_name(actor->nation_type[row], actor->name[row]);

            SDL_snprintf(
                text,
                sizeof(text),
                "%s has died of old age, at %d.",
                name != NULL ? name : "One of your people",
                (int)life_get_age(population, row, now)
            );
            message_table_send(&population->message, text);
        }

        population_remove_actor(population, taken[index]);
    }

    for (s32 index = 0; index < decayed_count; ++index)
    {
        population_remove_actor(population, decayed[index]);
    }
}
