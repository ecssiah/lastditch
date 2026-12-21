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

// ----------------------------------------------------------------------------
// Constants: population roles
// Purpose:   Choices private to spawning.
// ----------------------------------------------------------------------------
// Height above a nation's home at which its judge starts falling.
#define POPULATION_JUDGE_DROP 1

const ItemType SPECIALIZATION_HAT[SPECIALIZATION_COUNT] =
{
    ITEM_TYPE_MILITARY_CAP,
    ITEM_TYPE_HEAD_WRAP,
    ITEM_TYPE_MERCHANT_CAP
};

// Documented in src/app/population.h.
void
population_set_specialization(Population *population,
                              const s32 actor_row,
                              const SpecializationType specialization)
{
    ActorTable *actor = &population->actor;
    EquipmentTable *equipment = &population->equipment;
    const s32 equipment_row = equipment_table_find_row(equipment, actor->actor_id[actor_row]);
    const int was_military = actor->specialization[actor_row] == (u8)SPECIALIZATION_MILITARY;

    actor->specialization[actor_row] = (u8)specialization;

    if (equipment_row == TABLE_ROW_NONE)
    {
        return;
    }

    const Item *worn = equipment_table_get_worn(equipment, equipment_row, EQUIPMENT_SLOT_HEAD);

    for (s32 kind = 0; kind < SPECIALIZATION_COUNT && worn != NULL; ++kind)
    {
        if (worn->type == SPECIALIZATION_HAT[kind])
        {
            equipment_table_take_off(equipment, equipment_row, EQUIPMENT_SLOT_HEAD);
            worn = NULL;
        }
    }

    if (specialization < SPECIALIZATION_COUNT)
    {
        equipment_table_wear(
            equipment,
            equipment_row,
            item_make(SPECIALIZATION_HAT[specialization], 1.0f, 1.0f)
        );
    }

    // A soldier is issued a firearm, if its hands are free, and hands it back when it
    // is a soldier no longer.
    const Item *held = equipment_table_get_worn(equipment, equipment_row, EQUIPMENT_SLOT_HAND);

    if (specialization == SPECIALIZATION_MILITARY && held == NULL)
    {
        equipment_table_wear(equipment, equipment_row, combat_make_firearm(COMBAT_TRIBAL_LEVEL));
    }
    else if (
        specialization != SPECIALIZATION_MILITARY &&
        was_military &&
        held != NULL &&
        held->type == ITEM_TYPE_FIREARM
    )
    {
        equipment_table_take_off(equipment, equipment_row, EQUIPMENT_SLOT_HAND);
    }
}

// ----------------------------------------------------------------------------
// Function: population_init_judge
// Purpose:  Inserts a judge above the roof, named from its nation's list, wearing the
//           crown of its nation and a personal shield.
// Params:   population  - population to extend
//           nation_type - nation the judge rules
//           position    - where the judge starts
//           yaw         - heading of the judge, in degrees
// Returns:  The key of the judge.
// Reads:    NATION_TYPE_NAME
// Writes:   population.actor, population.inventory, population.equipment
// ----------------------------------------------------------------------------
static s32
population_init_judge(Population *population,
                      const NationType nation_type,
                      const Vec3 position,
                      const f32 yaw)
{
    ActorRecord judge;
    judge.actor_id = sequence_next(&population->actor.id_sequence);
    judge.actor_type = ACTOR_TYPE_JUDGE;
    judge.nation_type = nation_type;
    judge.move_speed = JUDGE_DEFAULT_MOVE_SPEED;
    judge.turn_speed = JUDGE_DEFAULT_TURN_SPEED;
    judge.position = position;
    judge.position_target = judge.position;
    judge.rotation_target = vec3_make(0.0f, 0.0f, yaw);
    judge.movement_yaw = yaw;
    judge.velocity = vec3_make(0.0f, 0.0f, 0.0f);
    judge.collision_enabled = true;
    judge.collider_radius = vec3_make(0.30f, 0.30f, 0.90f);
    judge.is_grounded = false;

    const s32 row = actor_table_insert(&population->actor, &judge);

    population_assign_gender(population, row);
    population_name_actor(population, row);

    inventory_table_insert(&population->inventory, judge.actor_id);

    s32 equipment_row = equipment_table_insert(&population->equipment, judge.actor_id);
    equipment_table_wear(
        &population->equipment,
        equipment_row,
        item_make_judge_crown(judge.nation_type)
    );
    equipment_table_wear(
        &population->equipment,
        equipment_row,
        combat_make_shield(COMBAT_TRIBAL_LEVEL)
    );

    LOG_INFO(
        "Generated %s judge, ID: %i, at (%.1f %.1f %.1f)",
        NATION_TYPE_NAME[judge.nation_type],
        (int)judge.actor_id,
        (double)judge.position.x,
        (double)judge.position.y,
        (double)judge.position.z
    );

    return judge.actor_id;
}

