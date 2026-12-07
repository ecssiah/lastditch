// ============================================================================
// File:    src/app/scavenge.c
// Layer:   app
// Purpose: Implementation of the scavenging behavior declared in app/scavenge.h.
// ============================================================================

#include "app/scavenge.h"

#include "app/navigation.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/world.h"
#include "core/geometry.h"

// ----------------------------------------------------------------------------
// Constants: scavenging
// Purpose:   Tuning private to the behavior.
// ----------------------------------------------------------------------------
#define SCAVENGE_LINE_SAMPLE_STEP 0.25f     // Distance between the samples of a line of sight.
#define SCAVENGE_GOAL_ATTEMPTS 8            // Random cells tried when choosing where to wander.
#define STASH_BACK_DEPTH 84                 // Distance of the back row of stash spots from the world center.
#define STASH_FIRST_ALONG (-11)             // Position of the first spot of each row along the temple.
#define STASH_SPACING 2                     // Distance between stash spots; the lanes between them stay walkable.
#define TEMPLE_ENTRANCE_DEPTH 69            // Distance from the world center of the cell an agent enters its temple through.

// ----------------------------------------------------------------------------
// Function: scavenge_get_floor
// Purpose:  Finds the floor agents scavenge: for now the same fixed distance
//           below the roof for everyone.
// Params:   none
// Returns:  The floor number.
// Reads:    nothing
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
scavenge_get_floor(void)
{
    return ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE;
}

