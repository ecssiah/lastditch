#include "app/scavenge.h"

#include "app/construction.h"

#include "app/held_block.h"
#include "app/navigation.h"
#include "app/population.h"
#include "app/task.h"
#include "app/trade.h"
#include "app/world.h"
#include "core/geometry.h"

#define SCAVENGE_LINE_SAMPLE_STEP 0.25f
#define SCAVENGE_GOAL_DISTANCE_MIN 2
#define YARD_ENTRANCE_DEPTH 100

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

int
scavenge_can_see(const World *world,
                 const Agent *agent,
                 const s32 floor_number,
                 const f32 x,
                 const f32 y)
{
    const f32 actor_x = agent->position.x;
    const f32 actor_y = agent->position.y;
    const f32 dx = x - actor_x;
    const f32 dy = y - actor_y;
    const f32 distance = f32_square_root(dx * dx + dy * dy);
    const Vec2 forward = direction_from_angle(agent->movement_yaw);

    if (distance > (f32)SCAVENGE_SIGHT_RADIUS)
    {
        return false;
    }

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

static int
scavenge_find_visible_resource(const World *world,
                               const Agent *agent,
                               const s32 floor_number,
                               s32 *found_x,
                               s32 *found_y)
{
    const f32 x = agent->position.x;
    const f32 y = agent->position.y;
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
                    scavenge_can_see(world, agent, floor_number, target_x, target_y))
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

int
scavenge_find_beside(const World *world,
                     const Agent *agent,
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
            const f32 dx = (f32)cell_x + 0.5f - agent->position.x;
            const f32 dy = (f32)cell_y + 0.5f - agent->position.y;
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

    const s32 along = column < half
        ? -YARD_PATH_CLEARANCE - 1 - (half - 1 - column) * YARD_SPACING
        : YARD_PATH_CLEARANCE + (column - half) * YARD_SPACING;
    const IBounds2 cell = nation_get_layout_bounds(nation_type, depth, depth + 1, along, along + 1);

    *x = cell.min.x;
    *y = cell.min.y;

    return true;
}

static int
scavenge_spot_is_reserved(const Population *population,
                          const Agent *agent,
                          const s32 x,
                          const s32 y)
{
    const AgentList *agents = &population->agents;

    for (s32 other = 0; other < agents->count; ++other)
    {
        const Agent *candidate = &agents->agent[other];

        if (!agent_has_tasks(candidate) || candidate == agent)
        {
            continue;
        }

        for (s32 index = 0; index < candidate->task_count; ++index)
        {
            const Task *task = &candidate->task[index];

            if (task->type == TASK_TYPE_STASH_BLOCK &&
                task->phase != 0 &&
                task->x == x &&
                task->y == y)
            {
                return true;
            }
        }
    }

    return false;
}

static int
scavenge_choose_stash(const World *world,
                      const Population *population,
                      const Agent *agent,
                      s32 *found_x,
                      s32 *found_y)
{
    const NationType nation = agent->nation_type;
    const BlockType held_block = agent->held_block;
    const f32 actor_x = agent->position.x;
    const f32 actor_y = agent->position.y;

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
                     scavenge_spot_is_reserved(population, agent, x, y) ||
                     world_is_on_crossing(world, x, y, ROOF_FLOOR_NUMBER))
            {
                continue;
            }

            *found_x = x;
            *found_y = y;

            return true;
        }
    }

    return false;
}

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

int
scavenge_append_stash_tasks(const World *world,
                            Population *population,
                            Agent *agent)
{
    (void)population;

    if (!scavenge_yard_has_room(world, agent->nation_type, agent->held_block))
    {
        return false;
    }

    const IBounds2 entrance = nation_get_layout_bounds(
        agent->nation_type,
        YARD_ENTRANCE_DEPTH,
        YARD_ENTRANCE_DEPTH + 1,
        0,
        1
    );

    task_append(agent, TASK_TYPE_WALK, entrance.min.x, entrance.min.y, ROOF_FLOOR_NUMBER, 0);
    task_append(agent, TASK_TYPE_STASH_BLOCK, 0, 0, ROOF_FLOOR_NUMBER, 0);

    return true;
}