// ----------------------------------------------------------------------------
// Function: population_init_nation_judges
// Purpose:  Inserts the judge of every nation, at its nation's home and facing the
//           tower. Home is never a stash spot, so no pile buries a judge there.
//           Judges have no tasks, so they stand still until the player takes one.
// Params:   population - population to extend
// Returns:  nothing
// Reads:    NATION_SPAWN_ORDER, NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   population.actor, population.inventory, population.equipment
// Notes:    Runs after the agents and draws no random numbers, so the agents' keys
//           and positions do not depend on it.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: population_init_specializations
// Purpose:  Gives each nation's agents the split its judge's first focus aims for,
//           in key order. The player's judge starts from the same table and can change
//           it from the menu.
// Params:   population - population to edit; its agents are already in place
// Returns:  nothing
// Reads:    JUDGE_TEMPERAMENT_TABLE, FOCUS_TABLE, actor.actor_type, actor.nation_type
// Writes:   actor.specialization, population.equipment: each agent's hat
// ----------------------------------------------------------------------------
static void
population_init_specializations(Population *population)
{
    ActorTable *actor = &population->actor;
    s32 given[NATION_TYPE_COUNT] = { 0 };

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (actor->actor_type[row] != ACTOR_TYPE_AGENT)
        {
            continue;
        }

        const NationType nation = actor->nation_type[row];
        s32 first = given[nation]++;

        for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
        {
            const s32 count =
                FOCUS_TABLE[JUDGE_TEMPERAMENT_TABLE[nation].first_focus].specialization_count[kind];

            if (first < count)
            {
                population_set_specialization(population, row, (SpecializationType)kind);
                break;
            }

            first -= count;
        }
    }
}

// Documented in src/app/population.h.
int
population_has_room_for_actor(const Population *population)
{
    return population->actor.row_count < population->actor.row_capacity;
}

// Documented in src/app/population.h.
void
population_remove_actor(Population *population,
                        const s32 actor_id)
{
    const s32 actor_row = actor_table_find_row(&population->actor, actor_id);
    const s32 task_row = task_table_find_row(&population->tasks, actor_id);
    const s32 path_row = path_table_find_row(&population->path, actor_id);
    const s32 inventory_row = inventory_table_find_row(&population->inventory, actor_id);
    const s32 equipment_row = equipment_table_find_row(&population->equipment, actor_id);
    const s32 need_row = need_table_find_row(&population->need, actor_id);

    if (task_row != TABLE_ROW_NONE)
    {
        task_table_delete_row(&population->tasks, task_row);
    }

    if (path_row != TABLE_ROW_NONE)
    {
        path_table_delete_row(&population->path, path_row);
    }

    if (inventory_row != TABLE_ROW_NONE)
    {
        inventory_table_delete_row(&population->inventory, inventory_row);
    }

    if (equipment_row != TABLE_ROW_NONE)
    {
        equipment_table_delete_row(&population->equipment, equipment_row);
    }

    if (need_row != TABLE_ROW_NONE)
    {
        need_table_delete_row(&population->need, need_row);
    }

    if (actor_row != TABLE_ROW_NONE)
    {
        actor_table_delete_row(&population->actor, actor_row);
    }
}

// ----------------------------------------------------------------------------
// Function: population_seed_stream
// Purpose:  Starts the stream of one actor's own draw of something: seeded with a
//           seed and the actor's key, spread over the seeds by a large odd factor.
// Params:   stream   - stream to start
//           seed     - seed of what is drawn
//           actor_id - key of the actor
// Returns:  nothing
// Reads:    arguments only
// Writes:   stream
// ----------------------------------------------------------------------------
static void
population_seed_stream(Random *stream,
                       const u32 seed,
                       const s32 actor_id)
{
    random_seed(stream, seed + (u32)actor_id * 2654435761u);
}

