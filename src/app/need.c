// ============================================================================
// File:    src/app/need.c
// Layer:   app
// Purpose: Implementation of the needs of agents declared in app/need.h.
// ============================================================================

#include "app/need.h"

#include <assert.h>
#include <string.h>

#include "app/constants.h"
#include "app/population.h"
#include "app/scavenge.h"
#include "app/survival.h"
#include "app/world.h"

#include "core/geometry.h"

// Finds how strong an agent is, going by its lowest need. It is at full strength until that need
// falls below NEED_WEAK_BELOW, then weakens steadily down to NEED_STRENGTH_MIN when the need runs
// out.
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

// Advances every agent's needs by one simulation step and sets its strength from them.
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

        // The dead need nothing more.
        if (agent->condition != AGENT_CONDITION_ALIVE)
        {
            continue;
        }

        const s32 agent_floor = world_get_floor((s32)f32_floor(agent->position.z));
        f32 energy_change = ACTIVITY_TABLE[agent->activity].energy_per_step;

        agent->food = f32_clamp(agent->food - 1.0f / (f32)NEED_FOOD_EMPTY_STEPS, 0.0f, 1.0f);
        agent->water = f32_clamp(agent->water - 1.0f / (f32)NEED_WATER_EMPTY_STEPS, 0.0f, 1.0f);

        if (energy_change > 0.0f)
        {
            // Nobody rests on the way home, and rest does less on an empty stomach.
            if (agent_floor != ROOF_FLOOR_NUMBER)
            {
                energy_change = 0.0f;
            }
            else if (agent->food <= 0.0f || agent->water <= 0.0f)
            {
                energy_change *= NEED_STARVING_REST_SCALE;
            }
        }

        agent->energy = f32_clamp(agent->energy + energy_change, 0.0f, 1.0f);

        agent->strength = need_get_strength(agent->food, agent->water, agent->energy);
    }
}

// Gives a resting agent the tasks that feed it, if it wants a ration its nation's store has:
// walking beside the storage block and consuming there. Returns true when the tasks were added.
int
need_append_consume_tasks(const World *world,
                          Population *population,
                          Agent *agent)
{
    const NationType nation = agent->nation_type;

    if (!agent_has_needs(agent))
    {
        return false;
    }

    const int wants_food =
        agent->food < NEED_CONSUME_BELOW && population->nation_rations[nation] > 0;
    const int wants_water =
        agent->water < NEED_CONSUME_BELOW && population->nation_water[nation] > 0;

    if (!wants_food && !wants_water)
    {
        return false;
    }

    const IVec3 storage = nation_get_storage_cell(nation);

    s32 beside_x;
    s32 beside_y;

    const int can_scavenge_beside =
        scavenge_find_beside(world,
                             agent,
                             storage.x,
                             storage.y,
                             ROOF_FLOOR_NUMBER,
                             &beside_x,
                             &beside_y);

    if (!can_scavenge_beside)
    {
        return false;
    }

    task_append(agent, TASK_TYPE_WALK, beside_x, beside_y, ROOF_FLOOR_NUMBER, 0);
    task_append(
        agent,
        TASK_TYPE_CONSUME,
        storage.x,
        storage.y,
        ROOF_FLOOR_NUMBER,
        NEED_CONSUME_STEPS
    );

    return true;
}

// Runs one step of consuming at the storage block. After a short while the agent takes one ration
// if it wants food and one water if it wants a drink, as far as the store has them. Returns DONE
// once it has consumed, else RUNNING.
TaskStatus
need_update_consume(World *world,
                    Population *population,
                    Agent *agent)
{
    const NationType nation = agent->nation_type;

    (void)world;

    if (--agent->task[0].counter > 0)
    {
        return TASK_STATUS_RUNNING;
    }

    if (agent->food < NEED_CONSUME_BELOW && population->nation_rations[nation] > 0)
    {
        --population->nation_rations[nation];
        agent->food = f32_clamp(agent->food + NEED_RATION_FOOD, 0.0f, 1.0f);
    }

    if (agent->water < NEED_CONSUME_BELOW && population->nation_water[nation] > 0)
    {
        --population->nation_water[nation];
        agent->water = f32_clamp(agent->water + NEED_WATER_DRINK, 0.0f, 1.0f);
    }

    return TASK_STATUS_DONE;
}
