// ============================================================================
// File:    src/app/population.c
// Layer:   app
// Purpose: Implementation of the population database declared in
//          app/population.h.
// ============================================================================

#include "app/population.h"

#include <assert.h>
#include <string.h>

#include "app/clock.h"
#include "app/combat.h"
#include "app/design.h"
#include "app/direction.h"
#include "app/judge.h"
#include "app/life.h"
#include "app/rule.h"
#include "app/trade.h"
#include "core/geometry.h"
#include "core/log.h"

// Choices private to spawning.
// Height above a nation's home at which its judge starts falling.
#define POPULATION_JUDGE_DROP 1

// What an agent of each class wears on its head, so that its class can be seen: a cap for a
// soldier, a merchant's cap for a dealer, a wrap for one of the faith.
const ItemType SPECIALIZATION_HAT[SPECIALIZATION_COUNT] =
{
    ITEM_TYPE_MILITARY_CAP,
    ITEM_TYPE_HEAD_WRAP,
    ITEM_TYPE_MERCHANT_CAP
};

// Gives an agent a class, or takes its class away, and changes its hat to match: the hat of its old
// class comes off, and that of its new one, if it has one, goes on. Every change of class goes
// through here, so an agent always wears the hat of its class. A new soldier with its hands free is
// issued a firearm, and one who leaves the Military hands it back. Only what is worn on the head as
// a class hat is taken off, so a judge's crown is never lost this way.
void
population_set_specialization(Population *population,
                              Agent *agent,
                              const SpecializationType specialization)
{
    const int was_military = agent->specialization == (u8)SPECIALIZATION_MILITARY;

    (void)population;

    agent->specialization = (u8)specialization;

    const Item *worn = equipment_get_worn(agent, EQUIPMENT_SLOT_HEAD);

    for (s32 kind = 0; kind < SPECIALIZATION_COUNT && worn != NULL; ++kind)
    {
        if (worn->type == SPECIALIZATION_HAT[kind])
        {
            equipment_take_off(agent, EQUIPMENT_SLOT_HEAD);
            worn = NULL;
        }
    }

    if (specialization < SPECIALIZATION_COUNT)
    {
        equipment_wear(agent, item_make(SPECIALIZATION_HAT[specialization], 1.0f, 1.0f));
    }

    // A soldier is issued a firearm, if its hands are free, and hands it back when it
    // is a soldier no longer.
    const Item *held = equipment_get_worn(agent, EQUIPMENT_SLOT_HAND);

    if (specialization == SPECIALIZATION_MILITARY && held == NULL)
    {
        equipment_wear(agent, combat_make_firearm(COMBAT_TRIBAL_LEVEL));
    }
    else if (
        specialization != SPECIALIZATION_MILITARY &&
        was_military &&
        held != NULL &&
        held->type == ITEM_TYPE_FIREARM
    )
    {
        equipment_take_off(agent, EQUIPMENT_SLOT_HAND);
    }
}

// Inserts a judge above the roof, named from its nation's list, wearing the crown of its nation and
// a personal shield.
static s32
population_init_judge(Population *population,
                      const NationType nation_type,
                      const Vec3 position,
                      const f32 yaw)
{
    AgentRecord record;
    record.role = AGENT_ROLE_JUDGE;
    record.nation_type = nation_type;
    record.move_speed = JUDGE_DEFAULT_MOVE_SPEED;
    record.turn_speed = JUDGE_DEFAULT_TURN_SPEED;
    record.position = position;
    record.position_target = record.position;
    record.rotation_target = vec3_make(0.0f, 0.0f, yaw);
    record.movement_yaw = yaw;
    record.velocity = vec3_make(0.0f, 0.0f, 0.0f);
    record.collision_enabled = true;
    record.collider_radius = vec3_make(0.30f, 0.30f, 0.90f);
    record.is_grounded = false;

    Agent *judge = agent_list_add(&population->agents, &record);

    population_assign_gender(population, judge);
    population_name_actor(population, judge);

    equipment_wear(judge, item_make_judge_crown(judge->nation_type));
    equipment_wear(judge, combat_make_shield(COMBAT_TRIBAL_LEVEL));

    LOG_INFO(
        "Generated %s judge, ID: %i, at (%.1f %.1f %.1f)",
        NATION_TYPE_NAME[judge->nation_type],
        (int)judge->id,
        (double)judge->position.x,
        (double)judge->position.y,
        (double)judge->position.z
    );

    return judge->id;
}