// Documented in src/app/population.h.
void
population_assign_gender(Population *population,
                         const s32 row)
{
    ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[row];
    s32 count[GENDER_COUNT] = { 0 };
    Random stream;

    population_seed_stream(&stream, GENDER_SEED, actor->actor_id[row]);

    for (s32 other = 0; other < actor->row_count && nation < NATION_TYPE_COUNT; ++other)
    {
        if (
            other != row &&
            actor->nation_type[other] == nation &&
            actor->condition[other] == ACTOR_CONDITION_ALIVE
        )
        {
            ++count[actor->gender[other]];
        }
    }

    if (count[GENDER_MALE] != count[GENDER_FEMALE])
    {
        actor->gender[row] = (u8)(
            count[GENDER_MALE] < count[GENDER_FEMALE]
                ? GENDER_MALE
                : GENDER_FEMALE
        );
        return;
    }

    actor->gender[row] = (u8)random_uniform_s32(&stream, 0, GENDER_COUNT - 1);
}

// Documented in src/app/population.h.
void
population_name_actor(Population *population,
                      const s32 row)
{
    ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[row];

    if (nation >= NATION_TYPE_COUNT)
    {
        actor->name[row] = ACTOR_NAME_NONE;
        return;
    }

    Random stream;
    population_seed_stream(&stream, NAME_SEED, actor->actor_id[row]);

    const s32 count = NATION_PERSONAL_NAME_COUNT[nation];
    const s32 start = random_uniform_s32(&stream, 0, count - 1);
    s32 fallback = TABLE_ROW_NONE;

    for (s32 step = 0; step < count; ++step)
    {
        const s32 name = (start + step) % count;
        int is_taken = false;

        if (NATION_PERSONAL_NAME_GENDER[nation][name] != actor->gender[row])
        {
            continue;
        }

        fallback = fallback == TABLE_ROW_NONE ? name : fallback;

        for (s32 other = 0; other < actor->row_count && !is_taken; ++other)
        {
            is_taken = other != row && actor->nation_type[other] == nation &&
                actor->condition[other] == ACTOR_CONDITION_ALIVE && actor->name[other] == (u16)name;
        }

        if (!is_taken)
        {
            actor->name[row] = (u16)name;
            return;
        }
    }

    // Every name of its gender is taken: it shares the first one.
    actor->name[row] = fallback == TABLE_ROW_NONE ? ACTOR_NAME_NONE : (u16)fallback;
}

// Documented in src/app/population.h.
s32
population_spawn_agent(Population *population,
                       const NationType nation_type,
                       const Vec3 position,
                       const f32 yaw)
{
    ActorRecord agent;

    agent.actor_id = sequence_next(&population->actor.id_sequence);
    agent.actor_type = ACTOR_TYPE_AGENT;
    agent.nation_type = nation_type;
    agent.move_speed = ACTOR_DEFAULT_MOVE_SPEED;
    agent.turn_speed = ACTOR_DEFAULT_TURN_SPEED;
    agent.position = position;
    agent.position_target = agent.position;
    agent.rotation_target = vec3_make(0.0f, 0.0f, yaw);
    agent.movement_yaw = yaw;
    agent.velocity = vec3_make(0.0f, 0.0f, 0.0f);
    agent.collision_enabled = true;
    agent.collider_radius = vec3_make(LIFE_ADULT_RADIUS, LIFE_ADULT_RADIUS, LIFE_ADULT_HALF_HEIGHT);
    agent.is_grounded = false;

    const s32 row = actor_table_insert(&population->actor, &agent);

    population_assign_gender(population, row);
    population_name_actor(population, row);
    task_table_insert(&population->tasks, agent.actor_id);
    path_table_insert(&population->path, agent.actor_id);
    inventory_table_insert(&population->inventory, agent.actor_id);
    need_table_insert(&population->need, agent.actor_id);

    const s32 equipment_row = equipment_table_insert(&population->equipment, agent.actor_id);

    equipment_table_wear(
        &population->equipment,
        equipment_row,
        combat_make_shield(COMBAT_TRIBAL_LEVEL)
    );

    return row;
}

