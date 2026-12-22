#include "app/home.h"

#include <SDL3/SDL_stdinc.h>

#include "app/agent.h"
#include "app/block.h"
#include "app/constants.h"
#include "app/held_block.h"
#include "app/item.h"
#include "app/family_tree.h"
#include "app/life.h"
#include "app/need.h"
#include "app/population.h"
#include "app/salvage.h"
#include "app/scavenge.h"
#include "app/world.h"

static int
home_is_member(const Agent *agent)
{
    return (
        agent->role == AGENT_ROLE_MEMBER &&
        agent->condition == AGENT_CONDITION_ALIVE &&
        agent->nation_type < NATION_TYPE_COUNT
    );
}

s32
home_count_members(const Population *population,
                   const s32 household_id)
{
    s32 count = 0;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        count += home_is_member(agent) && agent->household_id == household_id;
    }

    return count;
}

static s32
home_found(Population *population,
           const NationType nation)
{
    for (s32 index = 0; index < population->household_count; ++index)
    {
        if (
            population->household[index].nation_type == (u8)nation &&
            home_count_members(population, index) == 0
        )
        {
            return index;
        }
    }

    if (population->household_count >= HOUSEHOLD_CAPACITY)
    {
        return INDEX_NONE;
    }

    const s32 index = population->household_count++;
    Household *household = &population->household[index];

    household->nation_type = (u8)nation;
    household->structure_id = INDEX_NONE;
    household->ration_count = 0;
    household->water_count = 0;

    return index;
}

static int
home_is_dependent(const Population *population,
                  const Agent *child,
                  const Agent *parent)
{
    return (
        home_is_member(child) &&
        child->is_child &&
        family_tree_is_child_of(
            &population->family_tree[child->nation_type],
            child->id,
            parent->id)
    );
}

static s32
home_count_moving(const Population *population,
                  const Agent *mover)
{
    s32 moving = 1;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        moving += home_is_dependent(population, &population->agents.agent[index], mover);
    }

    return moving;
}

static int
home_try_move(Population *population,
              Agent *mover,
              const s32 household_id)
{
    if (household_id == INDEX_NONE)
    {
        return false;
    }

    const s32 moving = home_count_moving(population, mover);

    if (home_count_members(population, household_id) + moving > HOUSEHOLD_SIZE_MAX)
    {
        return false;
    }

    mover->household_id = household_id;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *child = &population->agents.agent[index];

        if (home_is_dependent(population, child, mover))
        {
            child->household_id = household_id;
        }
    }

    return true;
}

static void
home_join(Population *population,
          Agent *man,
          Agent *woman)
{
    family_tree_pair(&population->family_tree[man->nation_type], man->id, woman->id);

    if (!population->homes_are_enabled)
    {
        return;
    }

    if (man->household_id != INDEX_NONE && man->household_id == woman->household_id)
    {
        return;
    }

    const int has_only_her_home = (
        home_get_structure(population, woman) != NULL &&
        home_get_structure(population, man) == NULL
    );
    Agent *mover = has_only_her_home ? man : woman;
    Agent *host = has_only_her_home ? woman : man;

    if (
        home_try_move(population, mover, host->household_id) ||
        home_try_move(population, host, mover->household_id) ||
        home_count_moving(population, man) + home_count_moving(population, woman) >
            HOUSEHOLD_SIZE_MAX
    )
    {
        return;
    }

    const s32 household_id = home_found(population, man->nation_type);

    home_try_move(population, man, household_id);
    home_try_move(population, woman, household_id);
}

static int
home_is_grown(const Agent *agent)
{
    return (
        home_is_member(agent) &&
        !agent->is_child &&
        agent->household_id != INDEX_NONE
    );
}

static int
home_has_grown_member(const Population *population,
                      const s32 household_id)
{
    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        if (home_is_grown(agent) && agent->household_id == household_id)
        {
            return true;
        }
    }

    return false;
}

static void
home_take_in_orphan(Population *population,
                    Agent *child)
{
    const FamilyTree *tree = &population->family_tree[child->nation_type];

    for (s32 pass = 0; pass < 2; ++pass)
    {
        for (s32 index = 0; index < population->agents.count; ++index)
        {
            const Agent *adult = &population->agents.agent[index];

            if (
                home_is_grown(adult) &&
                adult->nation_type == child->nation_type &&
                (
                    pass > 0 ||
                    family_tree_get_relation(tree, child->id, adult->id) != KIN_RELATION_NONE
                ) &&
                home_try_move(population, child, adult->household_id)
            )
            {
                return;
            }
        }
    }
}

