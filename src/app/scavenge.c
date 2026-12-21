// ============================================================================
// File:    src/app/scavenge.c
// Layer:   app
// Purpose: Implementation of the scavenging behavior declared in app/scavenge.h.
// ============================================================================

#include "app/scavenge.h"

#include "app/construction.h"

#include "app/held_block.h"
#include "app/navigation.h"
#include "app/population.h"
#include "app/task.h"
#include "app/trade.h"
#include "app/world.h"
#include "core/geometry.h"

// ----------------------------------------------------------------------------
// Constants: scavenging
// Purpose:   Tuning private to the behavior.
// ----------------------------------------------------------------------------
// Distance between the samples of a line of sight.
#define SCAVENGE_LINE_SAMPLE_STEP 0.25f
// Shortest shot, along its longer axis, that gives an agent somewhere to walk.
#define SCAVENGE_GOAL_DISTANCE_MIN 2
// Distance from the world center of the cell on the main path from where an agent looks
// over its yard.
#define YARD_ENTRANCE_DEPTH 100

// ----------------------------------------------------------------------------
// Function: scavenge_choose_floor
// Purpose:  Chooses the floor an agent scavenges: the one it is on if that is among
//           the floors from the roof down to its nation's lowest, or else one of
//           them drawn twice and the higher kept. The deeper the floor, the more
//           raiders it holds and the stronger they are, so agents keep mostly to the
//           shallower floors and go down to their lowest only now and then.
// Params:   population  - population database
//           nation      - nation of the agent
//           actor_floor - floor the agent is on
// Returns:  The floor number.
// Reads:    population.nation_scavenge_floor
// Writes:   population.random
// ----------------------------------------------------------------------------
static s32
scavenge_choose_floor(Population *population,
                      const NationType nation,
                      const s32 actor_floor)
{
    const s32 lowest = population->nation_scavenge_floor[nation];

    if (actor_floor >= lowest && actor_floor < ROOF_FLOOR_NUMBER)
    {
        return actor_floor;
    }

    const s32 first = random_uniform_s32(&population->random, lowest, ROOF_FLOOR_NUMBER - 1);
    const s32 second = random_uniform_s32(&population->random, lowest, ROOF_FLOOR_NUMBER - 1);

    return s32_max(first, second);
}

// Documented in src/app/scavenge.h.
int
scavenge_line_of_sight(const World *world,
                       const s32 floor_number,
                       const f32 from_x,
                       const f32 from_y,
                       const s32 to_x,
                       const s32 to_y)
{
    const f32 target_x = (f32)to_x + 0.5f;
    const f32 target_y = (f32)to_y + 0.5f;
    const f32 dx = target_x - from_x;
    const f32 dy = target_y - from_y;
    const s32 sample_count = (s32)f32_ceil(
        f32_square_root(dx * dx + dy * dy) / SCAVENGE_LINE_SAMPLE_STEP);
    const s32 z = world_get_height(floor_number) + 1;

    for (s32 sample = 1; sample < sample_count; ++sample)
    {
        const f32 t = (f32)sample / (f32)sample_count;
        const s32 x = (s32)f32_floor(from_x + dx * t);
        const s32 y = (s32)f32_floor(from_y + dy * t);

        if ((x != to_x || y != to_y) && world_is_solid(world, x, y, z))
        {
            return false;
        }
    }

    return true;
}

// Documented in src/app/scavenge.h.
int
scavenge_can_see(const World *world,
                 const ActorTable *actor,
                 const s32 actor_row,
                 const s32 floor_number,
                 const f32 x,
                 const f32 y)
{
    const f32 actor_x = actor->position[AXIS_X][actor_row];
    const f32 actor_y = actor->position[AXIS_Y][actor_row];
    const f32 dx = x - actor_x;
    const f32 dy = y - actor_y;
    const f32 distance = f32_square_root(dx * dx + dy * dy);
    const Vec2 forward = direction_from_angle(actor->movement_yaw[actor_row]);

    if (distance > (f32)SCAVENGE_SIGHT_RADIUS)
    {
        return false;
    }

    // What the agent stands on or against is in view whichever way it faces.
    const f32 view_limit = distance * f32_cos(f32_to_radians(VIEW_HALF_ANGLE));

    if (distance > EPSILON && forward.x * dx + forward.y * dy < view_limit)
    {
        return false;
    }

    return scavenge_line_of_sight(
        world,
        floor_number,
        actor_x,
        actor_y,
        (s32)f32_floor(x),
        (s32)f32_floor(y));
}