// ----------------------------------------------------------------------------
// Function: scavenge_line_of_sight
// Purpose:  Tests whether an agent can see a column on its floor: no block
//           stands between them in the layer of cells it walks in.
// Params:   world        - the world to look through
//           floor_number - floor of the line
//           from_x       - eye along X
//           from_y       - eye along Y
//           to_x         - column looked at along X
//           to_y         - column looked at along Y
// Returns:  true when the line reaches the column.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
scavenge_line_of_sight(const World* world, const s32 floor_number, const f32 from_x, const f32 from_y, const s32 to_x, const s32 to_y)
{
    const f32 target_x = (f32)to_x + 0.5f;
    const f32 target_y = (f32)to_y + 0.5f;
    const f32 dx = target_x - from_x;
    const f32 dy = target_y - from_y;
    const s32 sample_count = (s32)f32_ceil(f32_square_root(dx * dx + dy * dy) / SCAVENGE_LINE_SAMPLE_STEP);
    const s32 z = world_get_height(floor_number) + 1;
    s32 sample;

    for (sample = 1; sample < sample_count; ++sample)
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

// ----------------------------------------------------------------------------
// Function: scavenge_find_visible_resource
// Purpose:  Finds the nearest gatherable block an agent can see.
// Params:   world        - the world to look through
//           floor_number - floor the agent is on
//           x            - position of the agent along X
//           y            - position of the agent along Y
//           found_x      - receives the block's column along X
//           found_y      - receives the block's column along Y
// Returns:  true when a resource is in sight.
// Reads:    world.cell.block_type
// Writes:   found_x, found_y
// ----------------------------------------------------------------------------
static int
scavenge_find_visible_resource(const World* world, const s32 floor_number, const f32 x, const f32 y, s32* found_x, s32* found_y)
{
    const s32 center_x = (s32)f32_floor(x);
    const s32 center_y = (s32)f32_floor(y);
    const s32 z = world_get_height(floor_number) + 1;
    f32 best = f32_infinity();
    s32 cell_x;
    s32 cell_y;

    for (cell_y = center_y - SCAVENGE_SIGHT_RADIUS; cell_y <= center_y + SCAVENGE_SIGHT_RADIUS; ++cell_y)
    {
        for (cell_x = center_x - SCAVENGE_SIGHT_RADIUS; cell_x <= center_x + SCAVENGE_SIGHT_RADIUS; ++cell_x)
        {
            if (world_cell_coordinate_is_valid(cell_x, cell_y, z) && block_get_gather_cost(world_get_block_type(world, cell_x, cell_y, z)) > 0)
            {
                const f32 dx = (f32)cell_x + 0.5f - x;
                const f32 dy = (f32)cell_y + 0.5f - y;
                const f32 distance = dx * dx + dy * dy;

                if (distance < best && scavenge_line_of_sight(world, floor_number, x, y, cell_x, cell_y))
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

// ----------------------------------------------------------------------------
// Function: scavenge_find_top_resource
// Purpose:  Finds the top gatherable block of a column on a floor.
// Params:   world        - the world to read
//           x            - column along X
//           y            - column along Y
//           floor_number - floor to look on
// Returns:  The height of the block, or -1 if the column holds none.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
scavenge_find_top_resource(const World* world, const s32 x, const s32 y, const s32 floor_number)
{
    const s32 floor_z = world_get_height(floor_number);
    s32 z;

    for (z = floor_z + FLOOR_SIZE_Z - 2; z > floor_z; --z)
    {
        if (block_get_gather_cost(world_get_block_type(world, x, y, z)) > 0)
        {
            return z;
        }
    }

    return -1;
}

// ----------------------------------------------------------------------------
// Function: scavenge_request_beside
// Purpose:  Sends an agent to the walkable cell beside a column that is nearest
//           to it.
// Params:   world        - the world to read
//           population   - population database
//           actor_id     - agent to route
//           x            - column along X
//           y            - column along Y
//           floor_number - floor of the column
// Returns:  false when no cell beside the column is walkable.
// Reads:    world.cell.block_type, actor.position
// Writes:   population.path
// ----------------------------------------------------------------------------
static int
scavenge_request_beside(const World* world, Population* population, const s32 actor_id, const s32 x, const s32 y, const s32 floor_number)
{
    const s32 actor_row = actor_table_find_row(&population->actor, actor_id);
    const f32 actor_x = population->actor.position[AXIS_X][actor_row];
    const f32 actor_y = population->actor.position[AXIS_Y][actor_row];
    f32 best = f32_infinity();
    s32 best_x = 0;
    s32 best_y = 0;
    s32 direction;

    for (direction = 0; direction < DIRECTION_UP; ++direction)
    {
        const s32 cell_x = x + DIRECTION_NORMAL[direction][AXIS_X];
        const s32 cell_y = y + DIRECTION_NORMAL[direction][AXIS_Y];

        if (world_is_standable(world, cell_x, cell_y, floor_number))
        {
            const f32 dx = (f32)cell_x + 0.5f - actor_x;
            const f32 dy = (f32)cell_y + 0.5f - actor_y;
            const f32 distance = dx * dx + dy * dy;

            if (distance < best)
            {
                best = distance;
                best_x = cell_x;
                best_y = cell_y;
            }
        }
    }

    if (best == f32_infinity())
    {
        return false;
    }

    navigation_request(population, actor_id, best_x, best_y, floor_number);

    return true;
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
scavenge_find_stash_height(const World* world, const s32 x, const s32 y)
{
    s32 level;

    for (level = 0; level < STASH_HEIGHT_MAX; ++level)
    {
        if (!world_is_solid(world, x, y, ROOF_Z + 1 + level))
        {
            return ROOF_Z + 1 + level;
        }
    }

    return -1;
}

// ----------------------------------------------------------------------------
// Function: scavenge_spot_is_occupied
// Purpose:  Tests whether an actor stands where a block would go.
// Params:   population - population database
//           x          - cell along X
//           y          - cell along Y
//           z          - cell along Z
// Returns:  true when the block would overlap an actor's collider.
// Reads:    actor.position, actor.collider_radius
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
scavenge_spot_is_occupied(const Population* population, const s32 x, const s32 y, const s32 z)
{
    const ActorTable* actor = &population->actor;
    s32 row;

    for (row = 0; row < actor->row_count; ++row)
    {
        if (actor->position[AXIS_X][row] + actor->collider_radius[AXIS_X][row] > (f32)x &&
            actor->position[AXIS_X][row] - actor->collider_radius[AXIS_X][row] < (f32)(x + 1) &&
            actor->position[AXIS_Y][row] + actor->collider_radius[AXIS_Y][row] > (f32)y &&
            actor->position[AXIS_Y][row] - actor->collider_radius[AXIS_Y][row] < (f32)(y + 1) &&
            actor->position[AXIS_Z][row] + actor->collider_radius[AXIS_Z][row] > (f32)z &&
            actor->position[AXIS_Z][row] - actor->collider_radius[AXIS_Z][row] < (f32)(z + 1))
        {
            return true;
        }
    }

    return false;
}

// Documented in src/app/scavenge.h.
int
scavenge_get_stash_spot(const NationType nation_type, const s32 spot, s32* x, s32* y)
{
    const s32 row = spot / STASH_COLUMN_COUNT;
    const s32 column = spot % STASH_COLUMN_COUNT;
    const s32 depth = STASH_BACK_DEPTH - row * STASH_SPACING;
    const s32 along = STASH_FIRST_ALONG + column * STASH_SPACING;
    const IBounds2 cell = nation_get_layout_bounds(nation_type, depth, depth + 1, along, along + 1);
    const IVec3 home = nation_get_home(nation_type);

    *x = cell.min.x;
    *y = cell.min.y;

    // Home is where agents gather, and the cell they fall back to.
    return *x < home.x - 1 || *x > home.x + 1 || *y < home.y - 1 || *y > home.y + 1;
}

// ----------------------------------------------------------------------------
// Function: scavenge_spot_is_reserved
// Purpose:  Tests whether another agent is on its way to start a pile on a spot.
// Params:   population - population database
//           row        - row of the asking agent in the scavenge table
//           x          - spot along X
//           y          - spot along Y
// Returns:  true when another agent has chosen the spot.
// Reads:    population.scavenge
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
scavenge_spot_is_reserved(const Population* population, const s32 row, const s32 x, const s32 y)
{
    const ScavengeTable* scavenge = &population->scavenge;
    s32 other;

    for (other = 0; other < scavenge->row_count; ++other)
    {
        if (other != row &&
            scavenge->stage[other] == SCAVENGE_STAGE_DEPOSIT &&
            scavenge->target_x[other] == x &&
            scavenge->target_y[other] == y)
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: scavenge_choose_stash
// Purpose:  Decides where an agent inside its temple puts its item down, and
//           sends it beside that spot. It looks first for a pile of the same
//           block that it can see and that has room, backmost first, and joins
//           it. If there is none it starts a pile on the backmost spot that is
//           empty and that nobody else has chosen.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the scavenge table
// Returns:  false when there is nowhere to put the item down.
// Reads:    population.inventory, actor.position, world.cell.block_type
// Writes:   population.scavenge: target, stage; population.path
// ----------------------------------------------------------------------------
static int
scavenge_choose_stash(const World* world, Population* population, const s32 row)
{
    ScavengeTable* scavenge = &population->scavenge;
    const InventoryTable* inventory = &population->inventory;
    const s32 actor_id = scavenge->actor_id[row];
    const s32 actor_row = actor_table_find_row(&population->actor, actor_id);
    const s32 inventory_row = inventory_table_find_row(inventory, actor_id);
    const NationType nation = population->actor.nation_type[actor_row];
    const BlockType item = inventory->item[inventory_row * INVENTORY_CAPACITY + inventory->item_count[inventory_row] - 1];
    const f32 actor_x = population->actor.position[AXIS_X][actor_row];
    const f32 actor_y = population->actor.position[AXIS_Y][actor_row];
    s32 pass;

    // The first pass joins a pile; the second starts one.
    for (pass = 0; pass < 2; ++pass)
    {
        s32 spot;

        for (spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
        {
            s32 x;
            s32 y;
            int is_empty;

            if (!scavenge_get_stash_spot(nation, spot, &x, &y))
            {
                continue;
            }

            is_empty = !world_is_solid(world, x, y, ROOF_Z + 1);

            if (pass == 0)
            {
                if (is_empty ||
                    world_get_block_type(world, x, y, ROOF_Z + 1) != item ||
                    scavenge_find_stash_height(world, x, y) < 0 ||
                    !scavenge_line_of_sight(world, ROOF_FLOOR_NUMBER, actor_x, actor_y, x, y))
                {
                    continue;
                }
            }
            else if (!is_empty || scavenge_spot_is_reserved(population, row, x, y))
            {
                continue;
            }

            if (scavenge_request_beside(world, population, actor_id, x, y, ROOF_FLOOR_NUMBER))
            {
                scavenge->target_x[row] = x;
                scavenge->target_y[row] = y;
                scavenge->stage[row] = (u8)SCAVENGE_STAGE_DEPOSIT;

                return true;
            }
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: scavenge_return_home
// Purpose:  Sends an agent carrying an item to the entrance of its temple, from
//           where it can see what is stacked inside.
// Params:   population - population database
//           row        - row of the agent in the scavenge table
// Returns:  nothing
// Reads:    actor.nation_type, NATION_DIRECTION
// Writes:   population.scavenge: stage; population.path
// ----------------------------------------------------------------------------
static void
scavenge_return_home(Population* population, const s32 row)
{
    ScavengeTable* scavenge = &population->scavenge;
    const s32 actor_id = scavenge->actor_id[row];
    const s32 actor_row = actor_table_find_row(&population->actor, actor_id);
    const IBounds2 entrance = nation_get_layout_bounds(
        population->actor.nation_type[actor_row],
        TEMPLE_ENTRANCE_DEPTH,
        TEMPLE_ENTRANCE_DEPTH + 1,
        0,
        1
    );

    scavenge->stage[row] = (u8)SCAVENGE_STAGE_RETURN;
    scavenge->stash_retry_timer[row] = 0;

    navigation_request(population, actor_id, entrance.min.x, entrance.min.y, ROOF_FLOOR_NUMBER);
}

// ----------------------------------------------------------------------------
// Function: scavenge_descend
// Purpose:  Sends an agent to the elevator on the floor being scavenged.
// Params:   population - population database
//           row        - row of the agent in the scavenge table
// Returns:  nothing
// Reads:    population.scavenge.actor_id
// Writes:   population.scavenge: stage; population.path
// ----------------------------------------------------------------------------
static void
scavenge_descend(Population* population, const s32 row)
{
    ScavengeTable* scavenge = &population->scavenge;

    scavenge->stage[row] = (u8)SCAVENGE_STAGE_DESCEND;

    navigation_request(population, scavenge->actor_id[row], ELEVATOR_LINK_X, ELEVATOR_LINK_Y - 1, scavenge_get_floor());
}

// ----------------------------------------------------------------------------
// Function: scavenge_wander
// Purpose:  Sends a searching agent to a random walkable cell of its floor.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the scavenge table
// Returns:  nothing
// Reads:    world.area, world.area_floor_index, world.cell.block_type
// Writes:   population.path, population.random
// Notes:    If no attempt finds a walkable cell the agent tries again on its
//           next step.
// ----------------------------------------------------------------------------
static void
scavenge_wander(const World* world, Population* population, const s32 row)
{
    const s32 floor_number = scavenge_get_floor();
    s32 area_count;
    const s32* area_rows = area_floor_index_get_rows(&world->area_floor_index, &world->area, floor_number, &area_count);
    s32 attempt;

    for (attempt = 0; attempt < SCAVENGE_GOAL_ATTEMPTS; ++attempt)
    {
        const IBounds2 bounds = area_table_get_bounds(&world->area, area_rows[random_uniform_s32(&population->random, 0, area_count - 1)]);
        const s32 x = random_uniform_s32(&population->random, bounds.min.x, bounds.max.x - 1);
        const s32 y = random_uniform_s32(&population->random, bounds.min.y, bounds.max.y - 1);

        if (world_is_standable(world, x, y, floor_number))
        {
            navigation_request(population, population->scavenge.actor_id[row], x, y, floor_number);
            return;
        }
    }
}

// Documented in src/app/scavenge.h.
void
scavenge_begin(const World* world, Population* population, const s32 actor_id)
{
    const s32 row = scavenge_table_find_row(&population->scavenge, actor_id);
    const s32 inventory_row = inventory_table_find_row(&population->inventory, actor_id);

    (void)world;

    if (row == TABLE_ROW_NONE)
    {
        return;
    }

    population->scavenge.gather_progress[row] = 0;
    population->scavenge.scan_timer[row] = 0;
    population->scavenge.stash_retry_timer[row] = 0;

    if (inventory_row != TABLE_ROW_NONE && population->inventory.item_count[inventory_row] > 0)
    {
        scavenge_return_home(population, row);
    }
    else
    {
        scavenge_descend(population, row);
    }
}

// ----------------------------------------------------------------------------
// Function: scavenge_update_search
// Purpose:  One step of a searching agent: looks around every so often, heads
//           for a resource it can see, and otherwise keeps wandering.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the scavenge table
//           actor_row  - row of the agent in the actor table
//           is_idle    - whether the agent has no route to walk
// Returns:  nothing
// Reads:    actor.position, actor.is_kinematic, world.cell.block_type
// Writes:   population.scavenge, population.path, population.random
// ----------------------------------------------------------------------------
static void
scavenge_update_search(const World* world, Population* population, const s32 row, const s32 actor_row, const int is_idle)
{
    ScavengeTable* scavenge = &population->scavenge;
    const ActorTable* actor = &population->actor;
    const s32 floor_number = scavenge_get_floor();

    if (scavenge->scan_timer[row] > 0)
    {
        --scavenge->scan_timer[row];
    }
    else if (!actor->is_kinematic[actor_row])
    {
        s32 x;
        s32 y;

        scavenge->scan_timer[row] = SCAVENGE_SCAN_STEPS;

        if (scavenge_find_visible_resource(world, floor_number, actor->position[AXIS_X][actor_row], actor->position[AXIS_Y][actor_row], &x, &y) &&
            scavenge_request_beside(world, population, scavenge->actor_id[row], x, y, floor_number))
        {
            scavenge->target_x[row] = x;
            scavenge->target_y[row] = y;
            scavenge->stage[row] = (u8)SCAVENGE_STAGE_APPROACH;

            return;
        }
    }

    if (is_idle)
    {
        scavenge_wander(world, population, row);
    }
}

// ----------------------------------------------------------------------------
// Function: scavenge_update_gather
// Purpose:  One step of work on a resource. When the work reaches the block's
//           gathering cost, the block leaves the world for the agent's
//           inventory and the agent sets off home. A resource that has gone
//           meanwhile sends the agent back to searching.
// Params:   world      - the world to edit
//           population - population database
//           row        - row of the agent in the scavenge table
// Returns:  nothing
// Reads:    world.cell.block_type, population.scavenge
// Writes:   population.scavenge, population.inventory, population.path,
//           population.random, world blocks
// ----------------------------------------------------------------------------
static void
scavenge_update_gather(World* world, Population* population, const s32 row)
{
    ScavengeTable* scavenge = &population->scavenge;
    const s32 floor_number = scavenge_get_floor();
    const s32 x = scavenge->target_x[row];
    const s32 y = scavenge->target_y[row];
    const s32 z = scavenge_find_top_resource(world, x, y, floor_number);
    s32 inventory_row;
    BlockType block_type;

    if (z < 0)
    {
        scavenge->stage[row] = (u8)SCAVENGE_STAGE_SEARCH;
        return;
    }

    block_type = world_get_block_type(world, x, y, z);
    scavenge->gather_progress[row] += scavenge->technical_ability[row];

    if (scavenge->gather_progress[row] < block_get_gather_cost(block_type))
    {
        return;
    }

    inventory_row = inventory_table_find_row(&population->inventory, scavenge->actor_id[row]);
    scavenge->gather_progress[row] = 0;

    if (inventory_table_add_item(&population->inventory, inventory_row, block_type))
    {
        world_edit_block(world, x, y, z, BLOCK_TYPE_NONE);
    }

    scavenge_return_home(population, row);
}

// ----------------------------------------------------------------------------
// Function: scavenge_update_return
// Purpose:  One step of an agent on its way to the temple entrance. Once there
//           it chooses where to put its item down, waiting at the entrance and
//           trying again while there is nowhere.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the scavenge table
//           path_row   - row of the agent in the path table
// Returns:  nothing
// Reads:    population.path.status, population.scavenge
// Writes:   population.scavenge, population.path
// ----------------------------------------------------------------------------
static void
scavenge_update_return(const World* world, Population* population, const s32 row, const s32 path_row)
{
    ScavengeTable* scavenge = &population->scavenge;
    const u8 status = population->path.status[path_row];

    if (status == PATH_STATUS_UNREACHABLE)
    {
        scavenge_return_home(population, row);
    }
    else if (status == PATH_STATUS_IDLE)
    {
        if (scavenge->stash_retry_timer[row] > 0)
        {
            --scavenge->stash_retry_timer[row];
        }
        else if (!scavenge_choose_stash(world, population, row))
        {
            scavenge->stash_retry_timer[row] = SCAVENGE_SCAN_STEPS;
        }
    }
}

// ----------------------------------------------------------------------------
// Function: scavenge_update_deposit
// Purpose:  One step of an agent walking to its chosen spot. Beside the spot it
//           puts its item down and goes back for more. It chooses again only if
//           the spot really cannot take the item any more: its pile filled up
//           or a different block got there first. Someone standing on the spot
//           only makes it wait.
// Params:   world      - the world to edit
//           population - population database
//           row        - row of the agent in the scavenge table
//           path_row   - row of the agent in the path table
// Returns:  nothing
// Reads:    world.cell.block_type, actor.position, population.path.status,
//           population.scavenge
// Writes:   population.scavenge, population.inventory, population.path,
//           world blocks
// ----------------------------------------------------------------------------
static void
scavenge_update_deposit(World* world, Population* population, const s32 row, const s32 path_row)
{
    ScavengeTable* scavenge = &population->scavenge;
    InventoryTable* inventory = &population->inventory;
    const s32 actor_id = scavenge->actor_id[row];
    const s32 inventory_row = inventory_table_find_row(inventory, actor_id);
    const u8 status = population->path.status[path_row];
    const s32 x = scavenge->target_x[row];
    const s32 y = scavenge->target_y[row];
    BlockType item;
    s32 z;

    if (status == PATH_STATUS_UNREACHABLE)
    {
        scavenge_return_home(population, row);
        return;
    }

    if (status != PATH_STATUS_IDLE)
    {
        return;
    }

    if (scavenge->stash_retry_timer[row] > 0)
    {
        --scavenge->stash_retry_timer[row];
        return;
    }

    item = inventory->item[inventory_row * INVENTORY_CAPACITY + inventory->item_count[inventory_row] - 1];
    z = scavenge_find_stash_height(world, x, y);

    if (z < 0 || (z > ROOF_Z + 1 && world_get_block_type(world, x, y, ROOF_Z + 1) != item))
    {
        scavenge_return_home(population, row);
        return;
    }

    if (scavenge_spot_is_occupied(population, x, y, z))
    {
        scavenge->stash_retry_timer[row] = SCAVENGE_SCAN_STEPS;
        return;
    }

    world_edit_block(world, x, y, z, inventory_table_take_item(inventory, inventory_row));

    scavenge_descend(population, row);
}

// Documented in src/app/scavenge.h.
void
scavenge_update(World* world, Population* population)
{
    ScavengeTable* scavenge = &population->scavenge;
    const PathTable* path = &population->path;
    s32 row;

    for (row = 0; row < scavenge->row_count; ++row)
    {
        const s32 actor_id = scavenge->actor_id[row];
        const s32 actor_row = actor_table_find_row(&population->actor, actor_id);
        const s32 path_row = path_table_find_row(path, actor_id);
        int is_idle;

        if (population->nation_rule[population->actor.nation_type[actor_row]] != (u8)RULE_SCAVENGE)
        {
            continue;
        }

        is_idle = path->status[path_row] == PATH_STATUS_IDLE || path->status[path_row] == PATH_STATUS_UNREACHABLE;

        switch (scavenge->stage[row])
        {
            case SCAVENGE_STAGE_DESCEND:
                if (path->status[path_row] == PATH_STATUS_IDLE)
                {
                    scavenge->stage[row] = (u8)SCAVENGE_STAGE_SEARCH;
                    scavenge->scan_timer[row] = 0;
                }
                else if (path->status[path_row] == PATH_STATUS_UNREACHABLE)
                {
                    scavenge_descend(population, row);
                }
                break;

            case SCAVENGE_STAGE_SEARCH:
                scavenge_update_search(world, population, row, actor_row, is_idle);
                break;

            case SCAVENGE_STAGE_APPROACH:
                if (path->status[path_row] == PATH_STATUS_IDLE)
                {
                    scavenge->stage[row] = (u8)SCAVENGE_STAGE_GATHER;
                    scavenge->gather_progress[row] = 0;
                }
                else if (path->status[path_row] == PATH_STATUS_UNREACHABLE)
                {
                    scavenge->stage[row] = (u8)SCAVENGE_STAGE_SEARCH;
                }
                break;

            case SCAVENGE_STAGE_GATHER:
                scavenge_update_gather(world, population, row);
                break;

            case SCAVENGE_STAGE_RETURN:
                scavenge_update_return(world, population, row, path_row);
                break;

            case SCAVENGE_STAGE_DEPOSIT:
                scavenge_update_deposit(world, population, row, path_row);
                break;

            default:
                break;
        }
    }
}
