// ============================================================================
// File:    src/app/construction.c
// Layer:   app
// Purpose: Implementation of the construction behavior declared in
//          app/construction.h, and the planning of the buildings themselves.
// ============================================================================

#include "app/construction.h"

#include <string.h>

#include "app/held_block.h"
#include "app/need.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/scavenge.h"
#include "app/task.h"
#include "app/trade.h"
#include "app/world.h"
#include "core/geometry.h"

// ----------------------------------------------------------------------------
// Constants: building plan
// Purpose:   The grid a building is laid out on before it becomes rows of the slice
//            table, and the order in which it goes up. Each storey is one floor of the
//            world: walls, a ladder up, and then the floor above, a block at a time.
// ----------------------------------------------------------------------------
// Cells of the grid along X and Y.
#define PLAN_SIZE (CONSTRUCTION_PLOT_SIZE - 2 * CONSTRUCTION_PLOT_MARGIN)
// How far an agent may stand from a wall or ladder it builds, along each axis.
#define PLAN_REACH 4
// Stage of the walls on the roof.
#define PLAN_STAGE_WALLS 0
// Stage of the ladder from the roof to the floor above.
#define PLAN_STAGE_LADDER 1
// Stage of the floor above the rooms on the roof.
#define PLAN_STAGE_FLOOR 2
// Stage of the walls of an upper room.
#define PLAN_STAGE_UPPER_WALLS 3
// Stage of the ladder from an upper room to the floor above it.
#define PLAN_STAGE_UPPER_LADDER 4
// Stage of the floor above an upper room.
#define PLAN_STAGE_UPPER_FLOOR 5
// Sides of a room.
#define PLAN_SIDE_COUNT 4
// Number of basic metal block types.
#define PLAN_METAL_COUNT 5

// ----------------------------------------------------------------------------
// Enum:    PlanMark
// Purpose: What a column of the building grid holds on one storey.
// ----------------------------------------------------------------------------
typedef enum PlanMark
{
    // Nothing is planned here.
    PLAN_MARK_EMPTY,
    // A wall from floor to ceiling.
    PLAN_MARK_WALL,
    // A door, with what is left of the wall above it.
    PLAN_MARK_DOOR,
    // A wall that shows the nation's insignia.
    PLAN_MARK_INSIGNIA
} PlanMark;

// ----------------------------------------------------------------------------
// Record:  PlanRoom
// Purpose: One room of a building being planned, in the cells of the plan grid. Its
//          edges are its walls.
// ----------------------------------------------------------------------------
typedef struct PlanRoom
{
    // First wall along X.
    s32 min_x;
    // First wall along Y.
    s32 min_y;
    // Last wall along X.
    s32 max_x;
    // Last wall along Y.
    s32 max_y;
} PlanRoom;

// ----------------------------------------------------------------------------
// Record:  PlanDoor
// Purpose: A door of a building being planned: its first cell, and the axis along
//          which its width runs.
// ----------------------------------------------------------------------------
typedef struct PlanDoor
{
    // First cell of the door along X.
    s32 x;
    // First cell of the door along Y.
    s32 y;
    // AXIS_X or AXIS_Y: the way along the wall the door is in.
    s32 axis;
} PlanDoor;

// ----------------------------------------------------------------------------
// State:   Plan
// Purpose: A building being planned. Kept only while it is turned into rows.
// ----------------------------------------------------------------------------
typedef struct Plan
{
    // Rooms of the building; each after the first shares a wall with an earlier one.
    PlanRoom room[CONSTRUCTION_ROOM_MAX];
    // Number of rooms.
    s32 room_count;
    // Doors of the building: one between each room and the one it was added to, and
    // one to the outside.
    PlanDoor door[CONSTRUCTION_ROOM_MAX];
    // Number of doors.
    s32 door_count;
    // Row of room that has an upper room above it, or TABLE_ROW_NONE.
    s32 upper_room;
    // PlanMark of each column of the storey on the roof, by Y, then X.
    u8 ground[PLAN_SIZE][PLAN_SIZE];
    // PlanMark of each column of the upper room, by Y, then X.
    u8 upper[PLAN_SIZE][PLAN_SIZE];
} Plan;

// ----------------------------------------------------------------------------
// Function: plan_rooms_overlap
// Purpose:  Tests whether a new room would run into a room already planned. Rooms may
//           share a wall, but neither may reach inside the other.
// Params:   a - one room
//           b - the other room
// Returns:  true when they overlap by more than a wall.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
plan_rooms_overlap(const PlanRoom *a,
                   const PlanRoom *b)
{
    return a->min_x < b->max_x && b->min_x < a->max_x && a->min_y < b->max_y && b->min_y < a->max_y;
}