// ----------------------------------------------------------------------------
// Function: scavenge_find_visible_resource
// Purpose:  Finds the nearest gatherable block in an agent's view.
// Params:   world        - the world to look through
//           actor        - actor table to read
//           actor_row    - row of the agent
//           floor_number - floor the agent is on
//           found_x      - receives the block's column along X
//           found_y      - receives the block's column along Y
// Returns:  true when a resource is in view.
// Reads:    world.cell.block_type, actor.position, actor.movement_yaw
// Writes:   found_x, found_y
// ----------------------------------------------------------------------------
static int
scavenge_find_visible_resource(const World *world,
                               const ActorTable *actor,
                               const s32 actor_row,
                               const s32 floor_number,
                               s32 *found_x,
                               s32 *found_y)
{
    const f32 x = actor->position[AXIS_X][actor_row];
    const f32 y = actor->position[AXIS_Y][actor_row];
    const s32 center_x = (s32)f32_floor(x);
    const s32 center_y = (s32)f32_floor(y);
    const s32 z = world_get_height(floor_number) + 1;
    f32 best = f32_infinity();

    for (
        s32 cell_y = center_y - SCAVENGE_SIGHT_RADIUS;
        cell_y <= center_y + SCAVENGE_SIGHT_RADIUS;
        ++cell_y)
    {
        for (
            s32 cell_x = center_x - SCAVENGE_SIGHT_RADIUS;
            cell_x <= center_x + SCAVENGE_SIGHT_RADIUS;
            ++cell_x)
        {
            if (world_cell_coordinate_is_valid(cell_x, cell_y, z) &&
                block_get_gather_cost(world_get_block_type(world, cell_x, cell_y, z)) > 0)
            {
                const f32 target_x = (f32)cell_x + 0.5f;
                const f32 target_y = (f32)cell_y + 0.5f;
                const f32 dx = target_x - x;
                const f32 dy = target_y - y;
                const f32 distance = dx * dx + dy * dy;

                if (distance < best &&
                    scavenge_can_see(world, actor, actor_row, floor_number, target_x, target_y))
                {
                    best = distance;
                    *found_x = cell_x;
                    *found_y = cell_y;
                }
            }
        }
    }

    return best < f32_infinity();
}

// Documented in src/app/scavenge.h.
s32
scavenge_find_top_resource(const World *world,
                           const s32 x,
                           const s32 y,
                           const s32 floor_number)
{
    const s32 floor_z = world_get_height(floor_number);

    for (s32 z = floor_z + FLOOR_HEIGHT; z > floor_z; --z)
    {
        if (block_get_gather_cost(world_get_block_type(world, x, y, z)) > 0)
        {
            return z;
        }
    }

    return -1;
}

// Documented in src/app/scavenge.h.
int
scavenge_find_beside(const World *world,
                     const ActorTable *actor,
                     const s32 actor_row,
                     const s32 x,
                     const s32 y,
                     const s32 floor_number,
                     s32 *found_x,
                     s32 *found_y)
{
    f32 best = f32_infinity();

    for (s32 direction = 0; direction < DIRECTION_UP; ++direction)
    {
        const s32 cell_x = x + DIRECTION_NORMAL[direction][AXIS_X];
        const s32 cell_y = y + DIRECTION_NORMAL[direction][AXIS_Y];

        if (world_is_standable(world, cell_x, cell_y, floor_number))
        {
            const f32 dx = (f32)cell_x + 0.5f - actor->position[AXIS_X][actor_row];
            const f32 dy = (f32)cell_y + 0.5f - actor->position[AXIS_Y][actor_row];
            const f32 distance = dx * dx + dy * dy;

            if (distance < best)
            {
                best = distance;
                *found_x = cell_x;
                *found_y = cell_y;
            }
        }
    }

    return best < f32_infinity();
}

