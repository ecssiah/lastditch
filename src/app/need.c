#include "app/need.h"

#include <assert.h>
#include <string.h>

#include "app/constants.h"
#include "app/item.h"
#include "app/population.h"
#include "app/survival.h"
#include "app/world.h"

#include "core/geometry.h"

f32
need_get_strength(const f32 food,
                  const f32 water,
                  const f32 energy)
{
    f32 lowest = food < water ? food : water;

    lowest = lowest < energy ? lowest : energy;

    if (lowest >= NEED_WEAK_BELOW)
    {
        return 1.0f;
    }

    lowest = lowest < 0.0f ? 0.0f : lowest;

    return NEED_STRENGTH_MIN + (1.0f - NEED_STRENGTH_MIN) * lowest / NEED_WEAK_BELOW;
}

void
need_update(Population *population)
{
    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];

        if (!agent_has_needs(agent))
        {
            continue;
        }

        if (agent->condition != AGENT_CONDITION_ALIVE)
        {
            continue;
        }

        const s32 agent_floor = world_get_floor((s32)f32_floor(agent->position.z));
        f32 energy_change = ACTIVITY_RECORD[agent->activity].energy_per_step;

        agent->food = f32_clamp(agent->food - 1.0f / (f32)NEED_FOOD_EMPTY_STEPS, 0.0f, 1.0f);
        agent->water = f32_clamp(agent->water - 1.0f / (f32)NEED_WATER_EMPTY_STEPS, 0.0f, 1.0f);

        if (energy_change > 0.0f)
        {
            if (agent_floor != ROOF_FLOOR_NUMBER)
            {
                energy_change = 0.0f;
            }
            else if (agent->food <= 0.0f || agent->water <= 0.0f)
            {
                energy_change *= NEED_STARVING_REST_SCALE;
            }
        }

        if (
            energy_change > 0.0f &&
            agent->task_count > 0 &&
            agent->task[0].type == TASK_TYPE_SLEEP
        )
        {
            energy_change *= BED_REST_SCALE;
        }

        agent->energy = f32_clamp(agent->energy + energy_change, 0.0f, 1.0f);

        agent->strength = need_get_strength(agent->food, agent->water, agent->energy);
    }
}

int
need_wants_to_consume(const Agent *agent)
{
    return (
        (agent->food < NEED_CONSUME_BELOW &&
         inventory_count_type(agent, ITEM_TYPE_RATION) > 0) ||
        (agent->water < NEED_CONSUME_BELOW &&
         inventory_count_type(agent, ITEM_TYPE_WATER) > 0)
    );
}

int
need_append_consume_tasks(Agent *agent)
{
    if (!agent_has_needs(agent) || !need_wants_to_consume(agent))
    {
        return false;
    }

    task_append(
        agent,
        TASK_TYPE_CONSUME,
        (s32)f32_floor(agent->position.x),
        (s32)f32_floor(agent->position.y),
        world_get_floor((s32)f32_floor(agent->position.z)),
        NEED_CONSUME_STEPS
    );

    return true;
}

TaskStatus
need_update_consume(World *world,
                    Population *population,
                    Agent *agent)
{
    (void)world;
    (void)population;

    if (--agent->task[0].counter > 0)
    {
        return TASK_STATUS_RUNNING;
    }

    if (agent->food < NEED_CONSUME_BELOW && inventory_take_one(agent, ITEM_TYPE_RATION))
    {
        agent->food = f32_clamp(agent->food + NEED_RATION_FOOD, 0.0f, 1.0f);
    }

    if (agent->water < NEED_CONSUME_BELOW && inventory_take_one(agent, ITEM_TYPE_WATER))
    {
        agent->water = f32_clamp(agent->water + NEED_WATER_DRINK, 0.0f, 1.0f);
    }

    return TASK_STATUS_DONE;
}

static int
need_is_in_care_of(const Population *population,
                   const Agent *child,
                   const Agent *adult)
{
    if (
        !child->is_child ||
        child->condition != AGENT_CONDITION_ALIVE ||
        child->nation_type != adult->nation_type
    )
    {
        return false;
    }

    const FamilyMember *member = family_tree_find(
        &population->family_tree[child->nation_type],
        child->id);

    if (member == NULL)
    {
        return true;
    }

    if (member->mother_id == adult->id || member->father_id == adult->id)
    {
        return true;
    }

    const Agent *mother = agent_list_find(&population->agents, member->mother_id);
    const Agent *father = agent_list_find(&population->agents, member->father_id);

    return (
        (mother == NULL || mother->condition != AGENT_CONDITION_ALIVE) &&
        (father == NULL || father->condition != AGENT_CONDITION_ALIVE) &&
        (child->household_id == INDEX_NONE || child->household_id == adult->household_id)
    );
}

s32
need_count_children(const Population *population,
                    const Agent *parent)
{
    s32 count = 0;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        count += need_is_in_care_of(population, &population->agents.agent[index], parent);
    }

    return count;
}

static int
need_can_feed(const Agent *adult,
              const Agent *child)
{
    return (
        (child->food < NEED_CONSUME_BELOW &&
         inventory_count_type(adult, ITEM_TYPE_RATION) > 0) ||
        (child->water < NEED_CONSUME_BELOW &&
         inventory_count_type(adult, ITEM_TYPE_WATER) > 0)
    );
}

const Agent *
need_find_hungry_child(const Population *population,
                       const Agent *parent)
{
    if (parent->is_child)
    {
        return NULL;
    }

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *child = &population->agents.agent[index];

        if (need_is_in_care_of(population, child, parent) && need_can_feed(parent, child))
        {
            return child;
        }
    }

    return NULL;
}

void
need_plan_feed(Population *population,
               Agent *agent)
{
    const Agent *child = need_find_hungry_child(population, agent);

    if (child == NULL)
    {
        return;
    }

    const s32 x = (s32)f32_floor(child->position.x);
    const s32 y = (s32)f32_floor(child->position.y);
    const s32 floor_number = world_get_floor((s32)f32_floor(child->position.z));

    task_append(agent, TASK_TYPE_WALK, x, y, floor_number, 0);
    task_append(agent, TASK_TYPE_FEED, child->id, 0, floor_number, NEED_CONSUME_STEPS);
}

TaskStatus
need_update_feed(World *world,
                 Population *population,
                 Agent *agent)
{
    Agent *child = agent_list_find(&population->agents, agent->task[0].x);

    (void)world;

    if (
        child == NULL ||
        child->condition != AGENT_CONDITION_ALIVE ||
        f32_abs(child->position.x - agent->position.x) > FEED_REACH ||
        f32_abs(child->position.y - agent->position.y) > FEED_REACH
    )
    {
        return TASK_STATUS_DONE;
    }

    if (--agent->task[0].counter > 0)
    {
        return TASK_STATUS_RUNNING;
    }

    if (child->food < NEED_CONSUME_BELOW && inventory_take_one(agent, ITEM_TYPE_RATION))
    {
        child->food = f32_clamp(child->food + NEED_RATION_FOOD, 0.0f, 1.0f);
    }

    if (child->water < NEED_CONSUME_BELOW && inventory_take_one(agent, ITEM_TYPE_WATER))
    {
        child->water = f32_clamp(child->water + NEED_WATER_DRINK, 0.0f, 1.0f);
    }

    return TASK_STATUS_DONE;
}