// Inserts the judge of every nation, at its nation's home and facing the tower. Home is never a
// stash spot, so no pile buries a judge there. Judges have no tasks, so they stand still until the
// player takes one. Runs after the agents and draws no random numbers, so the agents' keys and
// positions do not depend on it.
static void
population_init_nation_judges(Population *population)
{
    for (s32 nation_row = 0; nation_row < NATION_TYPE_COUNT; ++nation_row)
    {
        const NationType nation_type = NATION_SPAWN_ORDER[nation_row];
        const IVec3 home = nation_get_home(nation_type);
        const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation_type]];
        f32 yaw = f32_to_degrees(f32_atan2((f32)-normal[AXIS_Y], (f32)-normal[AXIS_X]));

        if (yaw < 0.0f)
        {
            yaw += 360.0f;
        }

        population_init_judge(
            population,
            nation_type,
            vec3_make((f32)home.x, (f32)home.y, (f32)(home.z + POPULATION_JUDGE_DROP)),
            yaw
        );
    }
}

// Gives each nation's agents the split its judge's first focus aims for, in key order. The player's
// judge starts from the same table and can change it from the menu.
static void
population_init_specializations(Population *population)
{
    s32 given[NATION_TYPE_COUNT] = { 0 };

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];

        if (agent->role != AGENT_ROLE_MEMBER)
        {
            continue;
        }

        const NationType nation = agent->nation_type;
        s32 first = given[nation]++;

        for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
        {
            const s32 count =
                FOCUS_TABLE[JUDGE_TEMPERAMENT_TABLE[nation].first_focus].specialization_count[kind];

            if (first < count)
            {
                population_set_specialization(population, agent, (SpecializationType)kind);
                break;
            }

            first -= count;
        }
    }
}

// Tells whether one more actor fits: the agent list holds AGENT_CAPACITY agents.
int
population_has_room_for_actor(const Population *population)
{
    return population->agents.count < population->agents.capacity;
}

// Takes an actor out of the population altogether, as when a raider leaves the tower, so that its
// room is free for another. Whatever still names it, an enemy's target or a projectile's shooter,
// finds no one.
void
population_remove_actor(Population *population,
                        const s32 actor_id)
{
    Agent *agent = agent_list_find(&population->agents, actor_id);

    if (agent != NULL)
    {
        agent_list_remove(&population->agents, agent);
    }
}

// Starts the stream of one actor's own draw of something: seeded with a seed and the actor's key,
// spread over the seeds by a large odd factor.
static void
population_seed_stream(Random *stream,
                       const u32 seed,
                       const s32 actor_id)
{
    random_seed(stream, seed + (u32)actor_id * 2654435761u);
}

// Gives an actor its gender, keeping each nation's living people about half men and half women: it
// is whichever its nation has fewer of, and when the two are even, a draw from a stream of its own,
// seeded with GENDER_SEED and the actor's key, so that it shifts no other draw. An actor of no
// nation is a draw alone.
void
population_assign_gender(Population *population,
                         Agent *agent)
{
    const NationType nation = agent->nation_type;
    s32 count[GENDER_COUNT] = { 0 };
    Random stream;

    population_seed_stream(&stream, GENDER_SEED, agent->id);

    for (s32 index = 0; index < population->agents.count && nation < NATION_TYPE_COUNT; ++index)
    {
        const Agent *other = &population->agents.agent[index];

        if (
            other != agent &&
            other->nation_type == nation &&
            other->condition == AGENT_CONDITION_ALIVE
        )
        {
            ++count[other->gender];
        }
    }

    if (count[GENDER_MALE] != count[GENDER_FEMALE])
    {
        agent->gender = (u8)(
            count[GENDER_MALE] < count[GENDER_FEMALE]
                ? GENDER_MALE
                : GENDER_FEMALE
        );
        return;
    }

    agent->gender = (u8)random_uniform_s32(&stream, 0, GENDER_COUNT - 1);
}