// ----------------------------------------------------------------------------
// Function: scavenge_find_stash_height
// Purpose:  Finds where the next item goes on a stash spot.
// Params:   world - the world to read
//           x     - spot along X
//           y     - spot along Y
// Returns:  The height of the first free cell above the roof, or -1 when the
//           pile there has reached STASH_HEIGHT_MAX.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
scavenge_find_stash_height(const World *world,
                           const s32 x,
                           const s32 y)
{
    for (s32 level = 0; level < STASH_HEIGHT_MAX; ++level)
    {
        if (!world_is_solid(world, x, y, ROOF_Z + 1 + level))
        {
            return ROOF_Z + 1 + level;
        }
    }

    return -1;
}

// Documented in src/app/scavenge.h.
int
scavenge_get_stash_spot(const NationType nation_type,
                        const s32 spot,
                        s32 *x,
                        s32 *y)
{
    const s32 row = spot / STASH_COLUMN_COUNT;
    const s32 column = spot % STASH_COLUMN_COUNT;
    const s32 half = STASH_COLUMN_COUNT / 2;
    const s32 depth = YARD_BACK_DEPTH - row * YARD_SPACING;

    // Half the columns lie on one side of the main path, and half on the other.
    const s32 along = column < half
        ? -YARD_PATH_CLEARANCE - 1 - (half - 1 - column) * YARD_SPACING
        : YARD_PATH_CLEARANCE + (column - half) * YARD_SPACING;
    const IBounds2 cell = nation_get_layout_bounds(nation_type, depth, depth + 1, along, along + 1);

    *x = cell.min.x;
    *y = cell.min.y;

    return true;
}

