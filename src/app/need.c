// ============================================================================
// File:    src/app/need.c
// Layer:   app
// Purpose: Implementation of the needs of agents declared in app/need.h.
// ============================================================================

#include "app/need.h"

#include "app/population.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/world.h"
#include "core/geometry.h"

// ----------------------------------------------------------------------------
// Function: need_clamp
// Purpose:  Holds a need to its range.
// Params:   value - the need
// Returns:  The value, from 0.0 to 1.0.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
need_clamp(const f32 value)
{
    return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
}

// Documented in src/app/need.h.
void
need_update(Population *population)
{
    NeedTable *need = &population->need;
    ActorTable *actor = &population->actor;

    for (s32 row = 0; row < need->row_count; ++row)
    {
        const s32 actor_row = actor_table_find_row(actor, need->actor_id[row]);

        // The dead need nothing more.
        if (actor->condition[actor_row] != ACTOR_CONDITION_ALIVE)
        {
            continue;
        }

        const RuleType nation_rule = (RuleType)population->nation_rule[actor->nation_type[actor_row]];
        
        // Only economic agents work under Trade. The others rest, and recover as such.
        const RuleType rule =
            nation_rule == RULE_TRADE && actor->specialization[actor_row] != SPECIALIZATION_ECONOMIC
            ? RULE_REST
            : nation_rule;

        const s32 actor_floor = world_get_floor((s32)f32_floor(actor->position[AXIS_Z][actor_row]));
        f32 energy_change = RULE_TABLE[rule].energy_per_step;

        need->food[row] = need_clamp(need->food[row] - 1.0f / (f32)NEED_FOOD_EMPTY_STEPS);
        need->water[row] = need_clamp(need->water[row] - 1.0f / (f32)NEED_WATER_EMPTY_STEPS);

        if (energy_change > 0.0f)
        {
            // Nobody rests on the way home, and rest does less on an empty stomach.
            if (actor_floor != ROOF_FLOOR_NUMBER)
            {
                energy_change = 0.0f;
            }
            else if (need->food[row] <= 0.0f || need->water[row] <= 0.0f)
            {
                energy_change *= NEED_STARVING_REST_SCALE;
            }
        }

        need->energy[row] = need_clamp(need->energy[row] + energy_change);

        actor->strength[actor_row] =
            need_get_strength(need->food[row], need->water[row], need->energy[row]);
    }
}

// Documented in src/app/need.h.
int
need_append_consume_tasks(const World *world,
                          Population *population,
                          const s32 row,
                          const s32 actor_row)
{
    const NeedTable *need = &population->need;
    const ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];
    const s32 need_row = need_table_find_row(need, actor->actor_id[actor_row]);

    if (need_row == TABLE_ROW_NONE)
    {
        return false;
    }

    const int wants_food =
        need->food[need_row] < NEED_CONSUME_BELOW && population->nation_rations[nation] > 0;
    const int wants_water =
        need->water[need_row] < NEED_CONSUME_BELOW && population->nation_water[nation] > 0;

    if (!wants_food && !wants_water)
    {
        return false;
    }

    const IVec3 storage = nation_get_storage_cell(nation);

    s32 beside_x;
    s32 beside_y;

    const int can_scavenge_beside =
        scavenge_find_beside(world,
                             actor,
                             actor_row,
                             storage.x,
                             storage.y,
                             ROOF_FLOOR_NUMBER,
                             &beside_x,
                             &beside_y);
    
    if (!can_scavenge_beside)
    {
        return false;
    }

    task_table_append(&population->tasks, row, TASK_TYPE_WALK, beside_x, beside_y, ROOF_FLOOR_NUMBER, 0);
    task_table_append(&population->tasks, row, TASK_TYPE_CONSUME, storage.x, storage.y, ROOF_FLOOR_NUMBER, NEED_CONSUME_STEPS);

    return true;
}

// Documented in src/app/need.h.
TaskStatus
need_update_consume(World *world,
                    Population *population,
                    const s32 row,
                    const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    NeedTable *need = &population->need;
    const NationType nation = population->actor.nation_type[actor_row];
    const s32 need_row = need_table_find_row(need, tasks->actor_id[row]);

    (void)world;

    if (--tasks->counter[row * TASK_CAPACITY] > 0)
    {
        return TASK_STATUS_RUNNING;
    }

    if (need->food[need_row] < NEED_CONSUME_BELOW && population->nation_rations[nation] > 0)
    {
        --population->nation_rations[nation];
        need->food[need_row] = need_clamp(need->food[need_row] + NEED_RATION_FOOD);
    }

    if (need->water[need_row] < NEED_CONSUME_BELOW && population->nation_water[nation] > 0)
    {
        --population->nation_water[nation];
        need->water[need_row] = need_clamp(need->water[need_row] + NEED_WATER_DRINK);
    }

    return TASK_STATUS_DONE;
}
