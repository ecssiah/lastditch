// ============================================================================
// File:    src/app/collect.c
// Layer:   app
// Purpose: Implementation of the collecting behavior declared in app/collect.h.
// ============================================================================

#include "app/collect.h"

#include "app/item.h"
#include "app/navigation.h"
#include "app/population.h"
#include "app/scavenge.h"
#include "app/world.h"
#include "core/geometry.h"

// ----------------------------------------------------------------------------
// Function: collect_find_visible_item
// Purpose:  Finds the nearest item in an agent's view.
// Params:   world        - the world to look through
//           actor        - actor table to read
//           actor_row    - row of the agent
//           floor_number - floor the agent is on
// Returns:  The row of the item, or TABLE_ROW_NONE when none is in view.
// Reads:    world.item, world.cell.block_type, actor.position, actor.movement_yaw
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
collect_find_visible_item(const World *world,
                          const ActorTable *actor,
                          const s32 actor_row,
                          const s32 floor_number)
{
    const ItemTable *items = &world->item;
    const f32 z = (f32)(world_get_height(floor_number) + 1);
    f32 best = f32_infinity();
    s32 found = TABLE_ROW_NONE;

    for (s32 row = 0; row < items->row_count; ++row)
    {
        const f32 item_x = items->position[AXIS_X][row];
        const f32 item_y = items->position[AXIS_Y][row];
        const f32 dx = item_x - actor->position[AXIS_X][actor_row];
        const f32 dy = item_y - actor->position[AXIS_Y][actor_row];
        const f32 distance = dx * dx + dy * dy;

        if (items->position[AXIS_Z][row] == z &&
            distance < best &&
            world_is_standable(world, (s32)f32_floor(item_x), (s32)f32_floor(item_y), floor_number) &&
            scavenge_can_see(world, actor, actor_row, floor_number, item_x, item_y))
        {
            best = distance;
            found = row;
        }
    }

    return found;
}

// Documented in src/app/collect.h.
void
collect_plan(Population *population,
             const s32 row,
             const s32 actor_row)
{
    const s32 actor_floor = world_get_floor((s32)f32_floor(population->actor.position[AXIS_Z][actor_row]));

    if (actor_floor != ROOF_FLOOR_NUMBER)
    {
        task_table_append(&population->tasks, row, TASK_TYPE_WALK, ELEVATOR_LINK_X, ELEVATOR_LINK_Y - 1, ROOF_FLOOR_NUMBER, 0);
    }

    task_table_append(&population->tasks, row, TASK_TYPE_SEARCH_ITEM, 0, 0, ROOF_FLOOR_NUMBER, 0);
}

// Documented in src/app/collect.h.
TaskStatus
collect_update_search(World *world,
                      Population *population,
                      const s32 row,
                      const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    const ActorTable *actor = &population->actor;
    const s32 offset = row * TASK_CAPACITY;
    const s32 actor_id = tasks->actor_id[row];
    const s32 floor_number = tasks->floor_number[offset];
    const u8 status = population->path.status[path_table_find_row(&population->path, actor_id)];
    const int needs_route = status == PATH_STATUS_IDLE || status == PATH_STATUS_UNREACHABLE;

    if (tasks->counter[offset] > 0)
    {
        --tasks->counter[offset];
    }

    // An agent about to move on always looks first.
    if ((tasks->counter[offset] == 0 || needs_route) && !actor->is_kinematic[actor_row])
    {
        const s32 item_row = collect_find_visible_item(world, actor, actor_row, floor_number);

        tasks->counter[offset] = SCAVENGE_SCAN_STEPS;

        if (item_row != TABLE_ROW_NONE)
        {
            // The search is over: this task becomes going for what it found.
            task_table_pop_front(tasks, row);
            task_table_push_front(
                tasks, row, TASK_TYPE_PICK_UP_ITEM,
                (s32)f32_floor(world->item.position[AXIS_X][item_row]),
                (s32)f32_floor(world->item.position[AXIS_Y][item_row]),
                floor_number, 0
            );

            tasks->item_id[offset] = world->item.item_id[item_row];

            return TASK_STATUS_RUNNING;
        }
    }

    if (needs_route)
    {
        scavenge_search_move(world, population, row, actor_row, 0, 0, SCAVENGE_LIMIT_NONE);
    }

    return TASK_STATUS_RUNNING;
}

// Documented in src/app/collect.h.
TaskStatus
collect_update_pick_up(World *world,
                       Population *population,
                       const s32 row,
                       const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    const s32 offset = row * TASK_CAPACITY;
    const s32 actor_id = tasks->actor_id[row];
    const s32 item_row = item_table_find_row(&world->item, tasks->item_id[offset]);

    // Another agent got there first. Nothing is left to walk to, so the route
    // goes now rather than on arrival.
    if (item_row == TABLE_ROW_NONE)
    {
        const s32 floor_number = tasks->floor_number[offset];

        // Seeing nowhere to go ahead, it stops here and its next search decides.
        if (!scavenge_wander(world, population, actor_id, actor_row, floor_number, 0, 0, SCAVENGE_LIMIT_NONE))
        {
            navigation_request(
                population, actor_id,
                (s32)f32_floor(population->actor.position[AXIS_X][actor_row]),
                (s32)f32_floor(population->actor.position[AXIS_Y][actor_row]),
                floor_number
            );
        }

        return TASK_STATUS_DONE;
    }

    if (tasks->phase[offset] == 0)
    {
        tasks->phase[offset] = 1;

        navigation_request(population, actor_id, tasks->x[offset], tasks->y[offset], tasks->floor_number[offset]);

        return TASK_STATUS_RUNNING;
    }

    u8 status;
    status = population->path.status[path_table_find_row(&population->path, actor_id)];

    if (status == PATH_STATUS_UNREACHABLE)
    {
        return TASK_STATUS_FAILED;
    }

    if (status != PATH_STATUS_IDLE)
    {
        return TASK_STATUS_RUNNING;
    }

    return item_pick_up(&world->item, &population->inventory, inventory_table_find_row(&population->inventory, actor_id), item_row)
        ? TASK_STATUS_DONE
        : TASK_STATUS_FAILED;
}