// ----------------------------------------------------------------------------
// Function: plan_is_inside_any_room
// Purpose:  Tests whether a column of the grid lies within a room or its walls.
// Params:   plan - the plan
//           x    - column along X
//           y    - column along Y
// Returns:  true when a room covers it.
// Reads:    plan.room
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
plan_is_inside_any_room(const Plan *plan,
                        const s32 x,
                        const s32 y)
{
    for (s32 room = 0; room < plan->room_count; ++room)
    {
        const PlanRoom *r = &plan->room[room];

        if (x >= r->min_x && x <= r->max_x && y >= r->min_y && y <= r->max_y)
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: plan_try_add_room
// Purpose:  Tries once to add a room of a random size on to a random side of a random
//           room of the building, with a door in the wall they share.
// Params:   plan       - the plan
//           population - source of random numbers
// Returns:  true when the room fits on the grid and clear of the other rooms.
// Reads:    plan.room
// Writes:   plan.room, plan.door, population.random
// ----------------------------------------------------------------------------
static int
plan_try_add_room(Plan *plan,
                  Population *population)
{
    Random *random = &population->random;
    const PlanRoom *parent = &plan->room[random_uniform_s32(random, 0, plan->room_count - 1)];
    const s32 side = random_uniform_s32(random, 0, PLAN_SIDE_COUNT - 1);
    const s32 size_x = random_uniform_s32(random, CONSTRUCTION_ROOM_MIN, CONSTRUCTION_ROOM_MAX_SIZE);
    const s32 size_y = random_uniform_s32(random, CONSTRUCTION_ROOM_MIN, CONSTRUCTION_ROOM_MAX_SIZE);

    PlanRoom room;

    // A room on the east or west of its parent shares a wall that runs along Y, and
    // slides along Y to find its place; one on the north or south, the other way about.
    if (side < 2)
    {
        room.min_y = random_uniform_s32(random, parent->min_y - size_y + 3, parent->max_y - 2);
        room.max_y = room.min_y + size_y - 1;
        room.min_x = side == 0 ? parent->max_x : parent->min_x - size_x + 1;
        room.max_x = room.min_x + size_x - 1;
    }
    else
    {
        room.min_x = random_uniform_s32(random, parent->min_x - size_x + 3, parent->max_x - 2);
        room.max_x = room.min_x + size_x - 1;
        room.min_y = side == 2 ? parent->max_y : parent->min_y - size_y + 1;
        room.max_y = room.min_y + size_y - 1;
    }

    if (room.min_x < 0 || room.min_y < 0 || room.max_x >= PLAN_SIZE || room.max_y >= PLAN_SIZE)
    {
        return false;
    }

    for (s32 other = 0; other < plan->room_count; ++other)
    {
        if (plan_rooms_overlap(&room, &plan->room[other]))
        {
            return false;
        }
    }

    // The door keeps a cell of wall from the corners of both rooms.
    const s32 overlap_min = side < 2 ? s32_max(room.min_y, parent->min_y) + 1 : s32_max(room.min_x, parent->min_x) + 1;
    const s32 overlap_max = side < 2 ? s32_min(room.max_y, parent->max_y) - 1 : s32_min(room.max_x, parent->max_x) - 1;

    if (overlap_max - overlap_min + 1 < CONSTRUCTION_ROOM_OVERLAP_MIN)
    {
        return false;
    }

    PlanDoor *door = &plan->door[plan->door_count++];

    door->axis = side < 2 ? AXIS_Y : AXIS_X;
    door->x = side < 2 ? (side == 0 ? parent->max_x : parent->min_x) : overlap_min + 1;
    door->y = side < 2 ? overlap_min + 1 : (side == 2 ? parent->max_y : parent->min_y);

    plan->room[plan->room_count++] = room;

    return true;
}

// ----------------------------------------------------------------------------
// Function: plan_find_outer_wall
// Purpose:  Finds a stretch of a room's wall that faces the outside, keeping clear of
//           the room's corners.
// Params:   plan   - the plan
//           room   - row of the room
//           side   - side of the room: 0 east, 1 west, 2 north, 3 south
//           length - cells the stretch must have
//           x      - receives the first cell along X
//           y      - receives the first cell along Y
//           axis   - receives the way along the wall
// Returns:  false when no stretch of that side faces the outside or is clear of doors.
// Reads:    plan.room, plan.door
// Writes:   x, y, axis
// ----------------------------------------------------------------------------
static int
plan_find_outer_wall(const Plan *plan,
                     const s32 room,
                     const s32 side,
                     const s32 length,
                     s32 *x,
                     s32 *y,
                     s32 *axis)
{
    const PlanRoom *r = &plan->room[room];
    const s32 along_min = side < 2 ? r->min_y : r->min_x;
    const s32 along_max = side < 2 ? r->max_y : r->max_x;
    const s32 across = side == 0 ? r->max_x : side == 1 ? r->min_x : side == 2 ? r->max_y : r->min_y;
    const s32 outward = side == 0 || side == 2 ? 1 : -1;

    for (s32 start = along_min + 2; start + length - 1 <= along_max - 2; ++start)
    {
        int is_clear = true;

        for (s32 cell = start; cell < start + length && is_clear; ++cell)
        {
            const s32 cell_x = side < 2 ? across : cell;
            const s32 cell_y = side < 2 ? cell : across;
            const s32 out_x = side < 2 ? across + outward : cell;
            const s32 out_y = side < 2 ? cell : across + outward;

            is_clear = !plan_is_inside_any_room(plan, out_x, out_y);

            for (s32 row = 0; row < plan->door_count && is_clear; ++row)
            {
                const PlanDoor *door = &plan->door[row];

                for (s32 width = 0; width < CONSTRUCTION_DOOR_WIDTH; ++width)
                {
                    const s32 door_x = door->x + (door->axis == AXIS_X ? width : 0);
                    const s32 door_y = door->y + (door->axis == AXIS_Y ? width : 0);

                    is_clear = is_clear && (door_x != cell_x || door_y != cell_y);
                }
            }
        }

        if (is_clear)
        {
            *x = side < 2 ? across : start;
            *y = side < 2 ? start : across;
            *axis = side < 2 ? AXIS_Y : AXIS_X;

            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: plan_add_outer_door
// Purpose:  Gives a building its door to the outside, in the first room that has a
//           stretch of wall for it. All the rooms are joined by their own doors, so
//           one door to the outside opens all of them.
// Params:   plan - the plan
// Returns:  false when no room has room for a door.
// Reads:    plan.room, plan.door
// Writes:   plan.door
// ----------------------------------------------------------------------------
static int
plan_add_outer_door(Plan *plan)
{
    for (s32 room = 0; room < plan->room_count; ++room)
    {
        for (s32 side = 0; side < PLAN_SIDE_COUNT; ++side)
        {
            PlanDoor door;

            if (plan_find_outer_wall(plan, room, side, CONSTRUCTION_DOOR_WIDTH, &door.x, &door.y, &door.axis))
            {
                plan->door[plan->door_count++] = door;

                return true;
            }
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: plan_lay_walls
// Purpose:  Marks the walls of a room on one storey.
// Params:   marks - the storey's marks, by Y, then X
//           room  - the room
// Returns:  nothing
// Reads:    arguments only
// Writes:   marks
// ----------------------------------------------------------------------------
static void
plan_lay_walls(u8 marks[PLAN_SIZE][PLAN_SIZE],
               const PlanRoom *room)
{
    for (s32 y = room->min_y; y <= room->max_y; ++y)
    {
        for (s32 x = room->min_x; x <= room->max_x; ++x)
        {
            if (x == room->min_x || x == room->max_x || y == room->min_y || y == room->max_y)
            {
                marks[y][x] = (u8)PLAN_MARK_WALL;
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Function: plan_lay_door
// Purpose:  Marks a door in the walls of one storey.
// Params:   marks - the storey's marks, by Y, then X
//           door  - the door
// Returns:  nothing
// Reads:    arguments only
// Writes:   marks
// ----------------------------------------------------------------------------
static void
plan_lay_door(u8 marks[PLAN_SIZE][PLAN_SIZE],
              const PlanDoor *door)
{
    for (s32 width = 0; width < CONSTRUCTION_DOOR_WIDTH; ++width)
    {
        marks[door->y + (door->axis == AXIS_Y ? width : 0)][door->x + (door->axis == AXIS_X ? width : 0)] = (u8)PLAN_MARK_DOOR;
    }
}

// ----------------------------------------------------------------------------
// Function: plan_door_is_on_room
// Purpose:  Tests whether a door lies in the walls of a room, away from its corners.
// Params:   door - the door
//           room - the room
// Returns:  true when it does.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
plan_door_is_on_room(const PlanDoor *door,
                     const PlanRoom *room)
{
    const s32 last_x = door->x + (door->axis == AXIS_X ? CONSTRUCTION_DOOR_WIDTH - 1 : 0);
    const s32 last_y = door->y + (door->axis == AXIS_Y ? CONSTRUCTION_DOOR_WIDTH - 1 : 0);

    return door->axis == AXIS_X
        ? (door->y == room->min_y || door->y == room->max_y) && door->x > room->min_x && last_x < room->max_x
        : (door->x == room->min_x || door->x == room->max_x) && door->y > room->min_y && last_y < room->max_y;
}

// ----------------------------------------------------------------------------
// Function: plan_make
// Purpose:  Lays out a building: a first room, rooms added on to it, each with a door
//           to the room it was added to, a door to the outside, sometimes a room upstairs
//           over one of them, and the nation's insignia set into some outer walls.
// Params:   plan       - receives the plan
//           population - source of random numbers
// Returns:  nothing
// Reads:    CONSTRUCTION constants
// Writes:   plan, population.random
// ----------------------------------------------------------------------------
static void
plan_make(Plan *plan,
          Population *population)
{
    Random *random = &population->random;

    memset(plan, 0, sizeof(*plan));

    const s32 size_x = random_uniform_s32(random, CONSTRUCTION_FIRST_ROOM_MIN, CONSTRUCTION_FIRST_ROOM_MAX);
    const s32 size_y = random_uniform_s32(random, CONSTRUCTION_FIRST_ROOM_MIN, CONSTRUCTION_FIRST_ROOM_MAX);

    plan->room[0].min_x = random_uniform_s32(random, 4, PLAN_SIZE - size_x - 4);
    plan->room[0].min_y = random_uniform_s32(random, 4, PLAN_SIZE - size_y - 4);
    plan->room[0].max_x = plan->room[0].min_x + size_x - 1;
    plan->room[0].max_y = plan->room[0].min_y + size_y - 1;
    plan->room_count = 1;

    const s32 room_target = random_uniform_s32(random, 2, CONSTRUCTION_ROOM_MAX);

    for (s32 attempt = 0; attempt < CONSTRUCTION_ROOM_ATTEMPTS * CONSTRUCTION_ROOM_MAX && plan->room_count < room_target; ++attempt)
    {
        plan_try_add_room(plan, population);
    }

    // A first room has clear wall on every side it has nothing added to, so one with few
    // rooms can always take a door. If added rooms close every side, the last of them goes.
    while (!plan_add_outer_door(plan))
    {
        --plan->room_count;
        --plan->door_count;
    }

    // The door to the outside is the last one; the others lie between rooms.
    const s32 inner_door_count = plan->door_count - 1;

    plan->upper_room = TABLE_ROW_NONE;

    if (random_uniform_s32(random, 0, 99) < CONSTRUCTION_UPPER_ROOM_PERCENT)
    {
        plan->upper_room = random_uniform_s32(random, 0, plan->room_count - 1);
    }

    for (s32 room = 0; room < plan->room_count; ++room)
    {
        plan_lay_walls(plan->ground, &plan->room[room]);
    }

    for (s32 row = 0; row < plan->door_count; ++row)
    {
        plan_lay_door(plan->ground, &plan->door[row]);
    }

    if (plan->upper_room != TABLE_ROW_NONE)
    {
        plan_lay_walls(plan->upper, &plan->room[plan->upper_room]);

        // A door over each one between rooms opens on to the floor over the room next door,
        // so that every part of that floor stays joined to the ladder inside.
        for (s32 row = 0; row < inner_door_count; ++row)
        {
            if (plan_door_is_on_room(&plan->door[row], &plan->room[plan->upper_room]))
            {
                plan_lay_door(plan->upper, &plan->door[row]);
            }
        }
    }

    // The first room always shows who built the building, and the others sometimes do.
    for (s32 room = 0; room < plan->room_count; ++room)
    {
        if (room > 0 && random_uniform_s32(random, 0, 99) >= CONSTRUCTION_INSIGNIA_PERCENT)
        {
            continue;
        }

        for (s32 side = 0; side < PLAN_SIDE_COUNT; ++side)
        {
            s32 x;
            s32 y;
            s32 axis;

            if (plan_find_outer_wall(plan, room, side, 1, &x, &y, &axis))
            {
                plan->ground[y][x] = (u8)PLAN_MARK_INSIGNIA;

                break;
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Function: construction_add_walls
// Purpose:  Adds a slice for each wall column of one storey of a building.
// Params:   population  - population database
//           structure   - row of the building
//           marks       - the storey's marks, by Y, then X
//           origin      - where the first column of the grid lies, on the storey's lowest
//                         open layer
//           stage       - stage of the slices
//           stand_floor - floor the storey stands on
//           wall_block  - block of the walls
//           base_block  - block of the bottom course of the walls
// Returns:  nothing
// Reads:    arguments only
// Writes:   population.structure_slice
// ----------------------------------------------------------------------------
static void
construction_add_walls(Population *population,
                       const s32 structure,
                       const u8 marks[PLAN_SIZE][PLAN_SIZE],
                       const IVec3 origin,
                       const s32 stage,
                       const s32 stand_floor,
                       const BlockType wall_block,
                       const BlockType base_block)
{
    StructureSliceTable *slice = &population->structure_slice;

    for (s32 y = 0; y < PLAN_SIZE; ++y)
    {
        for (s32 x = 0; x < PLAN_SIZE; ++x)
        {
            const u8 mark = marks[y][x];

            if (mark == PLAN_MARK_EMPTY)
            {
                continue;
            }

            const int is_door = mark == PLAN_MARK_DOOR;
            const s32 row = structure_slice_table_insert(
                slice,
                structure,
                SLICE_KIND_WALL,
                ivec3_make(origin.x + x, origin.y + y, origin.z + (is_door ? CONSTRUCTION_DOOR_HEIGHT : 0)),
                FLOOR_HEIGHT - (is_door ? CONSTRUCTION_DOOR_HEIGHT : 0),
                stand_floor,
                (u8)stage,
                is_door ? wall_block : base_block,
                wall_block
            );

            if (mark == PLAN_MARK_INSIGNIA)
            {
                slice->insignia_z[row] = origin.z + CONSTRUCTION_INSIGNIA_LAYER;
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Function: construction_add_ladder
// Purpose:  Adds the slice of a ladder from one floor to the next.
// Params:   population  - population database
//           structure   - row of the building
//           x           - column along X
//           y           - column along Y
//           stand_floor - floor the ladder starts on
//           stage       - stage of the slice
//           direction   - wall of its cell the ladder is mounted on
// Returns:  nothing
// Reads:    arguments only
// Writes:   population.structure_slice
// ----------------------------------------------------------------------------
static void
construction_add_ladder(Population *population,
                        const s32 structure,
                        const s32 x,
                        const s32 y,
                        const s32 stand_floor,
                        const s32 stage,
                        const u8 direction)
{
    const s32 row = structure_slice_table_insert(
        &population->structure_slice,
        structure,
        SLICE_KIND_LADDER,
        ivec3_make(x, y, world_get_height(stand_floor) + 1),
        FLOOR_SIZE_Z + WALK_CLEARANCE_Z,
        stand_floor,
        (u8)stage,
        (BlockType)BLOCK_TYPE_NONE,
        (BlockType)BLOCK_TYPE_NONE
    );

    population->structure_slice.ladder_direction[row] = direction;
}

// ----------------------------------------------------------------------------
// Function: construction_add_floor
// Purpose:  Adds a slice of one block for each cell of the floor over a room, unless a
//           slice has already covered it, leaving the way up a ladder open. It is built
//           by agents standing on that floor.
// Params:   population  - population database
//           structure   - row of the building
//           room        - the room, in the cells of the grid
//           covered     - the columns already covered, by Y, then X
//           origin      - where the first column of the grid lies, at the floor's slab
//           stand_floor - floor being built
//           stage       - stage of the slices
//           ladder_x    - column of the ladder along X, in the cells of the grid
//           ladder_y    - column of the ladder along Y, in the cells of the grid
//           block_type  - block of the floor
// Returns:  nothing
// Reads:    arguments only
// Writes:   population.structure_slice, covered
// ----------------------------------------------------------------------------
static void
construction_add_floor(Population *population,
                       const s32 structure,
                       const PlanRoom *room,
                       u8 covered[PLAN_SIZE][PLAN_SIZE],
                       const IVec3 origin,
                       const s32 stand_floor,
                       const s32 stage,
                       const s32 ladder_x,
                       const s32 ladder_y,
                       const BlockType block_type)
{
    for (s32 y = room->min_y; y <= room->max_y; ++y)
    {
        for (s32 x = room->min_x; x <= room->max_x; ++x)
        {
            if (covered[y][x] || (x == ladder_x && y == ladder_y))
            {
                continue;
            }

            covered[y][x] = 1;

            structure_slice_table_insert(
                &population->structure_slice,
                structure,
                SLICE_KIND_FLOOR,
                ivec3_make(origin.x + x, origin.y + y, origin.z),
                1,
                stand_floor,
                (u8)stage,
                block_type,
                block_type
            );
        }
    }
}

// ----------------------------------------------------------------------------
// Function: construction_start_structure
// Purpose:  Starts a nation's next building, on its next free plot: plans it and adds
//           its slices, stage by stage, to the construction tables.
// Params:   population - population database
//           nation     - nation to build for
//           plot       - plot to build on
// Returns:  The row of the building.
// Reads:    nation_get_plot_bounds
// Writes:   population.structure, population.structure_slice, population.random
// ----------------------------------------------------------------------------
static s32
construction_start_structure(Population *population,
                             const NationType nation,
                             const s32 plot)
{
    // Too big for the stack, and never used by two at once.
    static Plan plan;
    static u8 covered[PLAN_SIZE][PLAN_SIZE];

    StructureTable *structure = &population->structure;
    StructureSliceTable *slice = &population->structure_slice;
    const IBounds2 bounds = nation_get_plot_bounds(nation, plot);
    const s32 origin_x = bounds.min.x + CONSTRUCTION_PLOT_MARGIN;
    const s32 origin_y = bounds.min.y + CONSTRUCTION_PLOT_MARGIN;
    const s32 next_floor = ROOF_FLOOR_NUMBER + 1;

    plan_make(&plan, population);

    const s32 row = structure_table_insert(structure, nation, slice->row_count);

    // Each building draws on three of the metals, whichever they are.
    const BlockType wall_block = (BlockType)(BLOCK_TYPE_METAL1 + random_uniform_s32(&population->random, 0, PLAN_METAL_COUNT - 1));
    const BlockType base_block = (BlockType)(BLOCK_TYPE_METAL1 + random_uniform_s32(&population->random, 0, PLAN_METAL_COUNT - 1));
    const BlockType floor_block = (BlockType)(BLOCK_TYPE_METAL1 + random_uniform_s32(&population->random, 0, PLAN_METAL_COUNT - 1));

    // The ladder comes up inside the room with the upper room over it, if there is one.
    const PlanRoom *ladder_room = &plan.room[plan.upper_room != TABLE_ROW_NONE ? plan.upper_room : 0];
    const s32 ladder_x = ladder_room->min_x + 1;
    const s32 ladder_y = ladder_room->min_y + 1;

    s32 top_min_x = plan.room[0].min_x;
    s32 top_min_y = plan.room[0].min_y;
    s32 top_max_x = plan.room[0].max_x;
    s32 top_max_y = plan.room[0].max_y;

    construction_add_walls(population, row, (const u8 (*)[PLAN_SIZE])plan.ground, ivec3_make(origin_x, origin_y, ROOF_Z + 1), PLAN_STAGE_WALLS, ROOF_FLOOR_NUMBER, wall_block, base_block);
    construction_add_ladder(population, row, origin_x + ladder_x, origin_y + ladder_y, ROOF_FLOOR_NUMBER, PLAN_STAGE_LADDER, (u8)DIRECTION_WEST);

    memset(covered, 0, sizeof(covered));

    for (s32 room = 0; room < plan.room_count; ++room)
    {
        top_min_x = s32_min(top_min_x, plan.room[room].min_x);
        top_min_y = s32_min(top_min_y, plan.room[room].min_y);
        top_max_x = s32_max(top_max_x, plan.room[room].max_x);
        top_max_y = s32_max(top_max_y, plan.room[room].max_y);

        construction_add_floor(population, row, &plan.room[room], covered, ivec3_make(origin_x, origin_y, world_get_height(next_floor)), next_floor, PLAN_STAGE_FLOOR, ladder_x, ladder_y, floor_block);
    }

    structure->top_min_x[row] = origin_x + top_min_x;
    structure->top_min_y[row] = origin_y + top_min_y;
    structure->top_max_x[row] = origin_x + top_max_x + 1;
    structure->top_max_y[row] = origin_y + top_max_y + 1;

    if (plan.upper_room != TABLE_ROW_NONE)
    {
        const PlanRoom *upper = &plan.room[plan.upper_room];
        const s32 upper_ladder_x = upper->max_x - 1;
        const s32 upper_ladder_y = upper->max_y - 1;

        structure->has_upper_room[row] = 1;
        structure->upper_min_x[row] = origin_x + upper->min_x;
        structure->upper_min_y[row] = origin_y + upper->min_y;
        structure->upper_max_x[row] = origin_x + upper->max_x + 1;
        structure->upper_max_y[row] = origin_y + upper->max_y + 1;

        construction_add_walls(population, row, (const u8 (*)[PLAN_SIZE])plan.upper, ivec3_make(origin_x, origin_y, world_get_height(next_floor) + 1), PLAN_STAGE_UPPER_WALLS, next_floor, wall_block, base_block);
        construction_add_ladder(population, row, origin_x + upper_ladder_x, origin_y + upper_ladder_y, next_floor, PLAN_STAGE_UPPER_LADDER, (u8)DIRECTION_EAST);

        memset(covered, 0, sizeof(covered));

        construction_add_floor(population, row, upper, covered, ivec3_make(origin_x, origin_y, world_get_height(next_floor + 1)), next_floor + 1, PLAN_STAGE_UPPER_FLOOR, upper_ladder_x, upper_ladder_y, floor_block);
    }

    structure->slice_count[row] = slice->row_count - structure->first_slice[row];

    return row;
}

// ----------------------------------------------------------------------------
// Function: construction_count_structures
// Purpose:  Counts the buildings a nation has started.
// Params:   population - population database
//           nation     - nation to count
// Returns:  The number of buildings.
// Reads:    population.structure
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_count_structures(const Population *population,
                              const NationType nation)
{
    const StructureTable *structure = &population->structure;
    s32 count = 0;

    for (s32 row = 0; row < structure->row_count; ++row)
    {
        count += structure->nation_type[row] == (u8)nation;
    }

    return count;
}

// ----------------------------------------------------------------------------
// Function: construction_find_unfinished
// Purpose:  Finds the building a nation is working on.
// Params:   population - population database
//           nation     - nation to query
// Returns:  The row of the building, or TABLE_ROW_NONE when it has none unfinished.
// Reads:    population.structure
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_find_unfinished(const Population *population,
                             const NationType nation)
{
    const StructureTable *structure = &population->structure;

    for (s32 row = 0; row < structure->row_count; ++row)
    {
        if (structure->nation_type[row] == (u8)nation && !structure->is_complete[row])
        {
            return row;
        }
    }

    return TABLE_ROW_NONE;
}

// Documented in src/app/construction.h.
void
construction_return_load(Population *population,
                         const s32 row,
                         const s32 actor_row)
{
    InventoryTable *inventory = &population->inventory;
    const s32 inventory_row = inventory_table_find_row(inventory, population->tasks.actor_id[row]);
    const s32 index = inventory_table_find_type(inventory, inventory_row, ITEM_TYPE_PLATING);

    if (index != TABLE_ROW_NONE)
    {
        population->nation_plating[population->actor.nation_type[actor_row]] += inventory->item[inventory_row * INVENTORY_CAPACITY + index].quantity;

        inventory_table_remove(inventory, inventory_row, index);
    }
}

// Documented in src/app/construction.h.
int
construction_nation_has_work(const Population *population,
                             const NationType nation)
{
    return construction_find_unfinished(population, nation) != TABLE_ROW_NONE ||
        construction_count_structures(population, nation) < CONSTRUCTION_PLOT_COUNT;
}

// Documented in src/app/construction.h.
int
construction_block_is_built(const Population *population,
                            const BlockType block_type)
{
    const StructureSliceTable *slice = &population->structure_slice;

    for (s32 row = 0; row < slice->row_count; ++row)
    {
        if (slice->insignia_block[row] == block_type)
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_station_stands
// Purpose:  Tests whether a nation's plating station stands.
// Params:   world  - the world to read
//           nation - nation to query
// Returns:  true when it does.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_station_stands(const World *world,
                            const NationType nation)
{
    const IVec3 cell = nation_get_plating_station_cell(nation);

    return world_get_block_type(world, cell.x, cell.y, cell.z) == BLOCK_TYPE_PLATING_STATION;
}

// ----------------------------------------------------------------------------
// Function: construction_try_finish_station
// Purpose:  Stands a nation's plating station once it has taken all of its parts and
//           nobody is in the way.
// Params:   world      - the world to edit
//           population - population database
//           nation     - nation to query
// Returns:  nothing
// Reads:    population.nation_station_parts, actor.position, actor.collider_radius
// Writes:   population.nation_station_parts, world blocks
// ----------------------------------------------------------------------------
static void
construction_try_finish_station(World *world,
                                Population *population,
                                const NationType nation)
{
    const IVec3 cell = nation_get_plating_station_cell(nation);

    if (population->nation_station_parts[nation] >= PLATING_STATION_PARTS &&
        !world_is_solid(world, cell.x, cell.y, cell.z) &&
        !held_block_cell_is_occupied(&population->actor, cell.x, cell.y, cell.z))
    {
        world_edit_block(world, cell.x, cell.y, cell.z, (BlockType)BLOCK_TYPE_PLATING_STATION);

        population->nation_station_parts[nation] = 0;
    }
}

// ----------------------------------------------------------------------------
// Function: construction_slice_is_chosen
// Purpose:  Tests whether another agent has taken on a slice.
// Params:   population - population database
//           row        - row of the asking agent in the task table
//           slice      - row of the slice
// Returns:  true when another agent's task is about the slice.
// Reads:    population.tasks
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_slice_is_chosen(const Population *population,
                             const s32 row,
                             const s32 slice)
{
    const TaskTable *tasks = &population->tasks;

    for (s32 other = 0; other < tasks->row_count; ++other)
    {
        for (s32 index = 0; other != row && index < tasks->task_count[other]; ++index)
        {
            const s32 offset = other * TASK_CAPACITY + index;

            if ((tasks->type[offset] == TASK_TYPE_BUILD_SLICE || tasks->type[offset] == TASK_TYPE_FORM_SLICE) && tasks->x[offset] == slice)
            {
                return true;
            }
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_find_current_stage
// Purpose:  Finds the stage of a building whose slices can be started now: the first
//           with any still to build.
// Params:   population - population database
//           structure  - row of the building
// Returns:  The stage, or TABLE_ROW_NONE when every slice is built.
// Reads:    population.structure, population.structure_slice
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_find_current_stage(const Population *population,
                                const s32 structure)
{
    const StructureSliceTable *slice = &population->structure_slice;
    const s32 first = population->structure.first_slice[structure];
    const s32 count = population->structure.slice_count[structure];
    s32 stage = TABLE_ROW_NONE;

    for (s32 row = first; row < first + count; ++row)
    {
        if (!slice->is_built[row] && (stage == TABLE_ROW_NONE || slice->stage[row] < stage))
        {
            stage = slice->stage[row];
        }
    }

    return stage;
}

// ----------------------------------------------------------------------------
// Function: construction_column_is_needed
// Purpose:  Tests whether the building's current stage needs a wall where an agent on a
//           floor would stand in a column. An agent there is in the way and, once the
//           walls either side of it are up, walled in. The walls of later stages are
//           no concern yet: the floor under them has to be walked on to be finished.
// Params:   population - population database
//           structure  - row of the building
//           x          - column along X
//           y          - column along Y
//           floor      - floor of the agent
// Returns:  true when a slice not yet built would fill the space there.
// Reads:    population.structure, population.structure_slice
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_column_is_needed(const Population *population,
                              const s32 structure,
                              const s32 x,
                              const s32 y,
                              const s32 floor)
{
    const StructureSliceTable *slice = &population->structure_slice;
    const s32 first = population->structure.first_slice[structure];
    const s32 count = population->structure.slice_count[structure];
    const s32 feet = world_get_height(floor) + 1;
    const s32 stage = construction_find_current_stage(population, structure);

    for (s32 row = first; row < first + count; ++row)
    {
        if (!slice->is_built[row] && slice->stage[row] == stage && slice->kind[row] == SLICE_KIND_WALL && slice->x[row] == x && slice->y[row] == y &&
            slice->stand_floor[row] == floor && slice->z_min[row] < feet + WALK_CLEARANCE_Z)
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_find_stand
// Purpose:  Finds where an agent can stand to build a slice: the nearest standable
//           column around it, on the slice's floor, where the building does not still
//           need a wall. A block of floor is laid straight on from what already stands.
// Params:   world      - the world to read
//           population - population database
//           actor_row  - row of the agent
//           slice      - row of the slice
//           found_x    - receives the column along X
//           found_y    - receives the column along Y
// Returns:  false when there is nowhere to stand yet.
// Reads:    world.cell.block_type, population.structure_slice, actor.position
// Writes:   found_x, found_y
// ----------------------------------------------------------------------------
static int
construction_find_stand(const World *world,
                        const Population *population,
                        const s32 actor_row,
                        const s32 slice,
                        s32 *found_x,
                        s32 *found_y)
{
    const StructureSliceTable *table = &population->structure_slice;
    const ActorTable *actor = &population->actor;
    const s32 structure = table->structure[slice];
    const s32 x = table->x[slice];
    const s32 y = table->y[slice];
    const s32 floor = table->stand_floor[slice];
    const int is_floor = table->kind[slice] == SLICE_KIND_FLOOR;
    const s32 reach_max = is_floor ? 1 : PLAN_REACH;

    for (s32 reach = 1; reach <= reach_max; ++reach)
    {
        f32 best = f32_infinity();

        for (s32 cell_y = y - reach; cell_y <= y + reach; ++cell_y)
        {
            for (s32 cell_x = x - reach; cell_x <= x + reach; ++cell_x)
            {
                const s32 far_x = s32_max(x - cell_x, cell_x - x);
                const s32 far_y = s32_max(y - cell_y, cell_y - y);

                // Routes do not cut corners, so a diagonal block of floor could be left
                // with no way on to it.
                if (s32_max(far_x, far_y) != reach || (is_floor && far_x + far_y != 1) ||
                    !world_is_standable(world, cell_x, cell_y, floor) ||
                    construction_column_is_needed(population, structure, cell_x, cell_y, floor))
                {
                    continue;
                }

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

        if (best < f32_infinity())
        {
            return true;
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: construction_choose_slice
// Purpose:  Chooses the slice an agent takes on next: of the current stage's slices that
//           nobody else has taken and that can be reached, the nearest.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
//           structure  - row of the building
// Returns:  The row of the slice, or TABLE_ROW_NONE when none can be started.
// Reads:    population.structure_slice, population.tasks, world.cell.block_type,
//           actor.position
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_choose_slice(const World *world,
                          const Population *population,
                          const s32 row,
                          const s32 actor_row,
                          const s32 structure)
{
    const StructureSliceTable *slice = &population->structure_slice;
    const ActorTable *actor = &population->actor;
    const s32 first = population->structure.first_slice[structure];
    const s32 count = population->structure.slice_count[structure];
    const s32 stage = construction_find_current_stage(population, structure);
    s32 best = TABLE_ROW_NONE;
    f32 best_distance = f32_infinity();

    if (stage == TABLE_ROW_NONE)
    {
        return TABLE_ROW_NONE;
    }

    for (s32 slice_row = first; slice_row < first + count; ++slice_row)
    {
        if (slice->stage[slice_row] != stage || slice->is_built[slice_row])
        {
            continue;
        }

        const f32 dx = (f32)slice->x[slice_row] + 0.5f - actor->position[AXIS_X][actor_row];
        const f32 dy = (f32)slice->y[slice_row] + 0.5f - actor->position[AXIS_Y][actor_row];
        const f32 distance = dx * dx + dy * dy;
        s32 x;
        s32 y;

        if (distance < best_distance &&
            !construction_slice_is_chosen(population, row, slice_row) &&
            construction_find_stand(world, population, actor_row, slice_row, &x, &y))
        {
            best = slice_row;
            best_distance = distance;
        }
    }

    return best;
}

// ----------------------------------------------------------------------------
// Function: construction_get_building
// Purpose:  Finds the building a nation is working on, starting one on its next plot
//           if it has none under way.
// Params:   population - population database
//           nation     - nation to query
// Returns:  The row of the building, or TABLE_ROW_NONE when every plot has one.
// Reads:    population.structure
// Writes:   see construction_start_structure
// ----------------------------------------------------------------------------
static s32
construction_get_building(Population *population,
                          const NationType nation)
{
    const s32 unfinished = construction_find_unfinished(population, nation);

    if (unfinished != TABLE_ROW_NONE)
    {
        return unfinished;
    }

    const s32 count = construction_count_structures(population, nation);

    return count < CONSTRUCTION_PLOT_COUNT ? construction_start_structure(population, nation, count) : TABLE_ROW_NONE;
}

// ----------------------------------------------------------------------------
// Function: construction_count_fetchers
// Purpose:  Counts the other agents of a nation already on their way with a server
//           block, or to fetch one.
// Params:   population - population database
//           row        - row of the asking agent in the task table
//           nation     - nation to count
// Returns:  The number of agents.
// Reads:    population.tasks, actor.held_block, actor.nation_type
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
construction_count_fetchers(const Population *population,
                            const s32 row,
                            const NationType nation)
{
    const TaskTable *tasks = &population->tasks;
    const ActorTable *actor = &population->actor;
    s32 count = 0;

    for (s32 other = 0; other < tasks->row_count; ++other)
    {
        const s32 actor_row = actor_table_find_row(actor, tasks->actor_id[other]);
        int is_fetching = block_get_components(actor->held_block[actor_row]) > 0;

        for (s32 index = 0; index < tasks->task_count[other]; ++index)
        {
            is_fetching = is_fetching || tasks->type[other * TASK_CAPACITY + index] == TASK_TYPE_TAKE_BLOCK;
        }

        count += other != row && actor->nation_type[actor_row] == (u8)nation && is_fetching;
    }

    return count;
}

// ----------------------------------------------------------------------------
// Function: construction_append_pause
// Purpose:  Has an agent wait a little before it looks again for something to do.
// Params:   population - population database
//           row        - row of the agent in the task table
// Returns:  nothing
// Reads:    nothing
// Writes:   population.tasks
// ----------------------------------------------------------------------------
static void
construction_append_pause(Population *population,
                          const s32 row)
{
    task_table_append(&population->tasks, row, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, CONSTRUCTION_IDLE_STEPS);
}

// ----------------------------------------------------------------------------
// Function: construction_find_cheapest_pile
// Purpose:  Finds the stash pile of a nation whose top block is worth the least. Even
//           the cheapest block gives plenty of plating, and the dear ones buy far more
//           at the trader.
// Params:   world   - the world to read
//           nation  - nation whose temple is meant
//           found_x - receives the spot along X
//           found_y - receives the spot along Y
// Returns:  false when the nation has no server blocks in its piles.
// Reads:    world.cell.block_type
// Writes:   found_x, found_y
// ----------------------------------------------------------------------------
static int
construction_find_cheapest_pile(const World *world,
                                const NationType nation,
                                s32 *found_x,
                                s32 *found_y)
{
    s32 best = 0;

    for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
    {
        s32 x;
        s32 y;

        if (!scavenge_get_stash_spot(nation, spot, &x, &y))
        {
            continue;
        }

        const s32 z = scavenge_find_top_resource(world, x, y, ROOF_FLOOR_NUMBER);

        if (z >= 0)
        {
            const s32 components = block_get_components(world_get_block_type(world, x, y, z));

            if (best == 0 || components < best)
            {
                best = components;
                *found_x = x;
                *found_y = y;
            }
        }
    }

    return best > 0;
}

// ----------------------------------------------------------------------------
// Function: construction_append_fetch
// Purpose:  Has an agent get a server block: from the platform or a pile when there is
//           one and not too many others are at it already, and otherwise by scavenging
//           for one on the floor just below the roof.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    world.cell.block_type, actor.position
// Writes:   population.tasks
// ----------------------------------------------------------------------------
static void
construction_append_fetch(const World *world,
                          Population *population,
                          const s32 row,
                          const s32 actor_row)
{
    const ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];
    s32 x;
    s32 y;

    if (!trade_find_platform_stock(world, nation, &x, &y) && !construction_find_cheapest_pile(world, nation, &x, &y))
    {
        // The floor just below the roof holds the basic server blocks, and is the nearest.
        const s32 floor_number = ROOF_FLOOR_NUMBER - 1;

        if (world_get_floor((s32)f32_floor(actor->position[AXIS_Z][actor_row])) != floor_number)
        {
            const IVec2 rim = world_get_elevator_rim(world_find_nearest_elevator_access(actor->position[AXIS_X][actor_row], actor->position[AXIS_Y][actor_row]));

            task_table_append(&population->tasks, row, TASK_TYPE_WALK, rim.x, rim.y, floor_number, 0);
        }

        task_table_append(&population->tasks, row, TASK_TYPE_SEARCH_RESOURCE, 0, 0, floor_number, 0);

        return;
    }

    if (construction_count_fetchers(population, row, nation) >= CONSTRUCTION_FETCHERS_MAX)
    {
        construction_append_pause(population, row);
        return;
    }

    s32 beside_x;
    s32 beside_y;

    if (!scavenge_find_beside(world, actor, actor_row, x, y, ROOF_FLOOR_NUMBER, &beside_x, &beside_y))
    {
        construction_append_pause(population, row);
        return;
    }

    task_table_append(&population->tasks, row, TASK_TYPE_WALK, beside_x, beside_y, ROOF_FLOOR_NUMBER, 0);
    task_table_append(&population->tasks, row, TASK_TYPE_TAKE_BLOCK, x, y, ROOF_FLOOR_NUMBER, 0);
}

// ----------------------------------------------------------------------------
// Function: construction_append_station_task
// Purpose:  Has an agent go beside its nation's plating station, or where it is to
//           stand, and do a task there.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
//           type       - task to do there
// Returns:  nothing
// Reads:    world.cell.block_type, actor.position, actor.nation_type
// Writes:   population.tasks
// ----------------------------------------------------------------------------
static void
construction_append_station_task(const World *world,
                                 Population *population,
                                 const s32 row,
                                 const s32 actor_row,
                                 const TaskType type)
{
    const ActorTable *actor = &population->actor;
    const IVec3 cell = nation_get_plating_station_cell(actor->nation_type[actor_row]);
    s32 beside_x;
    s32 beside_y;

    if (!scavenge_find_beside(world, actor, actor_row, cell.x, cell.y, ROOF_FLOOR_NUMBER, &beside_x, &beside_y))
    {
        construction_append_pause(population, row);
        return;
    }

    task_table_append(&population->tasks, row, TASK_TYPE_WALK, beside_x, beside_y, ROOF_FLOOR_NUMBER, 0);
    task_table_append(&population->tasks, row, type, 0, 0, ROOF_FLOOR_NUMBER, 0);
}

// Documented in src/app/construction.h.
int
construction_plan(World *world,
                  Population *population,
                  const s32 row,
                  const s32 actor_row)
{
    const ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];
    const BlockType held_block = actor->held_block[actor_row];

    construction_try_finish_station(world, population, nation);

    const int station_stands = construction_station_stands(world, nation);

    if (held_block != BLOCK_TYPE_NONE)
    {
        if (block_get_components(held_block) > 0 && construction_nation_has_work(population, nation))
        {
            // The station has all its parts and only waits for someone to move off its cell.
            if (!station_stands && population->nation_station_parts[nation] >= PLATING_STATION_PARTS)
            {
                construction_append_pause(population, row);
            }
            else
            {
                construction_append_station_task(world, population, row, actor_row, station_stands ? TASK_TYPE_RECOVER_PLATING : TASK_TYPE_RAISE_STATION);
            }
        }
        else
        {
            scavenge_append_stash_tasks(population, row, actor_row);
        }

        return true;
    }

    if (trade_agent_carries_provisions(population, actor->actor_id[actor_row]))
    {
        trade_append_store_tasks(world, population, row, actor_row);
        return true;
    }

    if (need_append_consume_tasks(world, population, row, actor_row))
    {
        return true;
    }

    if (!construction_nation_has_work(population, nation))
    {
        return false;
    }

    if (!station_stands)
    {
        // Parts already delivered may be waiting on someone standing in the way.
        if (population->nation_station_parts[nation] >= PLATING_STATION_PARTS)
        {
            construction_append_pause(population, row);
        }
        else
        {
            construction_append_fetch(world, population, row, actor_row);
        }

        return true;
    }

    if (population->nation_plating[nation] < PLATING_PER_BLOCK)
    {
        construction_append_fetch(world, population, row, actor_row);
        return true;
    }

    const s32 structure = construction_get_building(population, nation);

    // The parts of a whole slice first: a slice is never begun without them.
    const s32 slice = structure == TABLE_ROW_NONE ? (s32)TABLE_ROW_NONE : construction_choose_slice(world, population, row, actor_row, structure);

    if (slice == TABLE_ROW_NONE)
    {
        construction_append_pause(population, row);
        return true;
    }

    if (population->nation_plating[nation] < population->structure_slice.height[slice] * PLATING_PER_BLOCK)
    {
        construction_append_fetch(world, population, row, actor_row);
        return true;
    }

    construction_append_station_task(world, population, row, actor_row, TASK_TYPE_FORM_SLICE);

    // The slice is the agent's from here on, so that no two take the same one.
    if (population->tasks.type[row * TASK_CAPACITY + population->tasks.task_count[row] - 1] == TASK_TYPE_FORM_SLICE)
    {
        population->tasks.x[row * TASK_CAPACITY + population->tasks.task_count[row] - 1] = slice;
    }

    return true;
}

// Documented in src/app/construction.h.
const char *
construction_describe_work(const Population *population,
                           const s32 actor_id)
{
    const TaskTable *tasks = &population->tasks;
    const s32 row = task_table_find_row(tasks, actor_id);

    if (row == TABLE_ROW_NONE)
    {
        return NULL;
    }

    for (s32 index = 0; index < tasks->task_count[row]; ++index)
    {
        switch (tasks->type[row * TASK_CAPACITY + index])
        {
            case TASK_TYPE_RAISE_STATION:
                return "I'm working this server block into our plating station.";

            case TASK_TYPE_RECOVER_PLATING:
                return "I'm taking this server block to be broken down into plating.";

            case TASK_TYPE_FORM_SLICE:
                return "I'm off to get the parts for the next piece of the building.";

            case TASK_TYPE_BUILD_SLICE:
                return "I'm building up this piece of our new building.";

            default:
                break;
        }
    }

    return NULL;
}

// Documented in src/app/construction.h.
TaskStatus
construction_update_raise(World *world,
                          Population *population,
                          const s32 row,
                          const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];

    // A station with all its parts needs no more, and this block can go to plating once it
    // stands.
    if (construction_station_stands(world, nation) ||
        block_get_components(actor->held_block[actor_row]) == 0 ||
        population->nation_station_parts[nation] >= PLATING_STATION_PARTS)
    {
        return TASK_STATUS_DONE;
    }

    if (++tasks->counter[row * TASK_CAPACITY] < CONSTRUCTION_RAISE_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    actor->held_block[actor_row] = (BlockType)BLOCK_TYPE_NONE;
    population->nation_station_parts[nation] += 1;

    construction_try_finish_station(world, population, nation);

    return TASK_STATUS_DONE;
}

// Documented in src/app/construction.h.
TaskStatus
construction_update_recover(World *world,
                            Population *population,
                            const s32 row,
                            const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];
    const s32 components = block_get_components(actor->held_block[actor_row]);

    if (!construction_station_stands(world, nation))
    {
        return TASK_STATUS_FAILED;
    }

    if (components == 0)
    {
        return TASK_STATUS_DONE;
    }

    if (++tasks->counter[row * TASK_CAPACITY] < CONSTRUCTION_RECOVER_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    actor->held_block[actor_row] = (BlockType)BLOCK_TYPE_NONE;
    population->nation_plating[nation] += components * PLATING_PER_COMPONENT;

    return TASK_STATUS_DONE;
}

// Documented in src/app/construction.h.
TaskStatus
construction_update_form(World *world,
                         Population *population,
                         const s32 row,
                         const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    ActorTable *actor = &population->actor;
    const NationType nation = actor->nation_type[actor_row];
    const s32 offset = row * TASK_CAPACITY;
    const s32 slice = tasks->x[offset];
    const s32 parts = population->structure_slice.height[slice] * PLATING_PER_BLOCK;

    // Someone else used the plating on the way here: there is no starting without it.
    if (!construction_station_stands(world, nation) || population->nation_plating[nation] < parts)
    {
        return TASK_STATUS_DONE;
    }

    if (++tasks->counter[offset] < CONSTRUCTION_FORM_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    Item plating = item_make(ITEM_TYPE_PLATING, ITEM_AMOUNT_START, ITEM_QUALITY_START);

    plating.quantity = parts;

    if (!inventory_table_add(&population->inventory, inventory_table_find_row(&population->inventory, tasks->actor_id[row]), plating))
    {
        return TASK_STATUS_DONE;
    }

    population->nation_plating[nation] -= parts;

    // Forming is over: this task becomes the one that builds the slice.
    task_table_pop_front(tasks, row);
    task_table_push_front(tasks, row, TASK_TYPE_BUILD_SLICE, slice, 0, ROOF_FLOOR_NUMBER, 0);

    return TASK_STATUS_RUNNING;
}

// ----------------------------------------------------------------------------
// Function: construction_finish_slice
// Purpose:  Marks a slice built and moves its building on: a finished ladder makes the
//           floor above part of the world, and when every slice is built the building
//           is finished.
// Params:   world      - the world to edit
//           population - population database
//           slice      - row of the slice
// Returns:  nothing
// Reads:    population.structure, population.structure_slice
// Writes:   population.structure, population.structure_slice; see
//           world_add_floor_above
// ----------------------------------------------------------------------------
static void
construction_finish_slice(World *world,
                          Population *population,
                          const s32 slice)
{
    StructureSliceTable *table = &population->structure_slice;
    StructureTable *structures = &population->structure;
    const s32 structure = table->structure[slice];

    table->is_built[slice] = 1;

    if (table->kind[slice] == SLICE_KIND_LADDER)
    {
        const int is_upper = table->stage[slice] == PLAN_STAGE_UPPER_LADDER;

        world_add_floor_above(
            world,
            is_upper
                ? ibounds2_make(structures->upper_min_x[structure], structures->upper_min_y[structure], structures->upper_max_x[structure], structures->upper_max_y[structure])
                : ibounds2_make(structures->top_min_x[structure], structures->top_min_y[structure], structures->top_max_x[structure], structures->top_max_y[structure]),
            table->x[slice],
            table->y[slice],
            table->stand_floor[slice],
            table->ladder_direction[slice]
        );
    }

    if (construction_find_current_stage(population, structure) == TABLE_ROW_NONE)
    {
        structures->is_complete[structure] = 1;
    }
}

// ----------------------------------------------------------------------------
// Function: construction_use_plating
// Purpose:  Uses up what one cell of a slice takes of the plating an agent carries.
// Params:   population - population database
//           row        - row of the agent in the task table
// Returns:  nothing
// Reads:    population.inventory
// Writes:   population.inventory
// ----------------------------------------------------------------------------
static void
construction_use_plating(Population *population,
                         const s32 row)
{
    InventoryTable *inventory = &population->inventory;
    const s32 inventory_row = inventory_table_find_row(inventory, population->tasks.actor_id[row]);
    const s32 index = inventory_table_find_type(inventory, inventory_row, ITEM_TYPE_PLATING);

    if (index != TABLE_ROW_NONE)
    {
        Item *plating = &inventory->item[inventory_row * INVENTORY_CAPACITY + index];

        plating->quantity -= PLATING_PER_BLOCK;

        if (plating->quantity <= 0)
        {
            inventory_table_remove(inventory, inventory_row, index);
        }
    }
}

// ----------------------------------------------------------------------------
// Function: construction_block_would_box_in
// Purpose:  Tests whether a block in a cell would leave an actor next to it with no way to
//           walk off. Routes do not cut corners, so an actor at the corner of a wall going
//           up can be shut in by the two cells either side of it.
// Params:   world      - the world to read
//           population - population database
//           x          - cell along X
//           y          - cell along Y
//           z          - cell along Z
// Returns:  true when the block would shut an actor in.
// Reads:    world.cell.block_type, actor.position
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
construction_block_would_box_in(const World *world,
                                const Population *population,
                                const s32 x,
                                const s32 y,
                                const s32 z)
{
    const ActorTable *actor = &population->actor;
    const s32 floor = world_get_floor(z);

    // Above an actor's head the block changes nothing about where it can walk.
    if (z >= world_get_height(floor) + 1 + WALK_CLEARANCE_Z || !world_is_standable(world, x, y, floor))
    {
        return false;
    }

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        const s32 actor_x = (s32)f32_floor(actor->position[AXIS_X][row]);
        const s32 actor_y = (s32)f32_floor(actor->position[AXIS_Y][row]);

        if (world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row])) != floor ||
            s32_max(actor_x - x, x - actor_x) + s32_max(actor_y - y, y - actor_y) != 1)
        {
            continue;
        }

        // A ladder is a way out in itself.
        int has_exit = world_is_ladder(world, actor_x, actor_y, world_get_height(floor) + 1);

        for (s32 direction = 0; direction < DIRECTION_UP && !has_exit; ++direction)
        {
            const s32 next_x = actor_x + DIRECTION_NORMAL[direction][AXIS_X];
            const s32 next_y = actor_y + DIRECTION_NORMAL[direction][AXIS_Y];

            has_exit = (next_x != x || next_y != y) && world_is_standable(world, next_x, next_y, floor);
        }

        if (!has_exit)
        {
            return true;
        }
    }

    return false;
}

// Documented in src/app/construction.h.
TaskStatus
construction_update_build(World *world,
                          Population *population,
                          const s32 row,
                          const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    ActorTable *actor = &population->actor;
    StructureSliceTable *table = &population->structure_slice;
    const NationType nation = actor->nation_type[actor_row];
    const s32 offset = row * TASK_CAPACITY;
    const s32 slice = tasks->x[offset];

    if (tasks->phase[offset] == 0)
    {
        s32 stand_x;
        s32 stand_y;

        // No way to it after all: nothing is started, and the parts go back.
        if (!construction_find_stand(world, population, actor_row, slice, &stand_x, &stand_y))
        {
            construction_return_load(population, row, actor_row);

            return TASK_STATUS_DONE;
        }

        tasks->phase[offset] = 1;

        task_table_push_front(tasks, row, TASK_TYPE_WALK, stand_x, stand_y, table->stand_floor[slice], 0);

        return TASK_STATUS_RUNNING;
    }

    const s32 x = table->x[slice];
    const s32 y = table->y[slice];
    const s32 z = table->z_min[slice] + tasks->counter[offset];

    if (table->kind[slice] == SLICE_KIND_LADDER)
    {
        ladder_table_add_span(&world->ladder, x, y, z, z + 1, table->ladder_direction[slice]);
    }
    else
    {
        // Someone is standing in the cell, or would be shut in by the block, which is only for
        // a moment: wait for them. Until the first block is down there is still time to
        // choose another slice.
        if (held_block_cell_is_occupied(actor, x, y, z) || construction_block_would_box_in(world, population, x, y, z))
        {
            if (tasks->counter[offset] == 0 && ++tasks->y[offset] > CONSTRUCTION_WAIT_MAX)
            {
                construction_return_load(population, row, actor_row);

                return TASK_STATUS_DONE;
            }

            task_table_push_front(tasks, row, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, CONSTRUCTION_WAIT_STEPS);

            return TASK_STATUS_RUNNING;
        }

        const int is_insignia = table->insignia_z[slice] == z;
        const BlockType block_type =
            is_insignia ? population->nation_insignia_block[nation] :
            tasks->counter[offset] == 0 ? table->base_block[slice] :
            table->block_type[slice];

        world_edit_block(world, x, y, z, block_type);

        if (is_insignia)
        {
            table->insignia_block[slice] = block_type;
        }
    }

    construction_use_plating(population, row);

    if (++tasks->counter[offset] >= table->height[slice])
    {
        construction_finish_slice(world, population, slice);

        return TASK_STATUS_DONE;
    }

    task_table_push_front(tasks, row, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, CONSTRUCTION_SET_STEPS);

    return TASK_STATUS_RUNNING;
}