void
scavenge_plan(World *world,
              Population *population,
              Agent *agent)
{
    const s32 actor_floor = world_get_floor((s32)f32_floor(agent->position.z));

    construction_return_load(population, agent);

    if (agent->held_block != BLOCK_TYPE_NONE)
    {
        if (!scavenge_append_stash_tasks(world, population, agent))
        {
            task_append(agent, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, STASH_WAIT_STEPS);
        }

        return;
    }

    if (trade_agent_carries_provisions(population, agent))
    {
        trade_append_store_tasks(world, population, agent);
        return;
    }

    s32 floor_number = scavenge_choose_floor(population, agent->nation_type, actor_floor);

    if (actor_floor != floor_number)
    {
        const IVec2 rim = world_get_elevator_rim(
            world_find_nearest_elevator_access(agent->position.x, agent->position.y));

        task_append(agent, TASK_TYPE_WALK, rim.x, rim.y, floor_number, 0);
    }

    task_append(agent, TASK_TYPE_SEARCH_RESOURCE, 0, 0, floor_number, 0);
}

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

        if (!world_is_standable(world, cell_x, cell_y, floor_number) ||
            world_is_ladder(world, cell_x, cell_y, world_get_height(floor_number) + 1) ||
            world_find_area(world, cell_x, cell_y, floor_number) == NULL)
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