static void
home_reunite(Population *population,
             Agent *woman)
{
    const FamilyMember *member = family_tree_find(
        &population->family_tree[woman->nation_type],
        woman->id);
    Agent *man = member == NULL
        ? NULL
        : agent_list_find(&population->agents, member->partner_id);

    if (man != NULL && man->condition == AGENT_CONDITION_ALIVE)
    {
        home_join(population, man, woman);
    }
}

static int
home_is_single(const Population *population,
               const Agent *agent,
               const s64 now)
{
    if (
        !home_is_member(agent) ||
        agent->is_child ||
        life_get_age(population, agent, now) < LIFE_FERTILE_AGE_MIN
    )
    {
        return false;
    }

    const FamilyMember *member = family_tree_find(
        &population->family_tree[agent->nation_type],
        agent->id);

    if (member == NULL)
    {
        return false;
    }

    const Agent *partner = agent_list_find(&population->agents, member->partner_id);

    return partner == NULL || partner->condition != AGENT_CONDITION_ALIVE;
}

static int
home_can_pair(const Population *population,
              const Agent *woman,
              const Agent *man,
              const s64 now)
{
    return (
        man->gender == (u8)GENDER_MALE &&
        man->nation_type == woman->nation_type &&
        home_is_single(population, man, now) &&
        SDL_abs(
            life_get_age(population, man, now) - life_get_age(population, woman, now)
        ) <= HOME_PAIR_AGE_GAP_MAX &&
        family_tree_get_relation(
            &population->family_tree[woman->nation_type],
            woman->id,
            man->id) == KIN_RELATION_NONE
    );
}

static Agent *
home_choose_partner(Population *population,
                    const Agent *woman,
                    const s64 now)
{
    s32 count = 0;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        count += home_can_pair(population, woman, &population->agents.agent[index], now);
    }

    if (count == 0)
    {
        return NULL;
    }

    s32 pick = random_uniform_s32(&population->life_random, 0, count - 1);

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *man = &population->agents.agent[index];

        if (home_can_pair(population, woman, man, now) && pick-- == 0)
        {
            return man;
        }
    }

    return NULL;
}

void
home_update_pairs(Population *population,
                  const s64 now,
                  const f32 years)
{
    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *woman = &population->agents.agent[index];

        if (
            woman->gender != (u8)GENDER_FEMALE ||
            !home_is_single(population, woman, now) ||
            random_uniform_f32(&population->life_random, 0.0f, 1.0f) >=
            LIFE_PAIRINGS_PER_YEAR * years
        )
        {
            continue;
        }

        Agent *man = home_choose_partner(population, woman, now);

        if (man != NULL)
        {
            home_join(population, man, woman);
        }
    }

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *woman = &population->agents.agent[index];

        if (
            population->homes_are_enabled &&
            home_is_member(woman) &&
            !woman->is_child &&
            woman->gender == (u8)GENDER_FEMALE
        )
        {
            home_reunite(population, woman);
        }
    }

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];

        if (
            population->homes_are_enabled &&
            home_is_member(agent) &&
            !agent->is_child &&
            agent->household_id == INDEX_NONE
        )
        {
            home_try_move(population, agent, home_found(population, agent->nation_type));
        }
    }

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *child = &population->agents.agent[index];

        if (
            population->homes_are_enabled &&
            home_is_member(child) &&
            child->is_child &&
            !home_has_grown_member(population, child->household_id)
        )
        {
            home_take_in_orphan(population, child);
        }
    }
}

int
home_structure_is_home(const Population *population,
                       const s32 structure_id)
{
    for (s32 index = 0; index < population->household_count; ++index)
    {
        if (population->household[index].structure_id == structure_id)
        {
            return true;
        }
    }

    return false;
}

Structure *
home_get_structure(const Population *population,
                   const Agent *agent)
{
    if (agent->household_id == INDEX_NONE)
    {
        return NULL;
    }

    return structure_list_find(
        &population->structures,
        population->household[agent->household_id].structure_id
    );
}

static int
home_cell_is_clear_of_openings(const Structure *structure,
                               const s32 x,
                               const s32 y)
{
    if (SDL_abs(x - structure->ladder_x) <= 1 && SDL_abs(y - structure->ladder_y) <= 1)
    {
        return false;
    }

    for (s32 door = 0; door < structure->door_count; ++door)
    {
        if (
            SDL_abs(x - structure->door_x[door]) <= HOME_DOOR_CLEARANCE &&
            SDL_abs(y - structure->door_y[door]) <= HOME_DOOR_CLEARANCE
        )
        {
            return false;
        }
    }

    return true;
}