// ----------------------------------------------------------------------------
// Function: population_init_agents
// Purpose:  Inserts the agents of every nation at random cells around the
//           nation's home, facing random headings, each wearing a personal shield,
//           and registers each in
//           the task, path, inventory and equipment tables.
// Params:   population - population to extend
// Returns:  nothing
// Reads:    NATION_SPAWN_ORDER, NATION_DIRECTION, NATION_TYPE_NAME
// Writes:   population.actor, population.tasks, population.path,
//           population.inventory, population.equipment, population.random
// ----------------------------------------------------------------------------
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
            const s32 row = population_spawn_agent(
                population,
                nation_type,
                vec3_from_ivec3(position),
                rotation_degrees.z
            );
            const s32 actor_id = population->actor.actor_id[row];

            LOG_INFO(
                "Generated %s agent, ID: %i, at (%.1f %.1f %.1f)",
                NATION_TYPE_NAME[nation_type],
                (int)actor_id,
                (double)population->actor.position[AXIS_X][row],
                (double)population->actor.position[AXIS_Y][row],
                (double)population->actor.position[AXIS_Z][row]
            );
        }
    }
}

// Documented in src/app/population.h.
void
population_init_tables(Population *population)
{
    MemoryArena *memory = &population->memory;

    memory_arena_init(memory, "population", POPULATION_MEMORY_BYTES);

    actor_table_init(&population->actor, memory, ACTOR_CAPACITY);
    actor_grid_init(&population->actor_grid, memory, ACTOR_CAPACITY);
    task_table_init(&population->tasks, memory, ACTOR_CAPACITY);
    path_table_init(&population->path, memory, ACTOR_CAPACITY);
    inventory_table_init(&population->inventory, memory, ACTOR_CAPACITY);
    equipment_table_init(&population->equipment, memory, ACTOR_CAPACITY);
    need_table_init(&population->need, memory, ACTOR_CAPACITY);
    ship_table_init(&population->ship, memory, NATION_TYPE_COUNT);
    structure_table_init(&population->structure, memory, STRUCTURE_CAPACITY);
    structure_slice_table_init(&population->structure_slice, memory, STRUCTURE_SLICE_CAPACITY);
    structure_grid_init(&population->structure_grid, memory, STRUCTURE_CAPACITY);
    navigation_search_init(&population->search, memory, LINK_CAPACITY);
}

// Documented in src/app/population.h.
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
    population->judge_id = TABLE_KEY_NONE;

    population_init_agents(population);
    population_init_nation_judges(population);
    trade_init_ships(population);
    population_init_specializations(population);

    // Everyone at the start was born before it: agents in their twenties, judges in
    // their early forties.
    {
        Clock start;

        clock_init(&start);

        for (s32 row = 0; row < population->actor.row_count; ++row)
        {
            life_init_age(population, row, (s64)clock_get_world_seconds(&start));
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

    for (s32 row = 0; row < population->actor.row_count; ++row)
    {
        if (population->actor.actor_type[row] == ACTOR_TYPE_AGENT)
        {
            ++population->nation_agent_count[population->actor.nation_type[row]];
        }
    }

    LOG_INFO(
        "POPULATION INIT: %.1f MB of %.1f MB",
        (double)memory->used / (1024.0 * 1024.0),
        (double)memory->capacity / (1024.0 * 1024.0)
    );
}

// Documented in src/app/population.h.
int
population_is_deciding(const u64 step,
                       const s32 actor_id)
{
    return (step + (u64)actor_id) % (u64)DECISION_STEPS == 0;
}

// Documented in src/app/population.h.
void
population_choose_nation(Population *population,
                         const NationType nation)
{
    const ActorTable *actor = &population->actor;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (actor->actor_type[row] == ACTOR_TYPE_JUDGE && actor->nation_type[row] == nation)
        {
            population->judge_id = actor->actor_id[row];
            break;
        }
    }

    assert(population->judge_id != TABLE_KEY_NONE);

    population->nation_judge_is_ai[nation] = 0;
    population->nation_scavenge_floor[nation] = ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE;
}

// Documented in src/app/population.h.
void
population_quit(Population *population)
{
    memory_arena_quit(&population->memory);

    memset(population, 0, sizeof(*population));

    population->judge_id = TABLE_KEY_NONE;
}