// Gives an actor of a nation a name of its gender from its nation's list: from a place in the list
// drawn from a stream of its own, seeded with NAME_SEED and the actor's key, so that naming shifts
// no other draw and an actor keeps its name however many others there are, the first name on from
// there of its gender that no living actor of its nation has. An actor of no nation keeps
// ACTOR_NAME_NONE. Its gender is given first.
void
population_name_actor(Population *population,
                      Agent *agent)
{
    const NationType nation = agent->nation_type;

    if (nation >= NATION_TYPE_COUNT)
    {
        agent->name = ACTOR_NAME_NONE;
        return;
    }

    Random stream;
    population_seed_stream(&stream, NAME_SEED, agent->id);

    const s32 count = NATION_PERSONAL_NAME_COUNT[nation];
    const s32 start = random_uniform_s32(&stream, 0, count - 1);
    s32 fallback = INDEX_NONE;

    for (s32 step = 0; step < count; ++step)
    {
        const s32 name = (start + step) % count;
        int is_taken = false;

        if (NATION_PERSONAL_NAME_GENDER[nation][name] != agent->gender)
        {
            continue;
        }

        fallback = fallback == INDEX_NONE ? name : fallback;

        for (s32 index = 0; index < population->agents.count && !is_taken; ++index)
        {
            const Agent *other = &population->agents.agent[index];

            is_taken = other != agent && other->nation_type == nation &&
                other->condition == AGENT_CONDITION_ALIVE && other->name == (u16)name;
        }

        if (!is_taken)
        {
            agent->name = (u16)name;
            return;
        }
    }

    // Every name of its gender is taken: it shares the first one.
    agent->name = fallback == INDEX_NONE ? ACTOR_NAME_NONE : (u16)fallback;
}

// Adds an agent of a nation, a man or a woman as keeps its nation about even, named from its
// nation's list, with no class yet and wearing a personal shield.
Agent *
population_spawn_agent(Population *population,
                       const NationType nation_type,
                       const Vec3 position,
                       const f32 yaw)
{
    AgentRecord record;

    record.role = AGENT_ROLE_MEMBER;
    record.nation_type = nation_type;
    record.move_speed = ACTOR_DEFAULT_MOVE_SPEED;
    record.turn_speed = ACTOR_DEFAULT_TURN_SPEED;
    record.position = position;
    record.position_target = record.position;
    record.rotation_target = vec3_make(0.0f, 0.0f, yaw);
    record.movement_yaw = yaw;
    record.velocity = vec3_make(0.0f, 0.0f, 0.0f);
    record.collision_enabled = true;
    record.collider_radius = vec3_make(
        LIFE_ADULT_RADIUS,
        LIFE_ADULT_RADIUS,
        LIFE_ADULT_HALF_HEIGHT
    );
    record.is_grounded = false;

    Agent *agent = agent_list_add(&population->agents, &record);

    population_assign_gender(population, agent);
    population_name_actor(population, agent);

    equipment_wear(agent, combat_make_shield(COMBAT_TRIBAL_LEVEL));

    return agent;
}

// Inserts the agents of every nation at random cells around the nation's home, facing random
// headings, each wearing a personal shield.
static void
population_init_agents(Population *population)
{
    for (s32 nation_row = 0; nation_row < NATION_TYPE_COUNT; ++nation_row)
    {
        const NationType nation_type = NATION_SPAWN_ORDER[nation_row];
        const IVec3 home = nation_get_home(nation_type);

        for (s32 agent_index = 0; agent_index < INITIAL_POPULATION_SIZE; ++agent_index)
        {
            IVec3 position;
            position.x = home.x - 6 + random_uniform_s32(&population->random, 0, 11);
            position.y = home.y - 6 + random_uniform_s32(&population->random, 0, 11);
            position.z = home.z;

            IVec3 rotation;
            rotation.x = 0;
            rotation.y = 0;
            rotation.z = random_uniform_s32(&population->random, 0, 360);

            const Vec3 rotation_degrees = vec3_from_ivec3(rotation);
            const Agent *agent = population_spawn_agent(
                population,
                nation_type,
                vec3_from_ivec3(position),
                rotation_degrees.z
            );

            LOG_INFO(
                "Generated %s agent, ID: %i, at (%.1f %.1f %.1f)",
                NATION_TYPE_NAME[nation_type],
                (int)agent->id,
                (double)agent->position.x,
                (double)agent->position.y,
                (double)agent->position.z
            );
        }
    }
}