int
home_get_cell(const Structure *structure,
              const s32 slot,
              IVec3 *cell)
{
    const s32 min_x = structure->top_min_x + 1;
    const s32 min_y = structure->top_min_y + 1;
    const s32 max_x = structure->top_max_x - 2;
    const s32 max_y = structure->top_max_y - 2;
    s32 found = 0;

    for (s32 y = min_y; y <= max_y; ++y)
    {
        for (s32 x = min_x; x <= max_x; ++x)
        {
            if (
                (x != min_x && x != max_x && y != min_y && y != max_y) ||
                (x - min_x + y - min_y) % 2 != 0 ||
                !home_cell_is_clear_of_openings(structure, x, y)
            )
            {
                continue;
            }

            if (found++ == slot)
            {
                *cell = ivec3_make(x, y, world_get_height(structure->floor_number) + 1);

                return true;
            }
        }
    }

    return false;
}

s32
home_get_bed_slot(const Population *population,
                  const Agent *agent)
{
    s32 slot = HOME_SLOT_STORAGE + 1;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *other = &population->agents.agent[index];

        slot += (
            home_is_member(other) &&
            other->household_id == agent->household_id &&
            other->id < agent->id
        );
    }

    return slot;
}

static int
home_slot_holds(const World *world,
                const Structure *structure,
                const s32 slot,
                IVec3 *cell)
{
    const BlockType block_type = slot == HOME_SLOT_STORAGE
        ? (BlockType)BLOCK_TYPE_STORAGE
        : (BlockType)BLOCK_TYPE_BED;

    return (
        home_get_cell(structure, slot, cell) &&
        world_get_block_type(world, cell->x, cell->y, cell->z) == block_type
    );
}

int
home_find_bed(const World *world,
              const Population *population,
              const Agent *agent,
              IVec3 *cell)
{
    const Structure *structure = home_get_structure(population, agent);

    return (
        structure != NULL &&
        structure->is_complete &&
        home_slot_holds(world, structure, home_get_bed_slot(population, agent), cell)
    );
}

static s32
home_find_missing_slot(const World *world,
                       const Population *population,
                       const Agent *agent,
                       const Structure *structure)
{
    const s32 slot_count = 1 + s32_min(
        home_count_members(population, agent->household_id),
        HOUSEHOLD_SIZE_MAX);

    for (s32 slot = 0; slot < slot_count; ++slot)
    {
        IVec3 cell;

        if (
            home_get_cell(structure, slot, &cell) &&
            !home_slot_holds(world, structure, slot, &cell)
        )
        {
            return slot;
        }
    }

    return INDEX_NONE;
}

static int
home_is_being_furnished(const Population *population,
                        const Agent *agent)
{
    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *other = &population->agents.agent[index];

        if (other == agent || other->household_id != agent->household_id)
        {
            continue;
        }

        for (s32 task = 0; task < other->task_count; ++task)
        {
            if (other->task[task].type == TASK_TYPE_FURNISH)
            {
                return true;
            }
        }
    }

    return false;
}

static s32
home_get_slot_cost(const s32 slot)
{
    return slot == HOME_SLOT_STORAGE ? HOME_STORAGE_COST : HOME_BED_COST;
}

static s32
home_find_furnishing(const World *world,
                     const Population *population,
                     const Agent *agent)
{
    const Structure *structure = home_get_structure(population, agent);

    if (
        agent->is_child ||
        structure == NULL ||
        !structure->is_complete ||
        home_is_being_furnished(population, agent)
    )
    {
        return INDEX_NONE;
    }

    const s32 slot = home_find_missing_slot(world, population, agent, structure);

    return slot != INDEX_NONE && salvage_get_value(agent) >= home_get_slot_cost(slot)
        ? slot
        : INDEX_NONE;
}

static int
home_wants_pantry(const World *world,
                  const Population *population,
                  const Agent *agent)
{
    const Structure *structure = home_get_structure(population, agent);
    IVec3 cell;

    if (
        agent->is_child ||
        structure == NULL ||
        !home_slot_holds(world, structure, HOME_SLOT_STORAGE, &cell)
    )
    {
        return false;
    }

    const Household *household = &population->household[agent->household_id];
    const s32 wanted = AGENT_PROVISIONS_WANTED + need_count_children(population, agent);
    const s32 rations = inventory_count_type(agent, ITEM_TYPE_RATION);
    const s32 water = inventory_count_type(agent, ITEM_TYPE_WATER);

    return (
        rations > wanted ||
        water > wanted ||
        (rations < wanted && household->ration_count > 0) ||
        (water < wanted && household->water_count > 0)
    );
}

