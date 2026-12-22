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

#define POPULATION_JUDGE_DROP 1

const ItemType SPECIALIZATION_HAT[SPECIALIZATION_COUNT] =
{
    ITEM_TYPE_MILITARY_CAP,
    ITEM_TYPE_HEAD_WRAP,
    ITEM_TYPE_MERCHANT_CAP
};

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

static s32
population_init_judge(Population *population,
                      const NationType nation_type,
                      const Vec3 position,
                      const f32 yaw)
{
    Agent *judge = agent_list_add(
        &population->agents,
        AGENT_ROLE_JUDGE,
        nation_type,
        position,
        yaw
    );

    judge->move_speed = JUDGE_DEFAULT_MOVE_SPEED;
    judge->turn_speed = JUDGE_DEFAULT_TURN_SPEED;
    judge->collider_radius = vec3_make(0.30f, 0.30f, 0.90f);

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

static void
population_init_nation_judges(Population *population)
{
    for (s32 spawn_index = 0; spawn_index < NATION_TYPE_COUNT; ++spawn_index)
    {
        const NationType nation_type = NATION_SPAWN_ORDER[spawn_index];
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
            const u8 focus = JUDGE_TEMPERAMENT_RECORD[nation].first_focus;
            const s32 count = FOCUS_RECORD[focus].specialization_count[kind];

            if (first < count)
            {
                population_set_specialization(population, agent, (SpecializationType)kind);
                break;
            }

            first -= count;
        }
    }
}

int
population_has_room_for_actor(const Population *population)
{
    return population->agents.count < population->agents.capacity;
}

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

static void
population_seed_stream(Random *stream,
                       const u32 seed,
                       const s32 actor_id)
{
    random_seed(stream, seed + (u32)actor_id * 2654435761u);
}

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

    agent->name = fallback == INDEX_NONE ? ACTOR_NAME_NONE : (u16)fallback;
}

Agent *
population_spawn_agent(Population *population,
                       const NationType nation_type,
                       const Vec3 position,
                       const f32 yaw)
{
    Agent *agent = agent_list_add(
        &population->agents,
        AGENT_ROLE_MEMBER,
        nation_type,
        position,
        yaw
    );

    population_assign_gender(population, agent);
    population_name_actor(population, agent);

    equipment_wear(agent, combat_make_shield(COMBAT_TRIBAL_LEVEL));

    return agent;
}

static void
population_init_agents(Population *population)
{
    for (s32 spawn_index = 0; spawn_index < NATION_TYPE_COUNT; ++spawn_index)
    {
        const NationType nation_type = NATION_SPAWN_ORDER[spawn_index];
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

void
population_init_lists(Population *population)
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

void
population_init(Population *population)
{
    MemoryArena *memory = &population->memory;

    population_init_lists(population);

    random_seed(&population->random, POPULATION_SEED);
    random_seed(&population->hostile_random, HOSTILE_SEED);
    random_seed(&population->life_random, LIFE_SEED);
    population->raiders_are_enabled = 1;

    population->judge_id = AGENT_ID_NONE;

    population_init_agents(population);
    population_init_nation_judges(population);
    trade_init_ships(population);
    population_init_specializations(population);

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

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        population->nation_judge_is_ai[nation] = 1;
        population->nation_scavenge_floor[nation] = JUDGE_TEMPERAMENT_RECORD[nation].first_floor;
        population->nation_focus[nation] = JUDGE_TEMPERAMENT_RECORD[nation].first_focus;
        population->nation_structure_limit[nation] =
            FOCUS_RECORD[population->nation_focus[nation]].structure_limit;
        population->nation_stability[nation] = STABILITY_START;
        population->nation_devotion[nation] = DEVOTION_START;
        population->nation_rations[nation] = NATION_RATIONS_START;
        population->nation_water[nation] = NATION_WATER_START;
        population->nation_insignia_block[nation] = design_get_generation_block(
            DESIGN_TARGET_INSIGNIA,
            (NationType)nation,
            0
        );
        population->nation_corner_post_block[nation] = design_get_generation_block(
            DESIGN_TARGET_CORNER_POST,
            (NationType)nation,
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

int
population_is_deciding(const u64 step,
                       const s32 actor_id)
{
    return (step + (u64)actor_id) % (u64)DECISION_STEPS == 0;
}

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

void
population_quit(Population *population)
{
    memory_arena_quit(&population->memory);

    memset(population, 0, sizeof(*population));

    population->judge_id = AGENT_ID_NONE;
}