int
scavenge_wander(const World *world,
                Population *population,
                Agent *agent,
                const s32 floor_number,
                const s32 limit_x,
                const s32 limit_y,
                const s32 limit)
{
    s32 open_count = 0;
    s32 goal_x = 0;
    s32 goal_y = 0;

    for (s32 shot = 0; shot < VIEW_SHOT_COUNT; ++shot)
    {
        const f32 yaw =
            agent->movement_yaw - VIEW_HALF_ANGLE +
            2.0f * VIEW_HALF_ANGLE * (f32)shot / (f32)(VIEW_SHOT_COUNT - 1);

        s32 x;
        s32 y;
        if (scavenge_shoot(
                world,
                floor_number,
                agent->position.x,
                agent->position.y,
                yaw,
                limit_x,
                limit_y,
                limit,
                &x,
                &y))
        {
            ++open_count;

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

    navigation_request(population, agent, goal_x, goal_y, floor_number);

    return true;
}

int
scavenge_search_move(const World *world,
                     Population *population,
                     Agent *agent,
                     const s32 limit_x,
                     const s32 limit_y,
                     const s32 limit)
{
    Task *task = &agent->task[0];
    const s32 floor_number = task->floor_number;

    if (task->phase == SEARCH_PHASE_TURNING &&
        f32_abs(angle_get_shortest_delta(
            agent->movement_yaw,
            agent->rotation_target.z)) > VIEW_TURN_TOLERANCE)
    {
        return false;
    }

    if (scavenge_wander(world, population, agent, floor_number, limit_x, limit_y, limit))
    {
        task->phase = SEARCH_PHASE_LOOKING;

        return true;
    }

    if (task->phase == SEARCH_PHASE_LOOKING)
    {
        const f32 yaw = agent->movement_yaw + 180.0f;

        agent->rotation_target.z = yaw >= 360.0f ? yaw - 360.0f : yaw;
        task->phase = SEARCH_PHASE_TURNING;
    }
    else
    {
        task_pop_front(agent);
        task_push_front(agent, TASK_TYPE_IDLE, 0, 0, floor_number, SEARCH_IDLE_STEPS);
    }

    return false;
}

TaskStatus
scavenge_update_search(World *world,
                       Population *population,
                       Agent *agent)
{
    Task *task = &agent->task[0];
    const s32 floor_number = task->floor_number;
    const u8 status = agent->path.status;
    const int needs_route = status == PATH_STATUS_IDLE || status == PATH_STATUS_UNREACHABLE;

    if (task->counter > 0)
    {
        --task->counter;
    }

    if ((task->counter == 0 || needs_route) && !agent->is_kinematic)
    {
        task->counter = SCAVENGE_SCAN_STEPS;

        s32 x;
        s32 y;
        s32 beside_x;
        s32 beside_y;
        if (scavenge_find_visible_resource(world, agent, floor_number, &x, &y) &&
            scavenge_find_beside(world, agent, x, y, floor_number, &beside_x, &beside_y))
        {
            task_pop_front(agent);
            task_push_front(agent, TASK_TYPE_GATHER_BLOCK, x, y, floor_number, 0);
            task_push_front(agent, TASK_TYPE_WALK, beside_x, beside_y, floor_number, 0);

            return TASK_STATUS_RUNNING;
        }
    }

    if (needs_route)
    {
        scavenge_search_move(world, population, agent, 0, 0, SCAVENGE_LIMIT_NONE);
    }

    return TASK_STATUS_RUNNING;
}

TaskStatus
scavenge_update_gather(World *world,
                       Population *population,
                       Agent *agent)
{
    Task *task = &agent->task[0];
    const s32 x = task->x;
    const s32 y = task->y;
    const s32 z = scavenge_find_top_resource(world, x, y, task->floor_number);

    if (z < 0)
    {
        return TASK_STATUS_DONE;
    }

    task->counter += (s32)(
        (f32)(agent->technical_ability * GATHER_WORK_UNITS) *
        agent->strength);

    if (task->counter < block_get_gather_work(
            world_get_block_type(world, x, y, z),
            task->floor_number) * GATHER_WORK_UNITS)
    {
        return TASK_STATUS_RUNNING;
    }

    (void)population;

    return held_block_pick_up(world, agent, x, y, z)
        ? TASK_STATUS_DONE
        : TASK_STATUS_FAILED;
}

TaskStatus
scavenge_update_stash(World *world,
                      Population *population,
                      Agent *agent)
{
    Task *task = &agent->task[0];

    if (agent->held_block == BLOCK_TYPE_NONE)
    {
        return TASK_STATUS_DONE;
    }

    if (task->counter > 0)
    {
        --task->counter;
        return TASK_STATUS_RUNNING;
    }

    s32 x;
    s32 y;
    if (task->phase == 0)
    {
        s32 beside_x;
        s32 beside_y;
        if (scavenge_choose_stash(world, population, agent, &x, &y) &&
            scavenge_find_beside(world, agent, x, y, ROOF_FLOOR_NUMBER, &beside_x, &beside_y))
        {
            task->phase = 1;
            task->x = x;
            task->y = y;

            task_push_front(agent, TASK_TYPE_WALK, beside_x, beside_y, ROOF_FLOOR_NUMBER, 0);
        }
        else
        {
            if (!scavenge_yard_has_room(world, agent->nation_type, agent->held_block))
            {
                return TASK_STATUS_FAILED;
            }

            task->counter = SCAVENGE_SCAN_STEPS;
        }

        return TASK_STATUS_RUNNING;
    }

    x = task->x;
    y = task->y;
    s32 z = scavenge_find_stash_height(world, x, y);

    if (z < 0 ||
        (z > ROOF_Z + 1 &&
         world_get_block_type(world, x, y, ROOF_Z + 1) != agent->held_block))
    {
        task->phase = 0;
        return TASK_STATUS_RUNNING;
    }

    if (held_block_place(
            world,
            &population->agents,
            &population->actor_grid,
            agent,
            x,
            y,
            z))
    {
        return TASK_STATUS_DONE;
    }

    task->counter = SCAVENGE_SCAN_STEPS;

    return TASK_STATUS_RUNNING;
}