// ----------------------------------------------------------------------------
// Function: scavenge_spot_is_reserved
// Purpose:  Tests whether another agent has chosen a spot to put its block on.
// Params:   population - population database
//           row        - row of the asking agent in the task table
//           x          - spot along X
//           y          - spot along Y
// Returns:  true when another agent's stash task has chosen the spot.
// Reads:    population.tasks
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
scavenge_spot_is_reserved(const Population *population,
                          const s32 row,
                          const s32 x,
                          const s32 y)
{
    const TaskTable *tasks = &population->tasks;

    for (s32 other = 0; other < tasks->row_count; ++other)
    {
        for (s32 index = 0; other != row && index < tasks->task_count[other]; ++index)
        {
            const s32 offset = other * TASK_CAPACITY + index;

            if (tasks->type[offset] == TASK_TYPE_STASH_BLOCK &&
                tasks->phase[offset] != 0 &&
                tasks->x[offset] == x &&
                tasks->y[offset] == y)
            {
                return true;
            }
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: scavenge_choose_stash
// Purpose:  Decides where an agent in its yard places its held block. It
//           looks first for a pile of the same block that it can see and that
//           has room, backmost first, and joins it, and then for any such pile in
//           its yard, which it knows. If there is none it starts a
//           pile on the backmost spot that is empty, that nobody else has chosen
//           and that is not on a crossing between areas.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
//           found_x    - receives the spot along X
//           found_y    - receives the spot along Y
// Returns:  false when there is nowhere to place the block.
// Reads:    actor.held_block, actor.position, world.cell.block_type, world.link,
//           population.tasks
// Writes:   found_x, found_y
// ----------------------------------------------------------------------------
static int
scavenge_choose_stash(const World *world,
                      const Population *population,
                      const s32 row,
                      const s32 actor_row,
                      s32 *found_x,
                      s32 *found_y)
{
    const ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];
    const BlockType held_block = actor->held_block[actor_row];
    const f32 actor_x = actor->position[AXIS_X][actor_row];
    const f32 actor_y = actor->position[AXIS_Y][actor_row];

    // The first pass joins a pile in sight, the second any pile of the block with
    // room, so that piles fill before new ones are started; the third starts one.
    for (s32 pass = 0; pass < 3; ++pass)
    {
        for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
        {
            s32 x;
            s32 y;
            if (!scavenge_get_stash_spot(nation, spot, &x, &y))
            {
                continue;
            }

            int is_empty = !world_is_solid(world, x, y, ROOF_Z + 1);

            if (pass < 2)
            {
                if (is_empty ||
                    world_get_block_type(world, x, y, ROOF_Z + 1) != held_block ||
                    scavenge_find_stash_height(world, x, y) < 0 ||
                    (pass == 0 &&
                     !scavenge_line_of_sight(world, ROOF_FLOOR_NUMBER, actor_x, actor_y, x, y)))
                {
                    continue;
                }
            }
            else if (!is_empty ||
                     scavenge_spot_is_reserved(population, row, x, y) ||
                     world_is_on_crossing(world, x, y, ROOF_FLOOR_NUMBER))
            {
                // A new pile never stands where agents cross between areas, which it
                // could cut off from one another.
                continue;
            }

            *found_x = x;
            *found_y = y;

            return true;
        }
    }

    return false;
}

// Documented in src/app/scavenge.h.
int
scavenge_yard_has_room(const World *world,
                       const NationType nation,
                       const BlockType block_type)
{
    for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
    {
        s32 x;
        s32 y;
        scavenge_get_stash_spot(nation, spot, &x, &y);

        if (!world_is_solid(world, x, y, ROOF_Z + 1))
        {
            if (!world_is_on_crossing(world, x, y, ROOF_FLOOR_NUMBER))
            {
                return true;
            }
        }
        else if (block_type != BLOCK_TYPE_NONE &&
                 world_get_block_type(world, x, y, ROOF_Z + 1) == block_type &&
                 scavenge_find_stash_height(world, x, y) >= 0)
        {
            return true;
        }
    }

    return false;
}

// Documented in src/app/scavenge.h.
int
scavenge_append_stash_tasks(const World *world,
                            Population *population,
                            const s32 row,
                            const s32 actor_row)
{
    if (!scavenge_yard_has_room(
            world,
            population->actor.nation_type[actor_row],
            population->actor.held_block[actor_row]))
    {
        return false;
    }

    const IBounds2 entrance = nation_get_layout_bounds(
        population->actor.nation_type[actor_row],
        YARD_ENTRANCE_DEPTH,
        YARD_ENTRANCE_DEPTH + 1,
        0,
        1
    );

    task_table_append(
        &population->tasks,
        row,
        TASK_TYPE_WALK,
        entrance.min.x,
        entrance.min.y,
        ROOF_FLOOR_NUMBER,
        0);
    task_table_append(&population->tasks, row, TASK_TYPE_STASH_BLOCK, 0, 0, ROOF_FLOOR_NUMBER, 0);

    return true;
}

// Documented in src/app/scavenge.h.
void
scavenge_plan(World *world,
              Population *population,
              const s32 row,
              const s32 actor_row)
{
    const s32 actor_floor = world_get_floor(
        (s32)f32_floor(population->actor.position[AXIS_Z][actor_row]));

    // Plating left over from building goes back to the nation's.
    construction_return_load(population, row, actor_row);

    if (population->actor.held_block[actor_row] != BLOCK_TYPE_NONE)
    {
        // With its hands full and no room at home, an agent waits for room rather
        // than fetch more.
        if (!scavenge_append_stash_tasks(world, population, row, actor_row))
        {
            task_table_append(
                &population->tasks,
                row,
                TASK_TYPE_PAUSE,
                0,
                0,
                ROOF_FLOOR_NUMBER,
                STASH_WAIT_STEPS);
        }

        return;
    }

    if (trade_agent_carries_provisions(population, population->actor.actor_id[actor_row]))
    {
        trade_append_store_tasks(world, population, row, actor_row);
        return;
    }

    s32 floor_number = scavenge_choose_floor(
        population,
        population->actor.nation_type[actor_row],
        actor_floor);

    if (actor_floor != floor_number)
    {
        // The nearest way there, so that agents spread over the access points.
        const IVec2 rim = world_get_elevator_rim(
            world_find_nearest_elevator_access(
                population->actor.position[AXIS_X][actor_row],
                population->actor.position[AXIS_Y][actor_row]));

        task_table_append(&population->tasks, row, TASK_TYPE_WALK, rim.x, rim.y, floor_number, 0);
    }

    task_table_append(&population->tasks, row, TASK_TYPE_SEARCH_RESOURCE, 0, 0, floor_number, 0);
}

// ----------------------------------------------------------------------------
// Function: scavenge_shoot
// Purpose:  Shoots one line of sight along a heading and finds the last cell it
//           reaches that an agent could walk to.
// Params:   world        - the world to look through
//           floor_number - floor of the shot
//           x            - start of the shot along X
//           y            - start of the shot along Y
//           yaw          - heading of the shot, in degrees
//           limit_x      - column along X the shot must stay near
//           limit_y      - column along Y the shot must stay near
//           limit        - farthest from there the shot may go along each axis, or
//                          SCAVENGE_LIMIT_NONE
//           found_x      - receives the cell along X
//           found_y      - receives the cell along Y
// Returns:  false when the shot stopped within SCAVENGE_GOAL_DISTANCE_MIN cells of
//           where it started.
// Reads:    world.cell.block_type, world.area, world.area_floor_index
// Writes:   found_x, found_y
// ----------------------------------------------------------------------------
static int
scavenge_shoot(const World *world,
               const s32 floor_number,
               const f32 x,
               const f32 y,
               const f32 yaw,
               const s32 limit_x,
               const s32 limit_y,
               const s32 limit,
               s32 *found_x,
               s32 *found_y)
{
    const Vec2 direction = direction_from_angle(yaw);
    const s32 start_x = (s32)f32_floor(x);
    const s32 start_y = (s32)f32_floor(y);
    const s32 sample_count = (s32)((f32)SCAVENGE_SIGHT_RADIUS / SCAVENGE_LINE_SAMPLE_STEP);
    s32 last_x = start_x;
    s32 last_y = start_y;

    for (s32 sample = 1; sample <= sample_count; ++sample)
    {
        const f32 distance = (f32)sample * SCAVENGE_LINE_SAMPLE_STEP;
        const s32 cell_x = (s32)f32_floor(x + direction.x * distance);
        const s32 cell_y = (s32)f32_floor(y + direction.y * distance);

        if (cell_x == last_x && cell_y == last_y)
        {
            continue;
        }

        if (limit != SCAVENGE_LIMIT_NONE &&
            (cell_x < limit_x - limit ||
             cell_x > limit_x + limit ||
             cell_y < limit_y - limit ||
             cell_y > limit_y + limit))
        {
            break;
        }

        // A ladder holds an agent up, but it is nowhere to wander to.
        if (!world_is_standable(world, cell_x, cell_y, floor_number) ||
            world_is_ladder(world, cell_x, cell_y, world_get_height(floor_number) + 1) ||
            world_find_area(world, cell_x, cell_y, floor_number) == TABLE_ROW_NONE)
        {
            break;
        }

        last_x = cell_x;
        last_y = cell_y;
    }

    *found_x = last_x;
    *found_y = last_y;

    return (
        last_x <= start_x - SCAVENGE_GOAL_DISTANCE_MIN ||
        last_x >= start_x + SCAVENGE_GOAL_DISTANCE_MIN ||
        last_y <= start_y - SCAVENGE_GOAL_DISTANCE_MIN ||
        last_y >= start_y + SCAVENGE_GOAL_DISTANCE_MIN
    );
}

// Documented in src/app/scavenge.h.
int
scavenge_wander(const World *world,
                Population *population,
                const s32 actor_id,
                const s32 actor_row,
                const s32 floor_number,
                const s32 limit_x,
                const s32 limit_y,
                const s32 limit)
{
    const ActorTable *actor = &population->actor;
    s32 open_count = 0;
    s32 goal_x = 0;
    s32 goal_y = 0;

    for (s32 shot = 0; shot < VIEW_SHOT_COUNT; ++shot)
    {
        const f32 yaw =
            actor->movement_yaw[actor_row] - VIEW_HALF_ANGLE +
            2.0f * VIEW_HALF_ANGLE * (f32)shot / (f32)(VIEW_SHOT_COUNT - 1);

        s32 x;
        s32 y;
        if (scavenge_shoot(
                world,
                floor_number,
                actor->position[AXIS_X][actor_row],
                actor->position[AXIS_Y][actor_row],
                yaw,
                limit_x,
                limit_y,
                limit,
                &x,
                &y))
        {
            ++open_count;

            // Keeping the n-th open shot with probability 1/n gives them all an
            // equal chance.
            if (random_uniform_s32(&population->random, 1, open_count) == 1)
            {
                goal_x = x;
                goal_y = y;
            }
        }
    }

    if (open_count == 0)
    {
        return false;
    }

    navigation_request(population, actor_id, goal_x, goal_y, floor_number);

    return true;
}

// Documented in src/app/scavenge.h.
int
scavenge_search_move(const World *world,
                     Population *population,
                     const s32 row,
                     const s32 actor_row,
                     const s32 limit_x,
                     const s32 limit_y,
                     const s32 limit)
{
    TaskTable *tasks = &population->tasks;
    ActorTable *actor = &population->actor;
    const s32 offset = row * TASK_CAPACITY;
    const s32 floor_number = tasks->floor_number[offset];

    if (tasks->phase[offset] == SEARCH_PHASE_TURNING &&
        f32_abs(angle_get_shortest_delta(
            actor->movement_yaw[actor_row],
            actor->rotation_target[AXIS_Z][actor_row])) > VIEW_TURN_TOLERANCE)
    {
        return false;
    }

    if (scavenge_wander(
            world,
            population,
            tasks->actor_id[row],
            actor_row,
            floor_number,
            limit_x,
            limit_y,
            limit))
    {
        tasks->phase[offset] = SEARCH_PHASE_LOOKING;

        return true;
    }

    if (tasks->phase[offset] == SEARCH_PHASE_LOOKING)
    {
        const f32 yaw = actor->movement_yaw[actor_row] + 180.0f;

        actor->rotation_target[AXIS_Z][actor_row] = yaw >= 360.0f ? yaw - 360.0f : yaw;
        tasks->phase[offset] = SEARCH_PHASE_TURNING;
    }
    else
    {
        // Both ways have been checked: there is nowhere to go for now.
        task_table_pop_front(tasks, row);
        task_table_push_front(tasks, row, TASK_TYPE_IDLE, 0, 0, floor_number, SEARCH_IDLE_STEPS);
    }

    return false;
}

// Documented in src/app/scavenge.h.
TaskStatus
scavenge_update_search(World *world,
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
        tasks->counter[offset] = SCAVENGE_SCAN_STEPS;

        s32 x;
        s32 y;
        s32 beside_x;
        s32 beside_y;
        if (scavenge_find_visible_resource(world, actor, actor_row, floor_number, &x, &y) &&
            scavenge_find_beside(world, actor, actor_row, x, y, floor_number, &beside_x, &beside_y))
        {
            // The search is over: this task becomes the two that act on it.
            task_table_pop_front(tasks, row);
            task_table_push_front(tasks, row, TASK_TYPE_GATHER_BLOCK, x, y, floor_number, 0);
            task_table_push_front(tasks, row, TASK_TYPE_WALK, beside_x, beside_y, floor_number, 0);

            return TASK_STATUS_RUNNING;
        }
    }

    if (needs_route)
    {
        scavenge_search_move(world, population, row, actor_row, 0, 0, SCAVENGE_LIMIT_NONE);
    }

    return TASK_STATUS_RUNNING;
}

// Documented in src/app/scavenge.h.
TaskStatus
scavenge_update_gather(World *world,
                       Population *population,
                       const s32 row,
                       const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    const s32 offset = row * TASK_CAPACITY;
    const s32 x = tasks->x[offset];
    const s32 y = tasks->y[offset];
    const s32 z = scavenge_find_top_resource(world, x, y, tasks->floor_number[offset]);

    // A resource that someone else finished off leaves nothing to do here.
    if (z < 0)
    {
        return TASK_STATUS_DONE;
    }

    tasks->counter[offset] += (s32)(
        (f32)(population->actor.technical_ability[actor_row] * GATHER_WORK_UNITS) *
        population->actor.strength[actor_row]);

    if (tasks->counter[offset] < block_get_gather_work(
            world_get_block_type(world, x, y, z),
            tasks->floor_number[offset]) * GATHER_WORK_UNITS)
    {
        return TASK_STATUS_RUNNING;
    }

    return held_block_pick_up(world, &population->actor, actor_row, x, y, z)
        ? TASK_STATUS_DONE
        : TASK_STATUS_FAILED;
}

// Documented in src/app/scavenge.h.
TaskStatus
scavenge_update_stash(World *world,
                      Population *population,
                      const s32 row,
                      const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    ActorTable *actor = &population->actor;
    const s32 offset = row * TASK_CAPACITY;

    if (actor->held_block[actor_row] == BLOCK_TYPE_NONE)
    {
        return TASK_STATUS_DONE;
    }

    if (tasks->counter[offset] > 0)
    {
        --tasks->counter[offset];
        return TASK_STATUS_RUNNING;
    }

    s32 x;
    s32 y;
    if (tasks->phase[offset] == 0)
    {
        s32 beside_x;
        s32 beside_y;
        if (scavenge_choose_stash(world, population, row, actor_row, &x, &y) &&
            scavenge_find_beside(
                world,
                actor,
                actor_row,
                x,
                y,
                ROOF_FLOOR_NUMBER,
                &beside_x,
                &beside_y))
        {
            tasks->phase[offset] = 1;
            tasks->x[offset] = x;
            tasks->y[offset] = y;

            task_table_push_front(
                tasks,
                row,
                TASK_TYPE_WALK,
                beside_x,
                beside_y,
                ROOF_FLOOR_NUMBER,
                0);
        }
        else
        {
            // A full yard will not make room by being looked at: the agent keeps
            // its block and gets on with something else.
            if (!scavenge_yard_has_room(
                    world,
                    actor->nation_type[actor_row],
                    actor->held_block[actor_row]))
            {
                return TASK_STATUS_FAILED;
            }

            tasks->counter[offset] = SCAVENGE_SCAN_STEPS;
        }

        return TASK_STATUS_RUNNING;
    }

    x = tasks->x[offset];
    y = tasks->y[offset];
    s32 z = scavenge_find_stash_height(world, x, y);

    // The agent chooses again only if the spot really cannot take the block:
    // its pile filled up or a different block got there first.
    if (z < 0 ||
        (z > ROOF_Z + 1 &&
         world_get_block_type(world, x, y, ROOF_Z + 1) != actor->held_block[actor_row]))
    {
        tasks->phase[offset] = 0;
        return TASK_STATUS_RUNNING;
    }

    if (held_block_place(world, actor, &population->actor_grid, actor_row, x, y, z))
    {
        return TASK_STATUS_DONE;
    }

    // Someone is standing on the spot: wait for them to move.
    tasks->counter[offset] = SCAVENGE_SCAN_STEPS;

    return TASK_STATUS_RUNNING;
}
