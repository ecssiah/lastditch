#include "app/population.h"

#include <assert.h>
#include <string.h>

#include "app/clock.h"
#include "app/combat.h"
#include "app/design.h"
#include "app/direction.h"
#include "app/judge.h"
#include "app/life.h"
#include "app/trade.h"
#include "core/geometry.h"
#include "core/log.h"

#define POPULATION_JUDGE_DROP 1

const ItemType CLASS_HAT[CLASS_COUNT] =
{
    ITEM_TYPE_MILITARY_CAP,
    ITEM_TYPE_HEAD_WRAP,
    ITEM_TYPE_MERCHANT_CAP
};

void
population_set_class(Population *population,
                              Agent *agent,
                              const ClassType class_type)
{
    const int was_military = agent->class_type == (u8)CLASS_MILITARY;

    (void)population;

    agent->class_type = (u8)class_type;

    const Item *worn = equipment_get_worn(agent, EQUIPMENT_SLOT_HEAD);

    for (s32 kind = 0; kind < CLASS_COUNT && worn != NULL; ++kind)
    {
        if (worn->type == CLASS_HAT[kind])
        {
            equipment_take_off(agent, EQUIPMENT_SLOT_HEAD);
            worn = NULL;
        }
    }

    if (class_type < CLASS_COUNT)
    {
        equipment_wear(agent, item_make(CLASS_HAT[class_type], 1.0f, 1.0f));
    }

    const Item *held = equipment_get_worn(agent, EQUIPMENT_SLOT_HAND);

    if (class_type == CLASS_MILITARY && held == NULL)
    {
        equipment_wear(agent, combat_make_firearm(COMBAT_TRIBAL_LEVEL));
    }
    else if (
        class_type != CLASS_MILITARY &&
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
    population_join_family_tree(population, judge);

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

int
population_has_room_for_actor(const Population *population,
                              const NationType nation_type)
{
    return (
        population->agents.count < population->agents.capacity &&
        (
            nation_type == NATION_TYPE_NONE ||
            population->family_tree[nation_type].count <
                population->family_tree[nation_type].capacity
        )
    );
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

static u16
population_choose_surname(const Population *population,
                          const Agent *agent)
{
    const FamilyTree *tree = &population->family_tree[agent->nation_type];
    const s32 count = NATION_SURNAME_COUNT[agent->nation_type];
    Random stream;

    population_seed_stream(&stream, SURNAME_SEED, agent->id);

    const s32 start = random_uniform_s32(&stream, 0, count - 1);

    for (s32 step = 0; step < count; ++step)
    {
        const u16 surname = (u16)((start + step) % count);
        int is_taken = false;

        for (s32 index = 0; index < tree->count && !is_taken; ++index)
        {
            is_taken = tree->member[index].surname == surname;
        }

        if (!is_taken)
        {
            return surname;
        }
    }

    return (u16)start;
}

void
population_join_family_tree(Population *population,
                            const Agent *agent)
{
    family_tree_add(
        &population->family_tree[agent->nation_type],
        agent,
        population_choose_surname(population, agent));
}

void
population_write_name(const Population *population,
                      const Agent *agent,
                      char *text,
                      const size_t capacity)
{
    const char *name = nation_get_personal_name(agent->nation_type, agent->name);

    text[0] = '\0';

    if (name == NULL)
    {
        return;
    }

    const FamilyMember *member = family_tree_find(
        &population->family_tree[agent->nation_type],
        agent->id);
    const char *surname = member == NULL
        ? NULL
        : nation_get_surname(agent->nation_type, member->surname);

    SDL_snprintf(
        text,
        capacity,
        "%s%s%s",
        name,
        surname != NULL ? " " : "",
        surname != NULL ? surname : "");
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

s32
population_count_class(const Population *population,
                       const NationType nation,
                       const ClassType class_type)
{
    s32 count = 0;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        count += (
            agent->role == AGENT_ROLE_MEMBER &&
            agent->nation_type == nation &&
            agent->condition == AGENT_CONDITION_ALIVE &&
            agent->class_type == (u8)class_type
        );
    }

    return count;
}

void
population_assign_class(Population *population,
                        Agent *agent)
{
    s32 count[CLASS_COUNT];
    s32 scarce[CLASS_COUNT];
    s32 scarce_count = 0;
    s32 fewest = population->agents.capacity;
    Random stream;

    population_seed_stream(&stream, CLASS_SEED, agent->id);

    for (s32 kind = 0; kind < CLASS_COUNT; ++kind)
    {
        count[kind] = population_count_class(population, agent->nation_type, (ClassType)kind);
        fewest = s32_min(fewest, count[kind]);
    }

    for (s32 kind = 0; kind < CLASS_COUNT; ++kind)
    {
        if (count[kind] == fewest)
        {
            scarce[scarce_count++] = kind;
        }
    }

    const s32 choice = random_uniform_s32(&stream, 0, scarce_count - 1);

    population_set_class(population, agent, (ClassType)scarce[choice]);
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
    population_assign_class(population, agent);
    population_join_family_tree(population, agent);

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
            Agent *agent = population_spawn_agent(
                population,
                nation_type,
                vec3_from_ivec3(position),
                rotation_degrees.z
            );

            inventory_add(
                agent,
                item_make(ITEM_TYPE_RATION, ITEM_AMOUNT_START, ITEM_QUALITY_START));
            inventory_add(
                agent,
                item_make(ITEM_TYPE_WATER, ITEM_AMOUNT_START, ITEM_QUALITY_START));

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
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        family_tree_init(&population->family_tree[nation], memory, FAMILY_TREE_CAPACITY);
    }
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
    population->homes_are_enabled = 1;
    population->immigration_is_enabled = 1;
    random_seed(&population->immigrant_random, IMMIGRANT_SEED);

    population->judge_id = AGENT_ID_NONE;

    population_init_agents(population);
    population_init_nation_judges(population);
    trade_init_ships(population);
    immigration_init_ships(population);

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

        home_update_pairs(population, (s64)clock_get_world_seconds(&start), 0.0f);
    }

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        population->nation_scavenge_floor[nation] = JUDGE_FIRST_SCAVENGE_FLOOR[nation];
        population->nation_structure_limit[nation] = CONSTRUCTION_STRUCTURE_LIMIT;
        population->nation_stability[nation] = STABILITY_START;
        population->nation_devotion[nation] = DEVOTION_START;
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

    population->nation_scavenge_floor[nation] = ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE;
}

void
population_quit(Population *population)
{
    memory_arena_quit(&population->memory);

    memset(population, 0, sizeof(*population));

    population->judge_id = AGENT_ID_NONE;
}
