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

// Documented in src/app/need.h.
void
need_table_delete_row(NeedTable *table,
                      const s32 row)
{
    assert(row >= 0 && row < table->row_count);
    column_close_row(table->actor_id, sizeof(s32), table->row_count, row);
    column_close_row(table->food, sizeof(f32), table->row_count, row);
    column_close_row(table->water, sizeof(f32), table->row_count, row);
    column_close_row(table->energy, sizeof(f32), table->row_count, row);

    table->row_count -= 1;
}

// Documented in src/app/need.h.
void
need_table_init(NeedTable *table,
                MemoryArena *arena,
                const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->actor_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->food = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    table->water = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    table->energy = (f32 *)column_reserve(arena, sizeof(f32), capacity);

    table->row_capacity = capacity;
}

// Documented in src/app/need.h.
s32
need_table_insert(NeedTable *table,
                  const s32 actor_id)
{
    const s32 row = table->row_count;

    assert(row == 0 || table->actor_id[row - 1] < actor_id);

    table_require_room("need", row + 1, table->row_capacity);

    table->actor_id[row] = actor_id;
    table->food[row] = 1.0f;
    table->water[row] = 1.0f;
    table->energy[row] = 1.0f;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/need.h.
s32
need_table_find_row(const NeedTable *table,
                    const s32 actor_id)
{
    return key_column_find_row(table->actor_id, table->row_count, actor_id);
}

// Documented in src/app/need.h.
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

        const s32 actor_floor = world_get_floor((s32)f32_floor(actor->position[AXIS_Z][actor_row]));
        f32 energy_change = ACTIVITY_TABLE[actor->activity[actor_row]].energy_per_step;

        need->food[row] = f32_clamp(
            need->food[row] - 1.0f / (f32)NEED_FOOD_EMPTY_STEPS,
            0.0f,
            1.0f
        );
        need->water[row] = f32_clamp(
            need->water[row] - 1.0f / (f32)NEED_WATER_EMPTY_STEPS,
            0.0f,
            1.0f
        );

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

        need->energy[row] = f32_clamp(need->energy[row] + energy_change, 0.0f, 1.0f);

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

    task_table_append(
        &population->tasks,
        row,
        TASK_TYPE_WALK,
        beside_x,
        beside_y,
        ROOF_FLOOR_NUMBER,
        0
    );
    task_table_append(
        &population->tasks,
        row,
        TASK_TYPE_CONSUME,
        storage.x,
        storage.y,
        ROOF_FLOOR_NUMBER,
        NEED_CONSUME_STEPS
    );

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
        need->food[need_row] = f32_clamp(need->food[need_row] + NEED_RATION_FOOD, 0.0f, 1.0f);
    }

    if (need->water[need_row] < NEED_CONSUME_BELOW && population->nation_water[nation] > 0)
    {
        --population->nation_water[nation];
        need->water[need_row] = f32_clamp(need->water[need_row] + NEED_WATER_DRINK, 0.0f, 1.0f);
    }

    return TASK_STATUS_DONE;
}