// Takes the population's one block of POPULATION_MEMORY_BYTES and sets up every table of the
// population from it, empty, each with the room it will ever need. population_init starts with it;
// a test that puts its own actors in place calls it alone.
void
population_init_tables(Population *population)
{
    MemoryArena *memory = &population->memory;

    memory_arena_init(memory, "population", POPULATION_MEMORY_BYTES);

    agent_list_init(&population->agents, memory, AGENT_CAPACITY);
    actor_grid_init(&population->actor_grid, memory, AGENT_CAPACITY);
    structure_list_init(
        &population->structures, memory, STRUCTURE_CAPACITY, STRUCTURE_SLICE_CAPACITY
    );
    structure_grid_init(&population->structure_grid, memory, STRUCTURE_CAPACITY);
    navigation_search_init(&population->search, memory, LINK_CAPACITY);
}

// Spawns the initial population: INITIAL_POPULATION_SIZE agents around each nation's home, in
// NATION_SPAWN_ORDER order, then every nation's judge at its home, everyone in a personal shield.
// Every judge rules for itself, and judge_id is AGENT_ID_NONE, until the player chooses a tribe
// with population_choose_nation. It also sets up each nation's ship, store, lowest floor, first
// focus and the projects that lets it build, stability, devotion and count of agents, and gives
// everyone an age (life_init_age). The raiders come with the first simulation step (see
// raider_update). Deterministic: the result depends only on POPULATION_SEED.
void
population_init(Population *population)
{
    MemoryArena *memory = &population->memory;

    population_init_tables(population);

    random_seed(&population->random, POPULATION_SEED);
    random_seed(&population->hostile_random, HOSTILE_SEED);
    random_seed(&population->life_random, LIFE_SEED);
    population->raiders_are_enabled = 1;

    // No one is the player's judge until the player chooses a tribe.
    population->judge_id = AGENT_ID_NONE;

    population_init_agents(population);
    population_init_nation_judges(population);
    trade_init_ships(population);
    population_init_specializations(population);

    // Everyone at the start was born before it: agents in their twenties, judges in
    // their early forties.
    {
        Clock start;

        clock_init(&start);

        for (s32 index = 0; index < population->agents.count; ++index)
        {
            life_init_age(
                population,
                &population->agents.agent[index],
                (s64)clock_get_world_seconds(&start)
            );
        }
    }

    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        population->nation_judge_is_ai[row] = 1;
        population->nation_scavenge_floor[row] = JUDGE_TEMPERAMENT_TABLE[row].first_floor;
        population->nation_focus[row] = JUDGE_TEMPERAMENT_TABLE[row].first_focus;
        population->nation_structure_limit[row] =
            FOCUS_TABLE[population->nation_focus[row]].structure_limit;
        population->nation_stability[row] = STABILITY_START;
        population->nation_devotion[row] = DEVOTION_START;
        population->nation_rations[row] = NATION_RATIONS_START;
        population->nation_water[row] = NATION_WATER_START;
        population->nation_insignia_block[row] = design_get_generation_block(
            DESIGN_TARGET_INSIGNIA,
            (NationType)row,
            0
        );
        population->nation_corner_post_block[row] = design_get_generation_block(
            DESIGN_TARGET_CORNER_POST,
            (NationType)row,
            0
        );
    }

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        if (agent->role == AGENT_ROLE_MEMBER)
        {
            ++population->nation_agent_count[agent->nation_type];
        }
    }

    LOG_INFO(
        "POPULATION INIT: %.1f MB of %.1f MB",
        (double)memory->used / (1024.0 * 1024.0),
        (double)memory->capacity / (1024.0 * 1024.0)
    );
}

// Tests whether a step is one of an actor's decision steps: every DECISION_STEPS, on a step set by
// its key, so that the actors' decisions are spread evenly across the steps.
int
population_is_deciding(const u64 step,
                       const s32 actor_id)
{
    return (step + (u64)actor_id) % (u64)DECISION_STEPS == 0;
}

// Gives the player a tribe: its judge becomes the one the player embodies and stops ruling for
// itself, and its agents start scavenging from the floor a player's tribe starts at.
void
population_choose_nation(Population *population,
                         const NationType nation)
{
    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        if (agent->role == AGENT_ROLE_JUDGE && agent->nation_type == nation)
        {
            population->judge_id = agent->id;
            break;
        }
    }

    assert(population->judge_id != AGENT_ID_NONE);

    population->nation_judge_is_ai[nation] = 0;
    population->nation_scavenge_floor[nation] = ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE;
}

// Releases every table of the population, returning its block.
void
population_quit(Population *population)
{
    memory_arena_quit(&population->memory);

    memset(population, 0, sizeof(*population));

    population->judge_id = AGENT_ID_NONE;
}