int
home_has_work(const World *world,
              const Population *population,
              const Agent *agent)
{
    return (
        home_wants_pantry(world, population, agent) ||
        home_find_furnishing(world, population, agent) != INDEX_NONE
    );
}

static int
home_append_beside(const World *world,
                   Agent *agent,
                   const IVec3 cell,
                   const TaskType type,
                   const s32 x)
{
    const s32 floor_number = world_get_floor(cell.z);
    s32 beside_x;
    s32 beside_y;

    if (
        !scavenge_find_beside(
            world,
            agent,
            cell.x,
            cell.y,
            floor_number,
            &beside_x,
            &beside_y
        )
    )
    {
        return false;
    }

    task_append(agent, TASK_TYPE_WALK, beside_x, beside_y, floor_number, 0);
    task_append(agent, type, x, 0, floor_number, 0);

    return true;
}

void
home_plan(const World *world,
          const Population *population,
          Agent *agent)
{
    const Structure *structure = home_get_structure(population, agent);
    const s32 slot = home_find_furnishing(world, population, agent);
    IVec3 cell;

    if (
        home_wants_pantry(world, population, agent) &&
        home_get_cell(structure, HOME_SLOT_STORAGE, &cell) &&
        home_append_beside(world, agent, cell, TASK_TYPE_PANTRY, 0)
    )
    {
        return;
    }

    if (
        slot != INDEX_NONE &&
        home_get_cell(structure, slot, &cell) &&
        home_append_beside(world, agent, cell, TASK_TYPE_FURNISH, slot)
    )
    {
        return;
    }

    task_append(agent, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, STASH_WAIT_STEPS);
}

int
home_append_sleep(const World *world,
                  const Population *population,
                  Agent *agent)
{
    IVec3 cell;

    return (
        agent->energy < NEED_REST_UNTIL &&
        home_find_bed(world, population, agent, &cell) &&
        home_append_beside(world, agent, cell, TASK_TYPE_SLEEP, 0)
    );
}

TaskStatus
home_update_furnish(World *world,
                    Population *population,
                    Agent *agent)
{
    const Structure *structure = home_get_structure(population, agent);
    const s32 slot = agent->task[0].x;
    IVec3 cell;

    if (
        structure == NULL ||
        !home_get_cell(structure, slot, &cell) ||
        world_is_solid(world, cell.x, cell.y, cell.z) ||
        salvage_get_value(agent) < home_get_slot_cost(slot)
    )
    {
        return TASK_STATUS_DONE;
    }

    if (++agent->task[0].counter < HOME_FURNISH_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    if (
        !held_block_cell_is_occupied(
            &population->agents,
            &population->actor_grid,
            cell.x,
            cell.y,
            cell.z
        )
    )
    {
        salvage_pay(agent, home_get_slot_cost(slot));
        world_edit_block(
            world,
            cell.x,
            cell.y,
            cell.z,
            slot == HOME_SLOT_STORAGE ? (BlockType)BLOCK_TYPE_STORAGE : (BlockType)BLOCK_TYPE_BED
        );
    }

    return TASK_STATUS_DONE;
}

static void
home_share(Agent *agent,
           const ItemType type,
           const s32 wanted,
           s32 *stored)
{
    while (inventory_count_type(agent, type) > wanted && inventory_take_one(agent, type))
    {
        ++*stored;
    }

    const s32 short_by = wanted - inventory_count_type(agent, type);
    const s32 taken = s32_min(short_by, *stored);

    if (taken > 0)
    {
        Item item = item_make(type, ITEM_AMOUNT_START, ITEM_QUALITY_START);

        item.quantity = taken;

        if (inventory_add(agent, item))
        {
            *stored -= taken;
        }
    }
}

TaskStatus
home_update_pantry(World *world,
                   Population *population,
                   Agent *agent)
{
    if (!home_wants_pantry(world, population, agent))
    {
        return TASK_STATUS_DONE;
    }

    if (++agent->task[0].counter < HOME_PANTRY_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    Household *household = &population->household[agent->household_id];
    const s32 wanted = AGENT_PROVISIONS_WANTED + need_count_children(population, agent);

    home_share(agent, ITEM_TYPE_RATION, wanted, &household->ration_count);
    home_share(agent, ITEM_TYPE_WATER, wanted, &household->water_count);

    return TASK_STATUS_DONE;
}

TaskStatus
home_update_sleep(World *world,
                  Population *population,
                  Agent *agent)
{
    (void)world;
    (void)population;

    if (agent->energy >= 1.0f || (!agent->is_child && need_wants_to_consume(agent)))
    {
        return TASK_STATUS_DONE;
    }

    return TASK_STATUS_RUNNING;
}
