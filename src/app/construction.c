#include "app/construction.h"

#include <assert.h>
#include <string.h>

#include "app/constants.h"
#include "app/held_block.h"
#include "app/home.h"
#include "app/need.h"
#include "app/population.h"
#include "app/salvage.h"
#include "app/scavenge.h"
#include "app/task.h"
#include "app/trade.h"
#include "app/world.h"

#include "core/geometry.h"
#include "core/log.h"

void
structure_list_init(StructureList *list,
                    MemoryArena *arena,
                    const s32 capacity,
                    const s32 slice_capacity)
{
    memset(list, 0, sizeof(*list));

    list->structure = (Structure *)memory_arena_push(arena, sizeof(Structure), capacity);
    list->capacity = capacity;

    list->slice = (Slice *)memory_arena_push(arena, sizeof(Slice), slice_capacity);
    list->slice_capacity = slice_capacity;
}

Structure *
structure_list_add(StructureList *list,
                   const NationType nation_type,
                   const s32 first_slice)
{
    const s32 id = list->count;

    memory_require_room("structure", id + 1, list->capacity);

    Structure *structure = &list->structure[id];

    memset(structure, 0, sizeof(*structure));

    structure->id = id;
    structure->nation_type = (u8)nation_type;
    structure->first_slice = first_slice;
    structure->slice_count = 0;
    structure->is_complete = 0;
    structure->kind = (u8)STRUCTURE_KIND_ROOM;
    structure->cluster = id;
    structure->floor_number = ROOF_FLOOR_NUMBER;
    structure->parent = -1;
    structure->other = -1;
    structure->ladder_x = -1;
    structure->ladder_y = -1;
    structure->area_id = -1;
    structure->door_count = 0;
    structure->wall_block = (BlockType)BLOCK_TYPE_METAL1;
    structure->base_block = (BlockType)BLOCK_TYPE_METAL1;
    structure->floor_block = (BlockType)BLOCK_TYPE_METAL1;
    structure->is_joined = 0;

    for (s32 door = 0; door < STRUCTURE_DOOR_COUNT; ++door)
    {
        structure->door_axis[door] = (u8)AXIS_X;
    }

    list->count = id + 1;

    return structure;
}

Structure *
structure_list_find(const StructureList *list,
                    const s32 id)
{
    if (id < 0 || id >= list->count)
    {
        return NULL;
    }

    return &list->structure[id];
}

Slice *
structure_list_add_slice(StructureList *list,
                         const s32 structure,
                         const SliceKind kind,
                         const IVec3 cell,
                         const s32 height,
                         const s32 stand_floor,
                         const u8 stage,
                         const BlockType base_block,
                         const BlockType block_type)
{
    const s32 index = list->slice_count;

    memory_require_room("structure slice", index + 1, list->slice_capacity);

    Slice *slice = &list->slice[index];

    memset(slice, 0, sizeof(*slice));

    slice->structure = structure;
    slice->kind = (u8)kind;
    slice->x = cell.x;
    slice->y = cell.y;
    slice->z_min = cell.z;
    slice->height = height;
    slice->stand_floor = stand_floor;
    slice->stage = stage;
    slice->base_block = base_block;
    slice->block_type = block_type;
    slice->insignia_z = -1;
    slice->insignia_block = (BlockType)BLOCK_TYPE_NONE;
    slice->ladder_direction = 0;
    slice->is_post = 0;
    slice->window_part = (u8)WINDOW_PART_NONE;
    slice->is_built = 0;

    list->slice_count = index + 1;

    return slice;
}

static s32
structure_grid_get_side_square(const s32 value)
{
    return s32_max(0, s32_min(value / STRUCTURE_GRID_SQUARE_CELLS, STRUCTURE_GRID_SIDE - 1));
}

void
structure_grid_init(StructureGridIndex *index,
                    MemoryArena *arena,
                    const s32 capacity)
{
    index->first_index = (s32 *)memory_arena_push(arena, sizeof(s32), STRUCTURE_GRID_SQUARE_COUNT);
    index->next_index = (s32 *)memory_arena_push(arena, sizeof(s32), capacity);

    for (s32 square = 0; square < STRUCTURE_GRID_SQUARE_COUNT; ++square)
    {
        index->first_index[square] = INDEX_NONE;
    }
}

void
structure_grid_add(StructureGridIndex *index,
                   const s32 structure_id,
                   const IBounds2 bounds,
                   const s32 floor_number)
{
    if (
        bounds.max.x - bounds.min.x > STRUCTURE_GRID_REACH ||
        bounds.max.y - bounds.min.y > STRUCTURE_GRID_REACH ||
        floor_number < 0 ||
        floor_number >= FLOOR_COUNT
    )
    {
        LOG_FATAL("Project %d does not fit the structure grid", (int)structure_id);
    }

    const s32 square =
        structure_grid_get_side_square(bounds.min.x) +
        structure_grid_get_side_square(bounds.min.y) * STRUCTURE_GRID_SIDE +
        floor_number * STRUCTURE_GRID_SIDE * STRUCTURE_GRID_SIDE;

    index->next_index[structure_id] = index->first_index[square];
    index->first_index[square] = structure_id;
}

s32
structure_grid_find(const StructureGridIndex *index,
                    const StructureList *list,
                    const s32 floor_number,
                    const IBounds2 bounds,
                    Structure **found,
                    const s32 capacity)
{
    s32 count = 0;

    if (floor_number < 0 || floor_number >= FLOOR_COUNT)
    {
        return 0;
    }

    const s32 square_x_min = structure_grid_get_side_square(bounds.min.x - STRUCTURE_GRID_REACH);
    const s32 square_x_max = structure_grid_get_side_square(bounds.max.x - 1);
    const s32 square_y_min = structure_grid_get_side_square(bounds.min.y - STRUCTURE_GRID_REACH);
    const s32 square_y_max = structure_grid_get_side_square(bounds.max.y - 1);

    for (s32 square_y = square_y_min; square_y <= square_y_max; ++square_y)
    {
        for (s32 square_x = square_x_min; square_x <= square_x_max; ++square_x)
        {
            const s32 square = (
                square_x +
                square_y * STRUCTURE_GRID_SIDE +
                floor_number * STRUCTURE_GRID_SIDE * STRUCTURE_GRID_SIDE
            );

            for (
                s32 id = index->first_index[square];
                id != INDEX_NONE;
                id = index->next_index[id]
            )
            {
                memory_require_room("structure grid search", count + 1, capacity);

                Structure *structure = &list->structure[id];

                s32 at = count++;

                while (at > 0 && found[at - 1]->id > id)
                {
                    found[at] = found[at - 1];
                    --at;
                }

                found[at] = structure;
            }
        }
    }

    return count;
}

#define PLAN_REACH 4
#define PLAN_STAGE_PREPARE 0
#define PLAN_STAGE_WALLS 1
#define PLAN_STAGE_LADDER 2
#define PLAN_STAGE_ROOF 3
#define PLAN_SIDE_COUNT 4
#define PLAN_METAL_COUNT 5
#define PLAN_PARTS_ANY 0x7FFFFFFF
#define PLAN_ANCHOR_CAPACITY 512
#define PLAN_GROWTH_COUNT 4

typedef enum PlanGrowth
{
    PLAN_GROWTH_GROUND_ROOM,
    PLAN_GROWTH_UPPER_ROOM,
    PLAN_GROWTH_HALLWAY,
    PLAN_GROWTH_NEW_BUILDING
} PlanGrowth;

static const s32 PLAN_GROWTH_WEIGHT[PLAN_GROWTH_COUNT] =
{
    CONSTRUCTION_GROUND_ROOM_WEIGHT,
    CONSTRUCTION_UPPER_ROOM_WEIGHT,
    CONSTRUCTION_HALLWAY_WEIGHT,
    CONSTRUCTION_NEW_BUILDING_WEIGHT
};

typedef struct PlanDoor
{
    s32 x;
    s32 y;
    s32 axis;
    s32 link_x;
    s32 link_y;
    s32 far_x;
    s32 far_y;
} PlanDoor;

typedef struct PlanLayout
{
    StructureKind kind;
    IBounds2 bounds;
    s32 floor_number;
    s32 cluster;
    s32 parent;
    s32 other;
    PlanDoor door[STRUCTURE_DOOR_COUNT];
    s32 door_count;
    IVec2 opening[2 * CONSTRUCTION_DOOR_WIDTH];
    s32 opening_count;
    s32 ladder_x;
    s32 ladder_y;
    u8 ladder_direction;
    s32 axis;
    int starts_at_min;
} PlanLayout;

static IBounds2
construction_get_bounds(const Structure *structure)
{
    return ibounds2_make(
        structure->top_min_x,
        structure->top_min_y,
        structure->top_max_x,
        structure->top_max_y
    );
}

static IBounds2
construction_expand(const IBounds2 bounds,
                    const s32 margin)
{
    return ibounds2_make(
        bounds.min.x - margin,
        bounds.min.y - margin,
        bounds.max.x + margin,
        bounds.max.y + margin
    );
}

static int
construction_contains(const IBounds2 bounds,
                      const s32 x,
                      const s32 y)
{
    return x >= bounds.min.x && x < bounds.max.x && y >= bounds.min.y && y < bounds.max.y;
}

static int
construction_cell_is_reserved(const NationType nation,
                              const s32 x,
                              const s32 y)
{
    const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation]];
    const s32 edge_min = TOWER_BORDER + CONSTRUCTION_EDGE_MARGIN;
    const s32 edge_max = TOWER_BORDER + TOWER_SIZE - CONSTRUCTION_EDGE_MARGIN;

    if (x < edge_min || y < edge_min || x >= edge_max || y >= edge_max)
    {
        return true;
    }

    const s32 offset_x = 2 * x + 1 - 2 * WORLD_CENTER_S32;
    const s32 offset_y = 2 * y + 1 - 2 * WORLD_CENTER_S32;
    const s32 depth = offset_x * normal[AXIS_X] + offset_y * normal[AXIS_Y];
    const s32 along = offset_y * normal[AXIS_X] - offset_x * normal[AXIS_Y];
    const s32 along_abs = along < 0 ? -along : along;

    if (depth < 2 * CONSTRUCTION_DEPTH_MIN ||
        depth < along_abs + 2 * CONSTRUCTION_TERRITORY_MARGIN ||
        along_abs < ROOF_PATH_WIDTH)
    {
        return true;
    }

    const IVec3 station = nation_get_metalcrafting_cell(nation);
    const IVec3 salvage = nation_get_salvage_cell(nation);

    for (s32 provision = 0; provision < PROVISION_COUNT; ++provision)
    {
        const IVec3 cell = nation_get_provision_cell(nation, provision);

        if (
            construction_contains(
                construction_expand(
                    ibounds2_make(cell.x, cell.y, cell.x + 1, cell.y + 1),
                    CONSTRUCTION_GROUND_MARGIN
                ),
                x,
                y
            )
        )
        {
            return true;
        }
    }

    if (
        construction_contains(
            construction_expand(nation_get_temple_bounds(nation), CONSTRUCTION_GROUND_MARGIN),
            x,
            y
        ) ||
        construction_contains(
            construction_expand(nation_get_yard_bounds(nation), CONSTRUCTION_GROUND_MARGIN),
            x,
            y
        ) ||
        construction_contains(
            construction_expand(
                ibounds2_make(station.x, station.y, station.x + 1, station.y + 1),
                CONSTRUCTION_GROUND_MARGIN
            ),
            x,
            y
        ) ||
        construction_contains(
            construction_expand(
                ibounds2_make(salvage.x, salvage.y, salvage.x + 1, salvage.y + 1),
                CONSTRUCTION_GROUND_MARGIN
            ),
            x,
            y
        )
    )
    {
        return true;
    }

    for (s32 totem = 0; totem < TOTEM_COUNT; ++totem)
    {
        const IVec3 cell = nation_get_totem_cell(nation, totem);

        if (
            construction_contains(
                construction_expand(
                    ibounds2_make(cell.x, cell.y, cell.x + 1, cell.y + 1),
                    CONSTRUCTION_GROUND_MARGIN
                ),
                x,
                y
            )
        )
        {
            return true;
        }
    }

    return false;
}

static int
construction_bounds_are_reserved(const NationType nation,
                                 const IBounds2 bounds)
{
    for (s32 y = bounds.min.y; y < bounds.max.y; ++y)
    {
        for (s32 x = bounds.min.x; x < bounds.max.x; ++x)
        {
            if (construction_cell_is_reserved(nation, x, y))
            {
                return true;
            }
        }
    }

    return false;
}

static const Structure *
construction_find_structure(const Population *population,
                            const IBounds2 bounds,
                            const s32 floor_number,
                            const s32 ignore_a,
                            const s32 ignore_b)
{
    Structure *found[STRUCTURE_CAPACITY];
    const s32 count = structure_grid_find(
        &population->structure_grid,
        &population->structures,
        floor_number,
        bounds,
        found,
        STRUCTURE_CAPACITY
    );

    for (s32 index = 0; index < count; ++index)
    {
        const Structure *structure = found[index];

        if (
            structure->id != ignore_a &&
            structure->id != ignore_b &&
            ibounds2_overlaps(construction_get_bounds(structure), bounds)
        )
        {
            return structure;
        }
    }

    return NULL;
}

static int
construction_cell_can_be_floored(const World *world,
                                 const Population *population,
                                 const s32 x,
                                 const s32 y,
                                 const s32 floor_number)
{
    const Structure *below = construction_find_structure(
        population,
        ibounds2_make(x, y, x + 1, y + 1),
        floor_number - 1,
        INDEX_NONE,
        INDEX_NONE
    );
    const Area *area = world_find_area(world, x, y, floor_number);

    if (
        below != NULL &&
        (below->kind != (u8)STRUCTURE_KIND_ROOM || !below->is_complete)
    )
    {
        return false;
    }

    return area == NULL || area->area_type == AREA_TYPE_FREE;
}

static int
construction_crown_is_clear(const Population *population,
                            const IBounds2 bounds,
                            const s32 cluster_a,
                            const s32 cluster_b)
{
    const IBounds2 crown = construction_expand(bounds, CONSTRUCTION_CROWN_GAP);
    Structure *found[STRUCTURE_CAPACITY];

    for (s32 floor_number = 0; floor_number < FLOOR_COUNT; ++floor_number)
    {
        const s32 count = structure_grid_find(
            &population->structure_grid,
            &population->structures,
            floor_number,
            crown,
            found,
            STRUCTURE_CAPACITY
        );

        for (s32 index = 0; index < count; ++index)
        {
            const Structure *structure = found[index];

            if (
                structure->cluster != cluster_a &&
                structure->cluster != cluster_b &&
                ibounds2_overlaps(construction_get_bounds(structure), crown)
            )
            {
                return false;
            }
        }
    }

    return true;
}

static int
construction_cell_is_landing(const World *world,
                             const s32 x,
                             const s32 y,
                             const s32 floor_number)
{
    const LinkList *link = &world->link;
    const Area *area = world_find_area(world, x, y, floor_number);

    if (area == NULL)
    {
        return false;
    }

    s32 count = 0;
    const s32 *indices = area_link_index_get_indices(
        &world->area_link_index,
        &world->area,
        link,
        area,
        &count
    );

    for (s32 index = 0; index < count; ++index)
    {
        const Link *entry = &link->link[indices[index]];

        if (
            entry->link_type == LINK_TYPE_VERTICAL &&
            entry->position.x == x &&
            entry->position.y == y &&
            entry->area_2_id == area->area_id
        )
        {
            return true;
        }
    }

    return false;
}

static s32
construction_count_reachable(const World *world,
                             const IBounds2 window,
                             const s32 floor_number,
                             const IBounds2 blocked,
                             const IBounds2 counted,
                             s32 *counted_reached)
{
    static u8 seen[WORLD_SIZE_IN_CELLS][WORLD_SIZE_IN_CELLS];
    static s32 queue[WORLD_AREA_IN_CELLS];
    const int is_roof = floor_number == ROOF_FLOOR_NUMBER;
    s32 head = 0;
    s32 tail = 0;

    for (s32 y = window.min.y; y < window.max.y; ++y)
    {
        memset(&seen[y][window.min.x], 0, (size_t)(window.max.x - window.min.x));
    }

    #define CONSTRUCTION_IS_FLOOR(cx, cy) \
        ( \
            construction_contains(window, (cx), (cy)) && \
            !construction_contains(blocked, (cx), (cy)) && \
            world_is_standable(world, (cx), (cy), floor_number) && \
            ( \
                is_roof || \
                ( \
                    world_find_area(world, (cx), (cy), floor_number) != NULL && \
                    world_find_area(world, (cx), (cy), floor_number)->area_type == \
                        AREA_TYPE_FREE \
                ) \
            ) \
        )

    if (is_roof)
    {
        const IVec2 rim = world_get_elevator_rim(0);

        if (CONSTRUCTION_IS_FLOOR(rim.x, rim.y))
        {
            seen[rim.y][rim.x] = 1;
            queue[tail++] = rim.y * WORLD_SIZE_IN_CELLS + rim.x;
        }
    }
    else
    {
        static Area *area_found[AREA_CAPACITY];
        const s32 area_count = area_floor_index_find_overlapping(
            &world->area_floor_index,
            &world->area,
            window,
            floor_number,
            area_found,
            AREA_CAPACITY
        );

        for (s32 area_index = 0; area_index < area_count; ++area_index)
        {
            s32 link_count = 0;
            const s32 *link_indices = area_link_index_get_indices(
                &world->area_link_index,
                &world->area,
                &world->link,
                area_found[area_index],
                &link_count
            );

            for (s32 link_index = 0; link_index < link_count; ++link_index)
            {
                const Link *entry = &world->link.link[link_indices[link_index]];
                const s32 x = entry->position.x;
                const s32 y = entry->position.y;

                if (entry->link_type == LINK_TYPE_VERTICAL &&
                    entry->area_2_id == area_found[area_index]->area_id &&
                    CONSTRUCTION_IS_FLOOR(x, y) && !seen[y][x])
                {
                    seen[y][x] = 1;
                    queue[tail++] = y * WORLD_SIZE_IN_CELLS + x;
                }
            }
        }
    }

    while (head < tail)
    {
        const s32 here = queue[head++];
        const s32 x = here % WORLD_SIZE_IN_CELLS;
        const s32 y = here / WORLD_SIZE_IN_CELLS;

        for (s32 direction = 0; direction < DIRECTION_UP; ++direction)
        {
            const s32 next_x = x + DIRECTION_NORMAL[direction][AXIS_X];
            const s32 next_y = y + DIRECTION_NORMAL[direction][AXIS_Y];

            if (CONSTRUCTION_IS_FLOOR(next_x, next_y) && !seen[next_y][next_x])
            {
                seen[next_y][next_x] = 1;
                queue[tail++] = next_y * WORLD_SIZE_IN_CELLS + next_x;
            }
        }
    }

    #undef CONSTRUCTION_IS_FLOOR

    *counted_reached = 0;

    for (s32 y = counted.min.y; y < counted.max.y; ++y)
    {
        for (s32 x = counted.min.x; x < counted.max.x; ++x)
        {
            *counted_reached += construction_contains(window, x, y) && seen[y][x];
        }
    }

    return tail;
}

static int
construction_keeps_floor_connected(const World *world,
                                   const IBounds2 bounds,
                                   const s32 floor_number)
{
    const IBounds2 none = ibounds2_make(0, 0, 0, 0);
    const IBounds2 window = floor_number == ROOF_FLOOR_NUMBER
        ? ibounds2_make(
              TOWER_BORDER,
              TOWER_BORDER,
              TOWER_BORDER + TOWER_SIZE,
              TOWER_BORDER + TOWER_SIZE
          )
        : ibounds2_make(
              s32_max(0, bounds.min.x - CONSTRUCTION_CONNECT_WINDOW),
              s32_max(0, bounds.min.y - CONSTRUCTION_CONNECT_WINDOW),
              s32_min(WORLD_SIZE_IN_CELLS, bounds.max.x + CONSTRUCTION_CONNECT_WINDOW),
              s32_min(WORLD_SIZE_IN_CELLS, bounds.max.y + CONSTRUCTION_CONNECT_WINDOW)
          );

    s32 inside = 0;
    s32 unused = 0;
    const s32 before = construction_count_reachable(
        world,
        window,
        floor_number,
        none,
        bounds,
        &inside
    );

    return (
        construction_count_reachable(world, window, floor_number, bounds, none, &unused) ==
        before - inside
    );
}

static PlanDoor
construction_make_door(const IBounds2 bounds,
                       const s32 side,
                       const s32 along)
{
    PlanDoor door;

    if (side < 2)
    {
        const s32 wall = side == 0 ? bounds.max.x - 1 : bounds.min.x;

        door.axis = AXIS_Y;
        door.x = wall;
        door.y = along;
        door.link_x = side == 0 ? wall : wall - 1;
        door.link_y = along;
        door.far_x = side == 0 ? wall + 1 : wall - 1;
        door.far_y = along;
    }
    else
    {
        const s32 wall = side == 2 ? bounds.max.y - 1 : bounds.min.y;

        door.axis = AXIS_X;
        door.x = along;
        door.y = wall;
        door.link_x = along;
        door.link_y = side == 2 ? wall : wall - 1;
        door.far_x = along;
        door.far_y = side == 2 ? wall + 1 : wall - 1;
    }

    return door;
}

static int
construction_door_opens_on_floor(const World *world,
                                 const Population *population,
                                 const PlanDoor *door,
                                 const s32 floor)
{
    const s32 step_x = door->far_x == door->x ? 0 : (door->far_x > door->x ? 1 : -1);
    const s32 step_y = door->far_y == door->y ? 0 : (door->far_y > door->y ? 1 : -1);
    const Area *beyond = world_find_area(world, door->far_x, door->far_y, floor);

    for (s32 width = 0; width < CONSTRUCTION_DOOR_WIDTH; ++width)
    {
        for (s32 depth = 1; depth <= 2; ++depth)
        {
            const s32 x = door->x + (door->axis == AXIS_X ? width : 0) + step_x * depth;
            const s32 y = door->y + (door->axis == AXIS_Y ? width : 0) + step_y * depth;
            const Area *area = world_find_area(world, x, y, floor);

            if (
                !world_is_standable(world, x, y, floor) ||
                area == NULL ||
                area != beyond ||
                area->area_type != AREA_TYPE_FREE ||
                construction_find_structure(
                    population,
                    ibounds2_make(x, y, x + 1, y + 1),
                    floor,
                    INDEX_NONE,
                    INDEX_NONE
                ) != NULL
            )
            {
                return false;
            }
        }
    }

    return true;
}

static int
construction_cell_is_door(const PlanLayout *layout,
                          const s32 x,
                          const s32 y)
{
    for (s32 index = 0; index < layout->door_count; ++index)
    {
        const PlanDoor *door = &layout->door[index];

        for (s32 width = 0; width < CONSTRUCTION_DOOR_WIDTH; ++width)
        {
            if (
                door->x + (door->axis == AXIS_X ? width : 0) == x &&
                door->y + (door->axis == AXIS_Y ? width : 0) == y
            )
            {
                return true;
            }
        }
    }

    return false;
}

static void
construction_choose_ladder(PlanLayout *layout,
                           Population *population)
{
    const IBounds2 b = layout->bounds;
    const s32 corner = random_uniform_s32(&population->random, 0, 3);
    const int is_east = corner % 2 == 1;
    const int is_north = corner >= 2;

    layout->ladder_x = is_east ? b.max.x - 2 : b.min.x + 1;
    layout->ladder_y = is_north ? b.max.y - 2 : b.min.y + 1;
    layout->ladder_direction = (u8)(is_east ? DIRECTION_EAST : DIRECTION_WEST);
}

static int
construction_cells_are_clear(const World *world,
                             const IBounds2 bounds,
                             const s32 floor_number)
{
    const s32 base = world_get_height(floor_number);

    for (s32 y = bounds.min.y; y < bounds.max.y; ++y)
    {
        for (s32 x = bounds.min.x; x < bounds.max.x; ++x)
        {
            for (s32 z = base + 1; z <= base + FLOOR_CEILING_Z; ++z)
            {
                if (world_is_solid(world, x, y, z))
                {
                    return false;
                }
            }
        }
    }

    return true;
}

static int
construction_cells_avoid_crossings(const World *world,
                                   const IBounds2 bounds,
                                   const s32 floor_number)
{
    for (s32 y = bounds.min.y; y < bounds.max.y; ++y)
    {
        for (s32 x = bounds.min.x; x < bounds.max.x; ++x)
        {
            if (
                world_is_on_crossing(world, x, y, floor_number) ||
                construction_cell_is_landing(world, x, y, floor_number)
            )
            {
                return false;
            }
        }
    }

    return true;
}

static int
construction_room_is_clear_above(const Population *population,
                                 const IBounds2 bounds,
                                 const s32 floor_number)
{
    return (
        construction_find_structure(
            population,
            bounds,
            floor_number + 1,
            INDEX_NONE,
            INDEX_NONE
        ) == NULL
    );
}

static int
construction_wall_cell_is_plain(const Population *population,
                                const Structure *room,
                                const s32 x,
                                const s32 y)
{
    const StructureList *list = &population->structures;
    const s32 base_z = world_get_height(room->floor_number);

    for (
        s32 index = room->first_slice;
        index < room->first_slice + room->slice_count;
        ++index
    )
    {
        const Slice *slice = &list->slice[index];
        const s32 distance = (
            s32_max(slice->x - x, x - slice->x) +
            s32_max(slice->y - y, y - slice->y)
        );

        if (
            slice->kind == SLICE_KIND_WALL &&
            slice->window_part != WINDOW_PART_NONE &&
            distance <= 1
        )
        {
            return false;
        }
    }

    for (
        s32 index = room->first_slice;
        index < room->first_slice + room->slice_count;
        ++index
    )
    {
        const Slice *slice = &list->slice[index];

        if (slice->kind == SLICE_KIND_WALL && slice->x == x && slice->y == y)
        {
            return slice->z_min == base_z + 1 && slice->insignia_z == -1;
        }
    }

    return false;
}

static int
construction_try_ground_room(const World *world,
                             Population *population,
                             const NationType nation,
                             const Structure *parent,
                             PlanLayout *layout)
{
    Random *random = &population->random;
    const IBounds2 p = construction_get_bounds(parent);
    const s32 side = random_uniform_s32(random, 0, PLAN_SIDE_COUNT - 1);
    const s32 size_x = random_uniform_s32(
        random,
        CONSTRUCTION_ROOM_MIN,
        CONSTRUCTION_ROOM_MAX_SIZE
    );
    const s32 size_y = random_uniform_s32(
        random,
        CONSTRUCTION_ROOM_MIN,
        CONSTRUCTION_ROOM_MAX_SIZE
    );
    const s32 floor = parent->floor_number;
    IBounds2 b;

    const int is_wing = random_uniform_s32(random, 0, 99) < CONSTRUCTION_WING_PERCENT;
    const s32 gap = is_wing
        ? random_uniform_s32(random, CONSTRUCTION_DOOR_DEPTH, CONSTRUCTION_WING_GAP_MAX)
        : 0;

    const s32 span = s32_max(CONSTRUCTION_DOOR_WIDTH + 4, CONSTRUCTION_HALLWAY_WIDTH + 2);

    if (side < 2)
    {
        const s32 min_y = random_uniform_s32(random, p.min.y - size_y + span, p.max.y - span);
        const s32 min_x = side == 0 ? p.max.x + gap : p.min.x - size_x - gap;

        b = ibounds2_make(min_x, min_y, min_x + size_x, min_y + size_y);
    }
    else
    {
        const s32 min_x = random_uniform_s32(random, p.min.x - size_x + span, p.max.x - span);
        const s32 min_y = side == 2 ? p.max.y + gap : p.min.y - size_y - gap;

        b = ibounds2_make(min_x, min_y, min_x + size_x, min_y + size_y);
    }

    const s32 shared_min = side < 2 ? s32_max(b.min.y, p.min.y) + 2 : s32_max(b.min.x, p.min.x) + 2;
    const s32 shared_max = side < 2
        ? s32_min(b.max.y, p.max.y) - 2 - CONSTRUCTION_DOOR_WIDTH
        : s32_min(b.max.x, p.max.x) - 2 - CONSTRUCTION_DOOR_WIDTH;

    if (shared_max < shared_min)
    {
        return false;
    }

    memset(layout, 0, sizeof(*layout));

    layout->kind = STRUCTURE_KIND_ROOM;
    layout->bounds = b;
    layout->floor_number = floor;
    layout->cluster = parent->cluster;
    layout->parent = parent->id;
    layout->other = INDEX_NONE;

    const s32 out_side = side ^ 1;
    const s32 out_min = side < 2 ? b.min.y + 2 : b.min.x + 2;
    const s32 out_max = side < 2
        ? b.max.y - 2 - CONSTRUCTION_DOOR_WIDTH
        : b.max.x - 2 - CONSTRUCTION_DOOR_WIDTH;

    layout->door[0] = construction_make_door(b, side, random_uniform_s32(random, out_min, out_max));
    layout->door[1] = construction_make_door(
        b,
        out_side,
        random_uniform_s32(random, shared_min, shared_max)
    );
    layout->door_count = is_wing ? 1 : 2;

    if (is_wing)
    {
        layout->parent = INDEX_NONE;
    }

    const PlanDoor *inner = &layout->door[1];

    for (s32 width = 0; width < CONSTRUCTION_DOOR_WIDTH && !is_wing; ++width)
    {
        const s32 x = inner->axis == AXIS_X
            ? inner->x + width
            : (side == 0 ? b.min.x - 1 : b.max.x);
        const s32 y = inner->axis == AXIS_Y
            ? inner->y + width
            : (side == 2 ? b.min.y - 1 : b.max.y);

        layout->opening[layout->opening_count++] = ivec2_make(x, y);

        if ((x + (side == 0 ? -1 : side == 1 ? 1 : 0) == parent->ladder_x &&
             y + (side == 2 ? -1 : side == 3 ? 1 : 0) == parent->ladder_y) ||
            !construction_wall_cell_is_plain(population, parent, x, y))
        {
            return false;
        }
    }

    construction_choose_ladder(layout, population);

    return (
        !construction_bounds_are_reserved(nation, b) &&
        construction_find_structure(
            population,
            b,
            floor,
            INDEX_NONE,
            INDEX_NONE
        ) == NULL &&
        construction_room_is_clear_above(population, b, floor) &&
        construction_crown_is_clear(population, b, layout->cluster, INDEX_NONE) &&
        construction_cells_are_clear(world, b, floor) &&
        construction_cells_avoid_crossings(world, b, floor) &&
        construction_door_opens_on_floor(world, population, &layout->door[0], floor) &&
        construction_keeps_floor_connected(world, b, floor)
    );
}

static int
construction_try_new_building(const World *world,
                              Population *population,
                              const NationType nation,
                              const s32 size_min,
                              PlanLayout *layout)
{
    Random *random = &population->random;
    const s32 size_x = random_uniform_s32(
        random,
        size_min,
        CONSTRUCTION_ROOM_MAX_SIZE
    );
    const s32 size_y = random_uniform_s32(
        random,
        size_min,
        CONSTRUCTION_ROOM_MAX_SIZE
    );
    const s32 depth = random_uniform_s32(
        random,
        CONSTRUCTION_DEPTH_MIN,
        TOWER_SIZE / 2 - CONSTRUCTION_EDGE_MARGIN - CONSTRUCTION_ROOM_MAX_SIZE
    );
    const s32 along = random_uniform_s32(random, -depth, depth);
    const IBounds2 cell = nation_get_layout_bounds(nation, depth, depth + 1, along, along + 1);
    const IBounds2 b = ibounds2_make(
        cell.min.x,
        cell.min.y,
        cell.min.x + size_x,
        cell.min.y + size_y
    );
    const s32 side = random_uniform_s32(random, 0, PLAN_SIDE_COUNT - 1);
    const s32 door_min = side < 2 ? b.min.y + 2 : b.min.x + 2;
    const s32 door_max = side < 2
        ? b.max.y - 2 - CONSTRUCTION_DOOR_WIDTH
        : b.max.x - 2 - CONSTRUCTION_DOOR_WIDTH;

    memset(layout, 0, sizeof(*layout));

    layout->kind = STRUCTURE_KIND_ROOM;
    layout->bounds = b;
    layout->floor_number = ROOF_FLOOR_NUMBER;
    layout->cluster = INDEX_NONE;
    layout->parent = INDEX_NONE;
    layout->other = INDEX_NONE;
    layout->door[0] = construction_make_door(
        b,
        side,
        random_uniform_s32(random, door_min, door_max)
    );
    layout->door_count = 1;

    construction_choose_ladder(layout, population);

    return (
        !construction_bounds_are_reserved(nation, b) &&
        construction_find_structure(
            population,
            b,
            ROOF_FLOOR_NUMBER,
            INDEX_NONE,
            INDEX_NONE
        ) == NULL &&
        construction_room_is_clear_above(population, b, ROOF_FLOOR_NUMBER) &&
        construction_crown_is_clear(population, b, INDEX_NONE, INDEX_NONE) &&
        construction_cells_are_clear(world, b, ROOF_FLOOR_NUMBER) &&
        construction_cells_avoid_crossings(world, b, ROOF_FLOOR_NUMBER) &&
        construction_door_opens_on_floor(world, population, &layout->door[0], ROOF_FLOOR_NUMBER) &&
        construction_keeps_floor_connected(world, b, ROOF_FLOOR_NUMBER)
    );
}

static int
construction_try_upper_room(const World *world,
                            Population *population,
                            const NationType nation,
                            const Structure *base,
                            const int keeps_footprint,
                            PlanLayout *layout)
{
    Random *random = &population->random;
    const IBounds2 below = construction_get_bounds(base);
    const s32 floor = base->floor_number + 1;
    const s32 drawn = random_uniform_s32(random, 0, 99);
    const s32 choice = keeps_footprint ? 0 : drawn;
    const s32 side = random_uniform_s32(random, 0, PLAN_SIDE_COUNT - 1);
    const int is_patio = (
        choice >= CONSTRUCTION_UPPER_SAME_PERCENT &&
        choice < 100 - CONSTRUCTION_UPPER_EXTEND_PERCENT
    );
    const int is_extension = choice >= 100 - CONSTRUCTION_UPPER_EXTEND_PERCENT;
    const s32 shift = is_patio
        ? -random_uniform_s32(random, CONSTRUCTION_DOOR_DEPTH, CONSTRUCTION_PATIO_DEPTH_MAX)
        : is_extension ? random_uniform_s32(random, 1, CONSTRUCTION_OVERHANG) : 0;
    IBounds2 b = below;

    if (floor >= ROOF_FLOOR_NUMBER + CONSTRUCTION_STOREY_MAX)
    {
        return false;
    }

    if (side == 0)
    {
        b.max.x += shift;
    }
    else if (side == 1)
    {
        b.min.x -= shift;
    }
    else if (side == 2)
    {
        b.max.y += shift;
    }
    else
    {
        b.min.y -= shift;
    }

    const IVec2 size = ibounds2_size(b);

    if (
        size.x < CONSTRUCTION_ROOM_MIN ||
        size.y < CONSTRUCTION_ROOM_MIN ||
        size.x > CONSTRUCTION_ROOM_MAX_SIZE + CONSTRUCTION_OVERHANG ||
        size.y > CONSTRUCTION_ROOM_MAX_SIZE + CONSTRUCTION_OVERHANG
    )
    {
        return false;
    }

    const s32 landing_x = base->ladder_x;
    const s32 landing_y = base->ladder_y;
    const int lands_inside = (
        landing_x > b.min.x &&
        landing_x < b.max.x - 1 &&
        landing_y > b.min.y &&
        landing_y < b.max.y - 1
    );

    if (!lands_inside && construction_contains(b, landing_x, landing_y))
    {
        return false;
    }

    for (s32 y = b.min.y; y < b.max.y; ++y)
    {
        for (s32 x = b.min.x; x < b.max.x; ++x)
        {
            if (construction_contains(below, x, y))
            {
                continue;
            }

            if (
                !construction_cell_can_be_floored(world, population, x, y, floor) ||
                world_is_on_crossing(world, x, y, floor) ||
                construction_cell_is_landing(world, x, y, floor)
            )
            {
                return false;
            }
        }
    }

    memset(layout, 0, sizeof(*layout));

    layout->kind = STRUCTURE_KIND_ROOM;
    layout->bounds = b;
    layout->floor_number = floor;
    layout->cluster = base->cluster;
    layout->parent = INDEX_NONE;
    layout->other = INDEX_NONE;
    layout->door_count = 0;

    if (is_patio)
    {
        const s32 door_min = side < 2 ? b.min.y + 2 : b.min.x + 2;
        const s32 door_max = side < 2
            ? b.max.y - 2 - CONSTRUCTION_DOOR_WIDTH
            : b.max.x - 2 - CONSTRUCTION_DOOR_WIDTH;
        const s32 door_first = door_max >= door_min
            ? random_uniform_s32(random, door_min, door_max)
            : door_min;

        for (s32 turn = 0; turn <= door_max - door_min && layout->door_count == 0; ++turn)
        {
            layout->door[0] = construction_make_door(
                b,
                side,
                door_min + (door_first - door_min + turn) % (door_max - door_min + 1)
            );
            layout->door_count = construction_door_opens_on_floor(
                world,
                population,
                &layout->door[0],
                floor
            )
                ? 1
                : 0;
        }

        if (layout->door_count == 0)
        {
            return false;
        }
    }
    else if (!lands_inside)
    {
        return false;
    }

    const u8 landing_direction = (
        (u8)(landing_x == below.min.x + 1 ? DIRECTION_WEST : DIRECTION_EAST)
    );
    const s32 mount_x = landing_direction == DIRECTION_WEST ? landing_x - 1 : landing_x + 1;
    const int continues = lands_inside &&
        mount_x == (landing_direction == DIRECTION_WEST ? b.min.x : b.max.x - 1) &&
        !construction_cell_is_door(layout, mount_x, landing_y);

    if (continues)
    {
        layout->ladder_x = landing_x;
        layout->ladder_y = landing_y;
        layout->ladder_direction = landing_direction;
    }
    else
    {
        for (s32 turn = 0; turn < PLAN_SIDE_COUNT; ++turn)
        {
            construction_choose_ladder(layout, population);

            if (layout->ladder_x != landing_x || layout->ladder_y != landing_y)
            {
                break;
            }
        }

        if (layout->ladder_x == landing_x && layout->ladder_y == landing_y)
        {
            return false;
        }
    }

    return (
        !construction_bounds_are_reserved(nation, b) &&
        construction_find_structure(
            population,
            b,
            floor,
            INDEX_NONE,
            INDEX_NONE
        ) == NULL &&
        construction_room_is_clear_above(population, b, floor) &&
        construction_crown_is_clear(population, b, layout->cluster, INDEX_NONE) &&
        construction_cells_are_clear(world, b, floor)
    );
}

static int
construction_try_hallway(const World *world,
                         Population *population,
                         const NationType nation,
                         const Structure *start,
                         PlanLayout *layout)
{
    Random *random = &population->random;
    const IBounds2 a = construction_get_bounds(start);
    const s32 floor = start->floor_number;
    const s32 first_side = random_uniform_s32(random, 0, PLAN_SIDE_COUNT - 1);
    s32 side = first_side;
    const Structure *target = NULL;
    s32 length = 0;
    s32 lane_min = 0;
    s32 lane_max = -1;
    Structure *near[STRUCTURE_CAPACITY];
    const s32 near_count = structure_grid_find(
        &population->structure_grid,
        &population->structures,
        floor,
        construction_expand(a, CONSTRUCTION_HALLWAY_MAX + 1),
        near,
        STRUCTURE_CAPACITY
    );

    for (s32 turn = 0; turn < PLAN_SIDE_COUNT && target == NULL; ++turn)
    {
        side = (first_side + turn) % PLAN_SIDE_COUNT;

        const int side_runs_x = side < 2;
        const s32 side_outward = side == 0 || side == 2 ? 1 : -1;
        const s32 side_face = side == 0
            ? a.max.x
            : (side == 1 ? a.min.x - 1 : side == 2 ? a.max.y : a.min.y - 1);

        for (s32 index = 0; index < near_count; ++index)
        {
            const Structure *candidate = near[index];

            if (
                candidate == start ||
                candidate->nation_type != (u8)nation ||
                candidate->kind != (u8)STRUCTURE_KIND_ROOM ||
                !candidate->is_complete
            )
            {
                continue;
            }

            const IBounds2 r = construction_get_bounds(candidate);
            const s32 r_face = side == 0
                ? r.min.x
                : (side == 1 ? r.max.x - 1 : side == 2 ? r.min.y : r.max.y - 1);
            const s32 step = (r_face - side_face) * side_outward;
            const s32 overlap_min = (
                s32_max(side_runs_x ? a.min.y : a.min.x, side_runs_x ? r.min.y : r.min.x) + 1
            );
            const s32 overlap_max = (
                s32_min(side_runs_x ? a.max.y : a.max.x, side_runs_x ? r.max.y : r.max.x) -
                1 -
                CONSTRUCTION_HALLWAY_WIDTH
            );

            if (
                step >= CONSTRUCTION_DOOR_DEPTH &&
                step <= CONSTRUCTION_HALLWAY_MAX &&
                overlap_max >= overlap_min &&
                (target == NULL || step < length)
            )
            {
                target = candidate;
                length = step;
                lane_min = overlap_min;
                lane_max = overlap_max;
            }
        }
    }

    if (target == NULL)
    {
        return false;
    }

    const int runs_x = side < 2;
    const s32 outward = side == 0 || side == 2 ? 1 : -1;
    const s32 face = side == 0
        ? a.max.x
        : (side == 1 ? a.min.x - 1 : side == 2 ? a.max.y : a.min.y - 1);
    const IBounds2 r = construction_get_bounds(target);

    const s32 lane_first = random_uniform_s32(random, lane_min, lane_max);
    s32 lane = INDEX_NONE;

    for (s32 turn = 0; turn <= lane_max - lane_min && lane == INDEX_NONE; ++turn)
    {
        const s32 candidate = lane_min + (lane_first - lane_min + turn) % (lane_max - lane_min + 1);
        int is_plain = true;

        for (s32 end = 0; end < 2 && is_plain; ++end)
        {
            const PlanDoor door = construction_make_door(
                end == 0 ? a : r,
                end == 0 ? side : side ^ 1,
                candidate + 1
            );
            const Structure *room = end == 0 ? start : target;
            const s32 inward = end == 0 ? -outward : outward;

            for (s32 width = 0; width < CONSTRUCTION_DOOR_WIDTH && is_plain; ++width)
            {
                const s32 x = door.x + (door.axis == AXIS_X ? width : 0);
                const s32 y = door.y + (door.axis == AXIS_Y ? width : 0);

                is_plain = (
                    (
                        x + (runs_x ? inward : 0) != room->ladder_x ||
                        y + (runs_x ? 0 : inward) != room->ladder_y
                    ) &&
                    !world_is_on_crossing(world, x, y, floor) &&
                    construction_wall_cell_is_plain(population, room, x, y)
                );
            }
        }

        lane = is_plain ? candidate : lane;
    }

    if (lane == INDEX_NONE)
    {
        return false;
    }

    const s32 near_end = outward > 0 ? face : face - length + 1;
    const s32 far_end = near_end + length;
    const IBounds2 b = runs_x
        ? ibounds2_make(near_end, lane, far_end, lane + CONSTRUCTION_HALLWAY_WIDTH)
        : ibounds2_make(lane, near_end, lane + CONSTRUCTION_HALLWAY_WIDTH, far_end);

    memset(layout, 0, sizeof(*layout));

    layout->kind = STRUCTURE_KIND_HALLWAY;
    layout->bounds = b;
    layout->floor_number = floor;
    layout->cluster = start->cluster;
    layout->parent = start->id;
    layout->other = target->id;
    layout->axis = runs_x ? AXIS_X : AXIS_Y;
    layout->starts_at_min = outward > 0;
    layout->ladder_x = INDEX_NONE;
    layout->ladder_y = INDEX_NONE;

    layout->door[0] = construction_make_door(a, side, lane + 1);
    layout->door[1] = construction_make_door(r, side ^ 1, lane + 1);
    layout->door_count = 2;

    for (s32 end = 0; end < 2; ++end)
    {
        const PlanDoor *door = &layout->door[end];

        for (s32 width = 0; width < CONSTRUCTION_DOOR_WIDTH; ++width)
        {
            const s32 x = door->x + (door->axis == AXIS_X ? width : 0);
            const s32 y = door->y + (door->axis == AXIS_Y ? width : 0);

            layout->opening[layout->opening_count++] = ivec2_make(x, y);
        }
    }

    for (s32 y = b.min.y; y < b.max.y && floor > ROOF_FLOOR_NUMBER; ++y)
    {
        for (s32 x = b.min.x; x < b.max.x; ++x)
        {
            if (!construction_cell_can_be_floored(world, population, x, y, floor))
            {
                return false;
            }
        }
    }

    return (floor > ROOF_FLOOR_NUMBER || !construction_bounds_are_reserved(nation, b)) &&
        construction_find_structure(population, b, floor, start->id, target->id) == NULL &&
        construction_crown_is_clear(population, b, start->cluster, target->cluster) &&
        construction_cells_are_clear(world, b, floor) &&
        construction_cells_avoid_crossings(world, b, floor) &&
        construction_keeps_floor_connected(world, b, floor);
}

static s32
construction_add_slice(Population *population,
                       const s32 structure,
                       const SliceKind kind,
                       const IVec3 cell,
                       const s32 height,
                       const s32 stand_floor,
                       const s32 stage,
                       const BlockType base_block,
                       const BlockType block_type)
{
    const Slice *slice = structure_list_add_slice(
        &population->structures,
        structure,
        kind,
        cell,
        height,
        stand_floor,
        (u8)stage,
        base_block,
        block_type
    );

    return (s32)(slice - population->structures.slice);
}

static void
construction_join_door(World *world,
                       const Structure *structure,
                       const s32 door)
{
    const Area *own = area_list_find(&world->area, structure->area_id);
    const Area *far = world_find_area(
        world,
        structure->door_far_x[door],
        structure->door_far_y[door],
        structure->floor_number
    );

    if (own != NULL && far != NULL && far != own)
    {
        world_add_door_link(
            world,
            own,
            far,
            structure->door_x[door],
            structure->door_y[door],
            structure->door_axis[door]
        );
    }
}

static s32
construction_choose_windows(const World *world,
                            Population *population,
                            const PlanLayout *layout,
                            const s32 insignia_x,
                            const s32 insignia_y,
                            IVec2 window[PLAN_SIDE_COUNT * CONSTRUCTION_WINDOW_WIDTH])
{
    const IBounds2 b = layout->bounds;
    const s32 floor = layout->floor_number;
    const s32 gap_z = world_get_height(floor) + 1 + CONSTRUCTION_WINDOW_SILL;
    const s32 mount_x = layout->ladder_direction == DIRECTION_WEST
        ? layout->ladder_x - 1
        : layout->ladder_x + 1;
    s32 count = 0;

    for (s32 side = 0; side < PLAN_SIDE_COUNT; ++side)
    {
        const int runs_y = side < 2;
        const s32 wall = side == 0
            ? b.max.x - 1
            : (side == 1 ? b.min.x : side == 2 ? b.max.y - 1 : b.min.y);
        const s32 outward = side == 0 || side == 2 ? 1 : -1;
        const s32 low = (runs_y ? b.min.y : b.min.x) + 2;
        const s32 high = (runs_y ? b.max.y : b.max.x) - 2 - CONSTRUCTION_WINDOW_WIDTH;

        if (high < low)
        {
            continue;
        }

        const s32 first = random_uniform_s32(&population->random, low, high);

        for (s32 turn = 0; turn <= high - low; ++turn)
        {
            const s32 along = low + (first - low + turn) % (high - low + 1);
            int fits = true;

            for (s32 offset = -1; offset <= CONSTRUCTION_WINDOW_WIDTH && fits; ++offset)
            {
                const s32 x = runs_y ? wall : along + offset;
                const s32 y = runs_y ? along + offset : wall;
                const s32 out_x = x + (runs_y ? outward : 0);
                const s32 out_y = y + (runs_y ? 0 : outward);
                const int is_pane = offset >= 0 && offset < CONSTRUCTION_WINDOW_WIDTH;

                fits = !construction_cell_is_door(layout, x, y);

                if (fits && is_pane)
                {
                    fits = (x != insignia_x || y != insignia_y) &&
                        (x != mount_x || y != layout->ladder_y) &&
                        construction_find_structure(
                            population,
                            ibounds2_make(out_x, out_y, out_x + 1, out_y + 1),
                            floor,
                            INDEX_NONE,
                            INDEX_NONE
                        ) == NULL;
                }

                for (s32 z = gap_z; fits && is_pane && z < gap_z + CONSTRUCTION_WINDOW_HEIGHT; ++z)
                {
                    fits = !world_is_solid(world, out_x, out_y, z);
                }
            }

            if (fits)
            {
                for (s32 offset = 0; offset < CONSTRUCTION_WINDOW_WIDTH; ++offset)
                {
                    window[count++] = runs_y
                        ? ivec2_make(wall, along + offset)
                        : ivec2_make(along + offset, wall);
                }

                break;
            }
        }
    }

    return count;
}

static int
construction_cell_is_window(const IVec2 *window,
                            const s32 count,
                            const s32 x,
                            const s32 y)
{
    for (s32 cell = 0; cell < count; ++cell)
    {
        if (window[cell].x == x && window[cell].y == y)
        {
            return true;
        }
    }

    return false;
}

static void
construction_fill_covered_windows(Population *population,
                                  const Structure *structure,
                                  const IBounds2 bounds,
                                  const s32 floor)
{
    StructureList *list = &population->structures;
    const s32 earlier = structure->first_slice;

    for (s32 other = 0; other < earlier; ++other)
    {
        const Slice *slice = &list->slice[other];
        const Structure *owner = structure_list_find(list, slice->structure);

        if (slice->window_part != WINDOW_PART_SILL || owner->floor_number != floor)
        {
            continue;
        }

        const IBounds2 r = construction_get_bounds(owner);
        const s32 x = slice->x;
        const s32 y = slice->y;
        const s32 out_x = x == r.min.x ? x - 1 : x == r.max.x - 1 ? x + 1 : x;
        const s32 out_y = y == r.min.y ? y - 1 : y == r.max.y - 1 ? y + 1 : y;

        if (!construction_contains(bounds, out_x, out_y))
        {
            continue;
        }

        const s32 infill = construction_add_slice(
            population,
            structure->id,
            SLICE_KIND_WALL,
            ivec3_make(x, y, slice->z_min + CONSTRUCTION_WINDOW_SILL),
            CONSTRUCTION_WINDOW_HEIGHT,
            floor,
            PLAN_STAGE_PREPARE,
            owner->wall_block,
            owner->wall_block
        );

        list->slice[infill].window_part = (u8)WINDOW_PART_INFILL;
    }
}

static s32
construction_start(World *world,
                   Population *population,
                   const NationType nation,
                   const PlanLayout *layout)
{
    StructureList *list = &population->structures;
    Random *random = &population->random;
    const IBounds2 b = layout->bounds;
    const s32 floor = layout->floor_number;
    const s32 base_z = world_get_height(floor);
    Structure *structure = structure_list_add(list, nation, list->slice_count);
    const s32 structure_id = structure->id;

    structure->kind = (u8)layout->kind;
    structure->floor_number = floor;
    structure->top_min_x = b.min.x;
    structure->top_min_y = b.min.y;
    structure->top_max_x = b.max.x;
    structure->top_max_y = b.max.y;
    structure_grid_add(&population->structure_grid, structure_id, b, floor);
    structure->parent = layout->parent;
    structure->other = layout->other;
    structure->ladder_x = layout->kind == STRUCTURE_KIND_ROOM ? layout->ladder_x : -1;
    structure->ladder_y = layout->kind == STRUCTURE_KIND_ROOM ? layout->ladder_y : -1;
    structure->door_count = (u8)layout->door_count;

    for (s32 door = 0; door < layout->door_count; ++door)
    {
        structure->door_x[door] = layout->door[door].link_x;
        structure->door_y[door] = layout->door[door].link_y;
        structure->door_axis[door] = (u8)layout->door[door].axis;
        structure->door_far_x[door] = layout->door[door].far_x;
        structure->door_far_y[door] = layout->door[door].far_y;
    }

    const Structure *same = NULL;

    for (s32 other = 0; other < structure_id && layout->cluster != INDEX_NONE; ++other)
    {
        same = list->structure[other].cluster == layout->cluster ? &list->structure[other] : same;
    }

    if (same != NULL)
    {
        structure->cluster = layout->cluster;
        structure->wall_block = same->wall_block;
        structure->base_block = same->base_block;
        structure->floor_block = same->floor_block;
    }
    else
    {
        structure->wall_block = (
            (BlockType)(BLOCK_TYPE_METAL1 + random_uniform_s32(random, 0, PLAN_METAL_COUNT - 1))
        );
        structure->base_block = (
            (BlockType)(BLOCK_TYPE_METAL1 + random_uniform_s32(random, 0, PLAN_METAL_COUNT - 1))
        );
        structure->floor_block = (
            (BlockType)(BLOCK_TYPE_METAL1 + random_uniform_s32(random, 0, PLAN_METAL_COUNT - 1))
        );
    }

    const BlockType wall_block = structure->wall_block;
    const BlockType base_block = structure->base_block;
    const BlockType floor_block = structure->floor_block;

    for (s32 cell = 0; cell < layout->opening_count; ++cell)
    {
        construction_add_slice(
            population,
            structure_id,
            SLICE_KIND_OPENING,
            ivec3_make(layout->opening[cell].x, layout->opening[cell].y, base_z + 1),
            CONSTRUCTION_DOOR_HEIGHT,
            floor,
            PLAN_STAGE_PREPARE,
            (BlockType)BLOCK_TYPE_NONE,
            (BlockType)BLOCK_TYPE_NONE
        );
    }

    construction_fill_covered_windows(population, structure, b, floor);

    const IVec2 size = ibounds2_size(b);
    const s32 length = layout->kind == STRUCTURE_KIND_HALLWAY
        ? (layout->axis == AXIS_X ? size.x : size.y)
        : 0;
    const s32 walls_stage = layout->kind == STRUCTURE_KIND_HALLWAY
        ? PLAN_STAGE_WALLS + length
        : PLAN_STAGE_WALLS;

    for (s32 y = b.min.y; y < b.max.y && floor > ROOF_FLOOR_NUMBER; ++y)
    {
        for (s32 x = b.min.x; x < b.max.x; ++x)
        {
            if (
                !world_is_solid(world, x, y, base_z) &&
                !construction_cell_is_landing(world, x, y, floor)
            )
            {
                const s32 along = layout->axis == AXIS_X ? x - b.min.x : y - b.min.y;
                const s32 distance = layout->starts_at_min ? along : length - 1 - along;
                const s32 stage = layout->kind == STRUCTURE_KIND_HALLWAY
                    ? PLAN_STAGE_WALLS + distance
                    : PLAN_STAGE_PREPARE;

                construction_add_slice(
                    population,
                    structure_id,
                    SLICE_KIND_FLOOR,
                    ivec3_make(x, y, base_z - 1),
                    2,
                    floor,
                    stage,
                    wall_block,
                    floor_block
                );
            }
        }
    }

    if (layout->kind == STRUCTURE_KIND_HALLWAY)
    {
        for (s32 wall = 0; wall < 2; ++wall)
        {
            for (s32 along = 0; along < length; ++along)
            {
                const s32 x = layout->axis == AXIS_X
                    ? b.min.x + along
                    : (wall == 0 ? b.min.x : b.max.x - 1);
                const s32 y = layout->axis == AXIS_X
                    ? (wall == 0 ? b.min.y : b.max.y - 1)
                    : b.min.y + along;
                const s32 wall_index = construction_add_slice(
                    population,
                    structure_id,
                    SLICE_KIND_WALL,
                    ivec3_make(x, y, base_z + 1),
                    CONSTRUCTION_DOOR_HEIGHT + 1,
                    floor,
                    walls_stage,
                    base_block,
                    wall_block
                );

                if (along == length / 2)
                {
                    list->slice[wall_index].insignia_z = base_z + 1 + CONSTRUCTION_INSIGNIA_LAYER;
                }
            }
        }

        for (s32 lane = 1; lane < CONSTRUCTION_HALLWAY_WIDTH - 1; ++lane)
        {
            for (s32 along = 0; along < length; ++along)
            {
                const s32 x = layout->axis == AXIS_X ? b.min.x + along : b.min.x + lane;
                const s32 y = layout->axis == AXIS_X ? b.min.y + lane : b.min.y + along;

                construction_add_slice(
                    population,
                    structure_id,
                    SLICE_KIND_WALL,
                    ivec3_make(x, y, base_z + 1 + CONSTRUCTION_DOOR_HEIGHT),
                    1,
                    floor,
                    walls_stage + 1,
                    wall_block,
                    wall_block
                );
            }
        }

        structure->slice_count = list->slice_count - structure->first_slice;

        const Area *area = world_carve_area(world, b, floor, AREA_TYPE_ROOM);
        const Structure *parent = structure_list_find(list, layout->parent);
        const Area *from = area_list_find(&world->area, parent->area_id);

        structure->area_id = area->area_id;

        if (from != NULL)
        {
            world_add_door_link(
                world,
                from,
                area,
                layout->door[0].link_x,
                layout->door[0].link_y,
                layout->door[0].axis
            );
        }

        return structure_id;
    }

    const int shows_insignia = (
        same == NULL || random_uniform_s32(random, 0, 99) < CONSTRUCTION_INSIGNIA_PERCENT
    );
    s32 insignia_x = INDEX_NONE;
    s32 insignia_y = INDEX_NONE;

    for (
        s32 side = 0;
        side < PLAN_SIDE_COUNT && shows_insignia && insignia_x == INDEX_NONE;
        ++side
    )
    {
        const s32 x = side == 0 ? b.max.x - 1 : side == 1 ? b.min.x : b.min.x + 1;
        const s32 y = side == 2 ? b.max.y - 1 : side == 3 ? b.min.y : b.min.y + 1;

        if (!construction_cell_is_door(layout, x, y) &&
            !construction_cell_is_door(layout, x + (side >= 2), y + (side < 2)) &&
            !construction_cell_is_door(layout, x - (side >= 2), y - (side < 2)))
        {
            insignia_x = x;
            insignia_y = y;
        }
    }

    IVec2 window[PLAN_SIDE_COUNT * CONSTRUCTION_WINDOW_WIDTH];
    const s32 window_count = construction_choose_windows(
        world,
        population,
        layout,
        insignia_x,
        insignia_y,
        window
    );

    for (s32 y = b.min.y; y < b.max.y; ++y)
    {
        for (s32 x = b.min.x; x < b.max.x; ++x)
        {
            if (x != b.min.x && x != b.max.x - 1 && y != b.min.y && y != b.max.y - 1)
            {
                continue;
            }

            if (construction_cell_is_window(window, window_count, x, y))
            {
                const s32 sill = construction_add_slice(
                    population, structure_id, SLICE_KIND_WALL, ivec3_make(x, y, base_z + 1),
                    CONSTRUCTION_WINDOW_SILL, floor, PLAN_STAGE_WALLS, base_block, wall_block
                );
                const s32 head = construction_add_slice(
                    population,
                    structure_id,
                    SLICE_KIND_WALL,
                    ivec3_make(
                        x,
                        y,
                        base_z + 1 + CONSTRUCTION_WINDOW_SILL + CONSTRUCTION_WINDOW_HEIGHT
                    ),
                    FLOOR_HEIGHT - CONSTRUCTION_WINDOW_SILL - CONSTRUCTION_WINDOW_HEIGHT,
                    floor,
                    PLAN_STAGE_WALLS,
                    wall_block,
                    wall_block
                );

                list->slice[sill].window_part = (u8)WINDOW_PART_SILL;
                list->slice[head].window_part = (u8)WINDOW_PART_HEAD;

                continue;
            }

            const int is_door = construction_cell_is_door(layout, x, y);
            const s32 wall_index = construction_add_slice(
                population, structure_id, SLICE_KIND_WALL,
                ivec3_make(x, y, base_z + 1 + (is_door ? CONSTRUCTION_DOOR_HEIGHT : 0)),
                FLOOR_HEIGHT - (is_door ? CONSTRUCTION_DOOR_HEIGHT : 0),
                floor, PLAN_STAGE_WALLS,
                is_door ? wall_block : base_block,
                wall_block
            );

            if (x == insignia_x && y == insignia_y)
            {
                list->slice[wall_index].insignia_z = base_z + 1 + CONSTRUCTION_INSIGNIA_LAYER;
            }

            list->slice[wall_index].is_post = (
                (x == b.min.x || x == b.max.x - 1) && (y == b.min.y || y == b.max.y - 1)
            );
        }
    }

    const s32 ladder = construction_add_slice(
        population,
        structure_id,
        SLICE_KIND_LADDER,
        ivec3_make(layout->ladder_x, layout->ladder_y, base_z + 1),
        FLOOR_SIZE_Z + WALK_CLEARANCE_Z,
        floor,
        PLAN_STAGE_LADDER,
        (BlockType)BLOCK_TYPE_NONE,
        (BlockType)BLOCK_TYPE_NONE
    );

    list->slice[ladder].ladder_direction = layout->ladder_direction;

    for (s32 y = b.min.y; y < b.max.y; ++y)
    {
        for (s32 x = b.min.x; x < b.max.x; ++x)
        {
            if (x != layout->ladder_x || y != layout->ladder_y)
            {
                construction_add_slice(
                    population,
                    structure_id,
                    SLICE_KIND_FLOOR,
                    ivec3_make(x, y, world_get_height(floor + 1) - 1),
                    2,
                    floor + 1,
                    PLAN_STAGE_ROOF,
                    wall_block,
                    floor_block
                );
            }
        }
    }

    structure->slice_count = list->slice_count - structure->first_slice;

    const Area *area = world_carve_area(world, b, floor, AREA_TYPE_ROOM);

    structure->area_id = area->area_id;
    structure->is_joined = 1;

    for (s32 door = 0; door < layout->door_count; ++door)
    {
        construction_join_door(world, structure, door);
    }

    return structure_id;
}

static s32
construction_count_rooms(const Population *population,
                         const NationType nation)
{
    const StructureList *list = &population->structures;
    s32 count = 0;

    for (s32 index = 0; index < list->count; ++index)
    {
        count += (
            list->structure[index].nation_type == (u8)nation &&
            list->structure[index].kind == (u8)STRUCTURE_KIND_ROOM
        );
    }

    return count;
}

static int
construction_may_start(const Population *population,
                       const NationType nation)
{
    const StructureList *list = &population->structures;
    s32 count = 0;

    for (s32 index = 0; index < list->count; ++index)
    {
        count += (
            list->structure[index].nation_type == (u8)nation &&
            !home_structure_is_home(population, list->structure[index].id)
        );
    }

    return count < population->nation_structure_limit[nation];
}

static s32
construction_list_anchors(const Population *population,
                          const NationType nation,
                          const Agent *agent,
                          const Structure *anchor[PLAN_ANCHOR_CAPACITY])
{
    const StructureList *list = &population->structures;
    const int sees_all = agent == NULL;
    const f32 x = sees_all ? 0.0f : agent->position.x;
    const f32 y = sees_all ? 0.0f : agent->position.y;
    Structure *seen[STRUCTURE_CAPACITY];
    s32 seen_count = 0;

    if (!sees_all)
    {
        const IBounds2 sight = ibounds2_make(
            (s32)f32_floor(x) - CONSTRUCTION_SIGHT - 1,
            (s32)f32_floor(y) - CONSTRUCTION_SIGHT - 1,
            (s32)f32_floor(x) + CONSTRUCTION_SIGHT + 2,
            (s32)f32_floor(y) + CONSTRUCTION_SIGHT + 2
        );

        for (s32 floor_number = 0; floor_number < FLOOR_COUNT; ++floor_number)
        {
            seen_count += structure_grid_find(
                &population->structure_grid,
                list,
                floor_number,
                sight,
                seen + seen_count,
                STRUCTURE_CAPACITY - seen_count
            );
        }

        for (s32 index = 1; index < seen_count; ++index)
        {
            Structure *held = seen[index];
            s32 at = index;

            while (at > 0 && seen[at - 1]->id > held->id)
            {
                seen[at] = seen[at - 1];
                --at;
            }

            seen[at] = held;
        }
    }

    for (s32 pass = sees_all ? 1 : 0; pass < 2; ++pass)
    {
        s32 count = 0;
        const s32 listed = pass == 0 ? seen_count : list->count;

        for (s32 index = 0; index < listed && count < PLAN_ANCHOR_CAPACITY; ++index)
        {
            const Structure *room = pass == 0 ? seen[index] : &list->structure[index];

            if (
                room->nation_type != (u8)nation ||
                room->kind != (u8)STRUCTURE_KIND_ROOM ||
                !room->is_complete
            )
            {
                continue;
            }

            const f32 dx = (f32)(room->top_min_x + room->top_max_x) * 0.5f - x;
            const f32 dy = (f32)(room->top_min_y + room->top_max_y) * 0.5f - y;

            if (pass == 1 || dx * dx + dy * dy <= (f32)(CONSTRUCTION_SIGHT * CONSTRUCTION_SIGHT))
            {
                anchor[count++] = room;
            }
        }

        if (count > 0)
        {
            return count;
        }
    }

    return 0;
}

static int
construction_try_growth(const World *world,
                        Population *population,
                        const NationType nation,
                        const PlanGrowth growth,
                        const Structure *const anchor[PLAN_ANCHOR_CAPACITY],
                        const s32 anchor_count,
                        PlanLayout *layout)
{
    if (growth == PLAN_GROWTH_HALLWAY)
    {
        const s32 first = anchor_count > 0
            ? random_uniform_s32(&population->random, 0, anchor_count - 1)
            : 0;

        for (s32 turn = 0; turn < anchor_count; ++turn)
        {
            if (
                construction_try_hallway(
                    world,
                    population,
                    nation,
                    anchor[(first + turn) % anchor_count],
                    layout
                )
            )
            {
                return true;
            }
        }

        return false;
    }

    for (s32 attempt = 0; attempt < CONSTRUCTION_ATTEMPTS; ++attempt)
    {
        if (growth == PLAN_GROWTH_NEW_BUILDING)
        {
            if (
                construction_try_new_building(
                    world,
                    population,
                    nation,
                    CONSTRUCTION_ROOM_MIN,
                    layout
                )
            )
            {
                return true;
            }

            continue;
        }

        if (anchor_count == 0)
        {
            return false;
        }

        const Structure *from = anchor[
            random_uniform_s32(&population->random, 0, anchor_count - 1)
        ];

        if (
            (
                growth == PLAN_GROWTH_GROUND_ROOM &&
                from->floor_number == ROOF_FLOOR_NUMBER &&
                construction_try_ground_room(world, population, nation, from, layout)
            ) ||
            (
                growth == PLAN_GROWTH_UPPER_ROOM &&
                construction_try_upper_room(world, population, nation, from, false, layout)
            ) ||
            (
                growth == PLAN_GROWTH_HALLWAY &&
                construction_try_hallway(world, population, nation, from, layout)
            )
        )
        {
            return true;
        }
    }

    return false;
}

static Structure *
construction_find_lone_wing(const Population *population,
                            const NationType nation)
{
    const StructureList *list = &population->structures;

    for (s32 index = 0; index < list->count; ++index)
    {
        Structure *wing = &list->structure[index];

        if (
            wing->nation_type != (u8)nation ||
            wing->kind != (u8)STRUCTURE_KIND_ROOM ||
            !wing->is_complete ||
            wing->floor_number != ROOF_FLOOR_NUMBER ||
            wing->parent != -1 ||
            wing->cluster == wing->id
        )
        {
            continue;
        }

        int is_joined = false;

        for (s32 index_other = 0; index_other < list->count && !is_joined; ++index_other)
        {
            const Structure *other = &list->structure[index_other];

            is_joined = (
                other->kind == (u8)STRUCTURE_KIND_HALLWAY &&
                (other->parent == wing->id || other->other == wing->id)
            );
        }

        if (!is_joined)
        {
            return wing;
        }
    }

    return NULL;
}

static Structure *
construction_find_unfinished(const Population *population,
                             const NationType nation)
{
    const StructureList *list = &population->structures;

    for (s32 index = 0; index < list->count; ++index)
    {
        Structure *structure = &list->structure[index];

        if (
            structure->nation_type == (u8)nation &&
            !structure->is_complete &&
            !home_structure_is_home(population, structure->id)
        )
        {
            return structure;
        }
    }

    return NULL;
}

static s32
construction_get_carried_blocks(const Agent *agent)
{
    const s32 index = inventory_find_type(agent, ITEM_TYPE_METAL_BLOCK);

    return index == INDEX_NONE ? 0 : agent->item[index].quantity;
}

static s32
construction_get_reachable_blocks(const Agent *agent)
{
    return (
        construction_get_carried_blocks(agent) +
        salvage_get_value(agent) * METAL_BLOCKS_PER_VALUE
    );
}

int
construction_nation_has_work(const Population *population,
                             const NationType nation)
{
    return construction_find_unfinished(population, nation) != NULL ||
        (population->nation_construction_wait[nation] <= 0 && construction_may_start(
            population,
            nation
        ));
}

static int
construction_home_needs_work(const Population *population,
                             const Agent *agent)
{
    if (agent->household_id == INDEX_NONE)
    {
        return false;
    }

    const Structure *home = home_get_structure(population, agent);

    return home != NULL
        ? !home->is_complete
        : population->nation_construction_wait[agent->nation_type] <= 0;
}

int
construction_has_work(const Population *population,
                      const Agent *agent)
{
    return (
        construction_home_needs_work(population, agent) ||
        construction_nation_has_work(population, agent->nation_type)
    );
}

int
construction_block_is_built(const Population *population,
                            const BlockType block_type)
{
    const StructureList *list = &population->structures;

    for (s32 index = 0; index < list->slice_count; ++index)
    {
        if (list->slice[index].insignia_block == block_type)
        {
            return true;
        }
    }

    return false;
}

static int
construction_station_stands(const World *world,
                            const NationType nation)
{
    const IVec3 cell = nation_get_metalcrafting_cell(nation);

    return world_get_block_type(world, cell.x, cell.y, cell.z) == BLOCK_TYPE_METALCRAFTING_STATION;
}

static void
construction_try_finish_station(World *world,
                                Population *population,
                                const NationType nation)
{
    const IVec3 cell = nation_get_metalcrafting_cell(nation);

    if (
        population->nation_station_value[nation] >= METALCRAFTING_STATION_COST &&
        !world_is_solid(world, cell.x, cell.y, cell.z) &&
        !held_block_cell_is_occupied(
            &population->agents,
            &population->actor_grid,
            cell.x,
            cell.y,
            cell.z
        )
    )
    {
        world_edit_block(world, cell.x, cell.y, cell.z, (BlockType)BLOCK_TYPE_METALCRAFTING_STATION);

        population->nation_station_value[nation] = 0;
    }
}

static s32
construction_slice_parts(const Slice *slice)
{
    return slice->kind == SLICE_KIND_OPENING ? 0 : slice->height;
}

static int
construction_slice_is_chosen(const Population *population,
                             const Agent *agent,
                             const s32 slice)
{
    for (s32 other_index = 0; other_index < population->agents.count; ++other_index)
    {
        const Agent *other = &population->agents.agent[other_index];

        if (!agent_has_tasks(other))
        {
            continue;
        }

        for (s32 index = 0; other != agent && index < other->task_count; ++index)
        {
            const Task *task = &other->task[index];

            if (
                (task->type == TASK_TYPE_BUILD_SLICE || task->type == TASK_TYPE_FORM_SLICE) &&
                task->x == slice
            )
            {
                return true;
            }
        }
    }

    return false;
}

static s32
construction_find_current_stage(const Population *population,
                                const Structure *structure)
{
    const Slice *slices = population->structures.slice;
    const s32 first = structure->first_slice;
    const s32 count = structure->slice_count;
    s32 stage = INDEX_NONE;

    for (s32 index = first; index < first + count; ++index)
    {
        if (!slices[index].is_built && (stage == INDEX_NONE || slices[index].stage < stage))
        {
            stage = slices[index].stage;
        }
    }

    return stage;
}

static int
construction_column_is_needed(const Population *population,
                              const Structure *structure,
                              const s32 x,
                              const s32 y,
                              const s32 floor)
{
    const Slice *slices = population->structures.slice;
    const s32 first = structure->first_slice;
    const s32 count = structure->slice_count;
    const s32 feet = world_get_height(floor) + 1;
    const s32 stage = construction_find_current_stage(population, structure);

    for (s32 index = first; index < first + count; ++index)
    {
        const Slice *slice = &slices[index];

        if (
            !slice->is_built &&
            slice->stage == stage &&
            slice->kind == SLICE_KIND_WALL &&
            slice->x == x &&
            slice->y == y &&
            slice->stand_floor == floor &&
            slice->z_min < feet + WALK_CLEARANCE_Z
        )
        {
            return true;
        }
    }

    return false;
}

static int
construction_hallway_reaches(const World *world,
                             const Structure *structure,
                             const s32 x,
                             const s32 y)
{
    static u8 seen[CONSTRUCTION_HALLWAY_MAX + CONSTRUCTION_HALLWAY_WIDTH]
                  [CONSTRUCTION_HALLWAY_MAX + CONSTRUCTION_HALLWAY_WIDTH];
    static s32 queue[
        (CONSTRUCTION_HALLWAY_MAX + CONSTRUCTION_HALLWAY_WIDTH) *
        (CONSTRUCTION_HALLWAY_MAX + CONSTRUCTION_HALLWAY_WIDTH)
    ];
    const IBounds2 b = construction_get_bounds(structure);
    const IVec2 size = ibounds2_size(b);
    const s32 floor = structure->floor_number;
    const s32 door_x = structure->door_x[0];
    const s32 door_y = structure->door_y[0];
    const s32 axis = structure->door_axis[0];
    s32 head = 0;
    s32 tail = 0;

    if (!world_crossing_is_walkable(world, door_x, door_y, axis, floor))
    {
        return false;
    }

    memset(seen, 0, sizeof(seen));

    const s32 across = axis == AXIS_X ? AXIS_Y : AXIS_X;
    s32 start[AXIS_COUNT] = { door_x, door_y, 0 };

    start[across] += construction_contains(b, start[AXIS_X], start[AXIS_Y]) ? 0 : 1;

    if (!construction_contains(b, start[AXIS_X], start[AXIS_Y]))
    {
        return false;
    }

    seen[start[AXIS_Y] - b.min.y][start[AXIS_X] - b.min.x] = 1;
    queue[tail++] = (start[AXIS_Y] - b.min.y) * size.x + start[AXIS_X] - b.min.x;

    while (head < tail)
    {
        const s32 here = queue[head++];
        const s32 cx = here % size.x;
        const s32 cy = here / size.x;

        if (b.min.x + cx == x && b.min.y + cy == y)
        {
            return true;
        }

        for (s32 direction = 0; direction < DIRECTION_UP; ++direction)
        {
            const s32 nx = cx + DIRECTION_NORMAL[direction][AXIS_X];
            const s32 ny = cy + DIRECTION_NORMAL[direction][AXIS_Y];

            if (nx >= 0 && ny >= 0 && nx < size.x && ny < size.y && !seen[ny][nx] &&
                world_is_standable(world, b.min.x + nx, b.min.y + ny, floor))
            {
                seen[ny][nx] = 1;
                queue[tail++] = ny * size.x + nx;
            }
        }
    }

    return false;
}

static int
construction_find_stand(const World *world,
                        const Population *population,
                        const Agent *agent,
                        const s32 slice_index,
                        s32 *found_x,
                        s32 *found_y)
{
    const Slice *slice = &population->structures.slice[slice_index];
    const Structure *structure = structure_list_find(&population->structures, slice->structure);
    const s32 x = slice->x;
    const s32 y = slice->y;
    const s32 floor = slice->stand_floor;
    const int is_floor = slice->kind == SLICE_KIND_FLOOR;
    const s32 reach_max = is_floor ? 2 : PLAN_REACH;

    const Area *found_area = is_floor ? world_find_area(world, x, y, floor) : NULL;
    const Area *floor_area = found_area != NULL &&
    found_area->area_type == AREA_TYPE_FREE
        ? found_area
        : NULL;

    for (s32 reach = 1; reach <= reach_max; ++reach)
    {
        f32 best = f32_infinity();

        for (s32 cell_y = y - reach; cell_y <= y + reach; ++cell_y)
        {
            for (s32 cell_x = x - reach; cell_x <= x + reach; ++cell_x)
            {
                const s32 far_x = s32_max(x - cell_x, cell_x - x);
                const s32 far_y = s32_max(y - cell_y, cell_y - y);

                if (
                    s32_max(far_x, far_y) != reach ||
                    (is_floor && far_x + far_y != reach) ||
                    (is_floor && far_x != 0 && far_y != 0) ||
                    (
                        is_floor &&
                        reach == 2 &&
                        !world_is_solid(
                            world,
                            (x + cell_x) / 2,
                            (y + cell_y) / 2,
                            slice->z_min + slice->height - 1
                        )
                    ) ||
                    !world_is_standable(world, cell_x, cell_y, floor) ||
                    world_find_area(world, cell_x, cell_y, floor) == NULL ||
                    (
                        floor_area != NULL &&
                        world_find_area(world, cell_x, cell_y, floor) != floor_area
                    ) ||
                    (
                        structure->kind == (u8)STRUCTURE_KIND_HALLWAY &&
                        !structure->is_joined &&
                        construction_contains(
                            construction_get_bounds(structure),
                            cell_x,
                            cell_y
                        ) &&
                        !construction_hallway_reaches(world, structure, cell_x, cell_y)
                    ) ||
                    construction_column_is_needed(population, structure, cell_x, cell_y, floor)
                )
                {
                    continue;
                }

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

        if (best < f32_infinity())
        {
            return true;
        }
    }

    return false;
}

static s32
construction_choose_slice(const World *world,
                          const Population *population,
                          const Agent *agent,
                          const Structure *structure,
                          const s32 parts_max)
{
    const Slice *slices = population->structures.slice;
    const s32 first = structure->first_slice;
    const s32 count = structure->slice_count;
    const s32 stage = construction_find_current_stage(population, structure);
    s32 best = INDEX_NONE;
    f32 best_distance = f32_infinity();

    if (stage == INDEX_NONE)
    {
        return INDEX_NONE;
    }

    for (s32 slice_index = first; slice_index < first + count; ++slice_index)
    {
        const Slice *slice = &slices[slice_index];

        if (
            slice->stage != stage ||
            slice->is_built ||
            construction_slice_parts(slice) > parts_max
        )
        {
            continue;
        }

        const f32 dx = (f32)slice->x + 0.5f - agent->position.x;
        const f32 dy = (f32)slice->y + 0.5f - agent->position.y;
        const f32 distance = dx * dx + dy * dy;
        s32 x;
        s32 y;

        if (distance < best_distance &&
            !construction_slice_is_chosen(population, agent, slice_index) &&
            construction_find_stand(world, population, agent, slice_index, &x, &y))
        {
            best = slice_index;
            best_distance = distance;
        }
    }

    return best;
}

static s32
construction_list_home_bases(const Population *population,
                             const NationType nation,
                             const Structure *base[PLAN_ANCHOR_CAPACITY])
{
    const StructureList *list = &population->structures;
    s32 count = 0;

    for (s32 index = 0; index < list->count && count < PLAN_ANCHOR_CAPACITY; ++index)
    {
        const Structure *room = &list->structure[index];

        if (
            room->nation_type == (u8)nation &&
            room->kind == (u8)STRUCTURE_KIND_ROOM &&
            room->is_complete &&
            home_structure_is_home(population, room->id)
        )
        {
            base[count++] = room;
        }
    }

    return count;
}

static int
construction_try_stacked_home(const World *world,
                              Population *population,
                              const NationType nation,
                              PlanLayout *layout)
{
    static const Structure *base[PLAN_ANCHOR_CAPACITY];

    const s32 base_count = construction_list_home_bases(population, nation, base);

    if (
        base_count == 0 ||
        random_uniform_s32(&population->random, 0, 99) >= CONSTRUCTION_HOME_STACK_PERCENT
    )
    {
        return false;
    }

    const s32 first = random_uniform_s32(&population->random, 0, base_count - 1);

    for (s32 turn = 0; turn < base_count && turn < CONSTRUCTION_ATTEMPTS; ++turn)
    {
        if (
            construction_try_upper_room(
                world,
                population,
                nation,
                base[(first + turn) % base_count],
                true,
                layout
            )
        )
        {
            return true;
        }
    }

    return false;
}

static Structure *
construction_start_home(World *world,
                        Population *population,
                        const Agent *agent)
{
    static PlanLayout layout;
    const NationType nation = agent->nation_type;

    if (construction_try_stacked_home(world, population, nation, &layout))
    {
        const s32 structure_id = construction_start(world, population, nation, &layout);

        population->household[agent->household_id].structure_id = structure_id;

        return structure_list_find(&population->structures, structure_id);
    }

    for (s32 attempt = 0; attempt < CONSTRUCTION_ATTEMPTS; ++attempt)
    {
        if (construction_try_new_building(world, population, nation, HOME_SIZE, &layout))
        {
            const s32 structure_id = construction_start(world, population, nation, &layout);

            population->household[agent->household_id].structure_id = structure_id;

            return structure_list_find(&population->structures, structure_id);
        }
    }

    population->nation_construction_wait[nation] = CONSTRUCTION_RETRY_STEPS;

    return NULL;
}

static Structure *
construction_get_building(World *world,
                          Population *population,
                          const NationType nation,
                          const Agent *agent)
{
    static const Structure *anchor[PLAN_ANCHOR_CAPACITY];
    static PlanLayout layout;

    if (construction_home_needs_work(population, agent))
    {
        Structure *home = home_get_structure(population, agent);

        return home != NULL ? home : construction_start_home(world, population, agent);
    }

    Structure *unfinished = construction_find_unfinished(population, nation);

    if (unfinished != NULL)
    {
        return unfinished;
    }

    if (
        population->nation_construction_wait[nation] > 0 ||
        !construction_may_start(population, nation)
    )
    {
        return NULL;
    }

    const s32 rooms = construction_count_rooms(population, nation);
    s32 total = 0;

    for (s32 growth = 0; growth < PLAN_GROWTH_COUNT; ++growth)
    {
        total += PLAN_GROWTH_WEIGHT[growth];
    }

    s32 pick = random_uniform_s32(&population->random, 0, total - 1);
    s32 first = 0;

    while (pick >= PLAN_GROWTH_WEIGHT[first])
    {
        pick -= PLAN_GROWTH_WEIGHT[first];
        ++first;
    }

    if (rooms == 0)
    {
        first = PLAN_GROWTH_NEW_BUILDING;
    }
    else if (rooms < CONSTRUCTION_CORE_ROOMS)
    {
        first = PLAN_GROWTH_GROUND_ROOM;
    }

    const Structure *wing = construction_find_lone_wing(population, nation);

    if (
        wing != NULL &&
        random_uniform_s32(&population->random, 0, 99) < CONSTRUCTION_WING_JOIN_PERCENT
    )
    {
        for (s32 turn = 0; turn < PLAN_SIDE_COUNT; ++turn)
        {
            if (construction_try_hallway(world, population, nation, wing, &layout))
            {
                return structure_list_find(
                    &population->structures,
                    construction_start(world, population, nation, &layout)
                );
            }
        }
    }

    for (s32 sight = 0; sight < 2; ++sight)
    {
        const s32 anchor_count = sight == 0
            ? construction_list_anchors(population, nation, agent, anchor)
            : construction_list_anchors(population, nation, NULL, anchor);

        for (s32 turn = 0; turn < PLAN_GROWTH_COUNT + 1; ++turn)
        {
            const PlanGrowth growth = turn == 0
                ? (PlanGrowth)first
                : (turn == PLAN_GROWTH_COUNT ? PLAN_GROWTH_NEW_BUILDING : (PlanGrowth)(turn - 1));

            if (
                (turn > 0 && growth == (PlanGrowth)first) ||
                (turn > 0 && turn < PLAN_GROWTH_COUNT && growth == PLAN_GROWTH_NEW_BUILDING)
            )
            {
                continue;
            }

            if (
                construction_try_growth(
                    world,
                    population,
                    nation,
                    growth,
                    anchor,
                    anchor_count,
                    &layout
                )
            )
            {
                return structure_list_find(
                    &population->structures,
                    construction_start(world, population, nation, &layout)
                );
            }
        }
    }

    population->nation_construction_wait[nation] = CONSTRUCTION_RETRY_STEPS;

    return NULL;
}

static s32
construction_count_fetchers(const Population *population,
                            const Agent *agent,
                            const NationType nation)
{
    s32 count = 0;

    for (s32 other_index = 0; other_index < population->agents.count; ++other_index)
    {
        const Agent *other = &population->agents.agent[other_index];

        if (!agent_has_tasks(other))
        {
            continue;
        }

        int is_fetching = block_get_value(other->held_block) > 0;

        for (s32 index = 0; index < other->task_count; ++index)
        {
            is_fetching = is_fetching || other->task[index].type == TASK_TYPE_TAKE_BLOCK;
        }

        count += other != agent && other->nation_type == nation && is_fetching;
    }

    return count;
}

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
            const s32 components = block_get_value(world_get_block_type(world, x, y, z));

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

static int
construction_append_fetch(const World *world,
                          Population *population,
                          Agent *agent)
{
    const NationType nation = agent->nation_type;
    s32 x;
    s32 y;

    if (
        !trade_find_platform_stock(world, nation, &x, &y) &&
        !construction_find_cheapest_pile(world, nation, &x, &y)
    )
    {
        const s32 floor_number = ROOF_FLOOR_NUMBER - 1;

        if (world_get_floor((s32)f32_floor(agent->position.z)) != floor_number)
        {
            const IVec2 rim = world_get_elevator_rim(
                world_find_nearest_elevator_access(
                    agent->position.x,
                    agent->position.y
                )
            );

            task_append(
                agent,
                TASK_TYPE_WALK,
                rim.x,
                rim.y,
                floor_number,
                0
            );
        }

        task_append(
            agent,
            TASK_TYPE_SEARCH_RESOURCE,
            0,
            0,
            floor_number,
            0
        );

        return true;
    }

    if (construction_count_fetchers(population, agent, nation) >= CONSTRUCTION_FETCHERS_MAX)
    {
        return false;
    }

    s32 beside_x;
    s32 beside_y;

    if (
        !scavenge_find_beside(
            world,
            agent,
            x,
            y,
            ROOF_FLOOR_NUMBER,
            &beside_x,
            &beside_y
        )
    )
    {
        return false;
    }

    task_append(
        agent,
        TASK_TYPE_WALK,
        beside_x,
        beside_y,
        ROOF_FLOOR_NUMBER,
        0
    );
    task_append(agent, TASK_TYPE_TAKE_BLOCK, x, y, ROOF_FLOOR_NUMBER, 0);

    return true;
}

static int
construction_append_station_task(const World *world,
                                 Agent *agent,
                                 const TaskType type)
{
    const IVec3 cell = nation_get_metalcrafting_cell(agent->nation_type);
    s32 beside_x;
    s32 beside_y;

    if (
        !scavenge_find_beside(
            world,
            agent,
            cell.x,
            cell.y,
            ROOF_FLOOR_NUMBER,
            &beside_x,
            &beside_y
        )
    )
    {
        return false;
    }

    task_append(
        agent,
        TASK_TYPE_WALK,
        beside_x,
        beside_y,
        ROOF_FLOOR_NUMBER,
        0
    );
    task_append(agent, type, 0, 0, ROOF_FLOOR_NUMBER, 0);

    return true;
}

static int
construction_station_is_taken(const Population *population,
                              const Agent *agent)
{
    return (
        task_is_queued_by_other(population, agent, TASK_TYPE_RAISE_STATION, INDEX_NONE) ||
        task_is_queued_by_other(population, agent, TASK_TYPE_FORM_SLICE, INDEX_NONE)
    );
}

int
construction_plan(World *world,
                  Population *population,
                  Agent *agent)
{
    const NationType nation = agent->nation_type;
    const BlockType held_block = agent->held_block;

    construction_try_finish_station(world, population, nation);

    const int station_stands = construction_station_stands(world, nation);

    if (held_block != BLOCK_TYPE_NONE)
    {
        if (
            block_get_value(held_block) > 0 &&
            construction_has_work(population, agent) &&
            !task_is_queued_by_other(population, agent, TASK_TYPE_SALVAGE, INDEX_NONE) &&
            salvage_append_tasks(world, agent)
        )
        {
            return true;
        }

        return scavenge_append_stash_tasks(world, population, agent);
    }

    if (need_append_consume_tasks(agent))
    {
        return true;
    }

    const s32 carried = construction_get_carried_blocks(agent);

    if (carried > 0 && station_stands)
    {
        const Structure *building = construction_get_building(world, population, nation, agent);
        const s32 next = building == NULL
            ? (s32)INDEX_NONE
            : construction_choose_slice(world, population, agent, building, carried);

        if (next != INDEX_NONE)
        {
            task_append(
                agent,
                TASK_TYPE_BUILD_SLICE,
                next,
                0,
                ROOF_FLOOR_NUMBER,
                0
            );
            return true;
        }
    }

    if (!construction_has_work(population, agent))
    {
        return false;
    }

    if (!station_stands)
    {
        if (population->nation_station_value[nation] >= METALCRAFTING_STATION_COST)
        {
            return false;
        }

        if (salvage_get_value(agent) == 0)
        {
            return construction_append_fetch(world, population, agent);
        }

        return (
            !construction_station_is_taken(population, agent) &&
            construction_append_station_task(world, agent, TASK_TYPE_RAISE_STATION)
        );
    }

    const Structure *structure = construction_get_building(world, population, nation, agent);

    const s32 slice = structure == NULL
        ? (s32)INDEX_NONE
        : construction_choose_slice(world, population, agent, structure, PLAN_PARTS_ANY);

    if (slice == INDEX_NONE)
    {
        return false;
    }

    if (construction_slice_parts(&population->structures.slice[slice]) == 0)
    {
        task_append(
            agent,
            TASK_TYPE_BUILD_SLICE,
            slice,
            0,
            ROOF_FLOOR_NUMBER,
            0
        );
        return true;
    }

    if (
        construction_get_reachable_blocks(agent) <
        construction_slice_parts(&population->structures.slice[slice])
    )
    {
        return construction_append_fetch(world, population, agent);
    }

    if (
        construction_station_is_taken(population, agent) ||
        !construction_append_station_task(world, agent, TASK_TYPE_FORM_SLICE)
    )
    {
        return false;
    }

    agent->task[agent->task_count - 1].x = slice;

    return true;
}

const char *
construction_describe_work(const Population *population,
                           const Agent *agent)
{
    (void)population;

    if (!agent_has_tasks(agent))
    {
        return NULL;
    }

    for (s32 index = 0; index < agent->task_count; ++index)
    {
        switch (agent->task[index].type)
        {
            case TASK_TYPE_RAISE_STATION:
                return "I'm putting components into our metalcrafting station.";

            case TASK_TYPE_FORM_SLICE:
                return "I'm off to make blocks for the next piece of the building.";

            case TASK_TYPE_BUILD_SLICE:
                return "I'm building up this piece of our new building.";

            default:
                break;
        }
    }

    return NULL;
}

TaskStatus
construction_update_raise(World *world,
                          Population *population,
                          Agent *agent)
{
    const NationType nation = agent->nation_type;

    if (construction_station_stands(world, nation) ||
        salvage_get_value(agent) == 0 ||
        population->nation_station_value[nation] >= METALCRAFTING_STATION_COST)
    {
        return TASK_STATUS_DONE;
    }

    if (++agent->task[0].counter < CONSTRUCTION_RAISE_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    for (s32 type = 0; type < COMPONENT_TYPE_COUNT; ++type)
    {
        while (
            agent->component[type] > 0 &&
            population->nation_station_value[nation] < METALCRAFTING_STATION_COST
        )
        {
            --agent->component[type];
            population->nation_station_value[nation] += COMPONENT_RECORD[type].value;
        }
    }

    construction_try_finish_station(world, population, nation);

    return TASK_STATUS_DONE;
}

TaskStatus
construction_update_form(World *world,
                         Population *population,
                         Agent *agent)
{
    const NationType nation = agent->nation_type;
    const s32 slice_index = agent->task[0].x;
    const Slice *slice = &population->structures.slice[slice_index];
    const s32 parts = construction_slice_parts(slice);
    const s32 wanted = slice->kind == SLICE_KIND_FLOOR
        ? s32_max(parts, CONSTRUCTION_FLOOR_BATCH)
        : parts;

    if (
        !construction_station_stands(world, nation) ||
        construction_get_reachable_blocks(agent) < parts
    )
    {
        return TASK_STATUS_DONE;
    }

    if (++agent->task[0].counter < CONSTRUCTION_FORM_STEPS)
    {
        return TASK_STATUS_RUNNING;
    }

    s32 made = 0;

    for (s32 type = 0; type < COMPONENT_TYPE_COUNT; ++type)
    {
        while (
            agent->component[type] > 0 &&
            construction_get_carried_blocks(agent) + made < wanted
        )
        {
            --agent->component[type];
            made += COMPONENT_RECORD[type].value * METAL_BLOCKS_PER_VALUE;
        }
    }

    if (made > 0)
    {
        Item blocks = item_make(ITEM_TYPE_METAL_BLOCK, ITEM_AMOUNT_START, ITEM_QUALITY_START);

        blocks.quantity = made;

        if (!inventory_add(agent, blocks))
        {
            return TASK_STATUS_DONE;
        }
    }

    task_pop_front(agent);
    task_push_front(agent, TASK_TYPE_BUILD_SLICE, slice_index, 0, ROOF_FLOOR_NUMBER, 0);

    return TASK_STATUS_RUNNING;
}

static void
construction_finish_slice(World *world,
                          Population *population,
                          const s32 slice_index)
{
    StructureList *list = &population->structures;
    Slice *slice = &list->slice[slice_index];
    Structure *structure = structure_list_find(list, slice->structure);
    const IBounds2 bounds = construction_get_bounds(structure);

    slice->is_built = 1;

    if (slice->kind == SLICE_KIND_LADDER)
    {
        world_add_floor_above(
            world,
            bounds,
            slice->x,
            slice->y,
            slice->stand_floor,
            slice->ladder_direction
        );
    }

    const s32 stage = construction_find_current_stage(population, structure);

    if (
        structure->kind == (u8)STRUCTURE_KIND_HALLWAY &&
        stage == INDEX_NONE &&
        !structure->is_joined
    )
    {
        const Structure *other = structure_list_find(list, structure->other);
        const s32 own_cluster = structure->cluster;
        const s32 other_cluster = other->cluster;

        const Area *own = area_list_find(&world->area, structure->area_id);
        const Area *reached = area_list_find(&world->area, other->area_id);

        if (own != NULL && reached != NULL)
        {
            world_add_door_link(
                world,
                own,
                reached,
                structure->door_x[1],
                structure->door_y[1],
                structure->door_axis[1]
            );
        }

        structure->is_joined = 1;

        for (s32 index = 0; index < list->count; ++index)
        {
            if (list->structure[index].cluster == other_cluster)
            {
                list->structure[index].cluster = own_cluster;
            }
        }
    }

    if (stage == INDEX_NONE)
    {
        structure->is_complete = 1;

        if (structure->kind == (u8)STRUCTURE_KIND_ROOM)
        {
            Area *roof = world_find_area(
                world,
                structure->ladder_x,
                structure->ladder_y,
                structure->floor_number + 1
            );

            if (roof != NULL)
            {
                world_join_neighbors(world, roof);
            }
        }
    }
}

static void
construction_use_block(Agent *agent)
{
    const s32 index = inventory_find_type(agent, ITEM_TYPE_METAL_BLOCK);

    if (index != INDEX_NONE)
    {
        Item *stack = &agent->item[index];

        stack->quantity -= 1;

        if (stack->quantity <= 0)
        {
            inventory_remove(agent, index);
        }
    }
}

static int
construction_block_would_box_in(const World *world,
                                Population *population,
                                const s32 x,
                                const s32 y,
                                const s32 z)
{
    const s32 floor = world_get_floor(z);

    if (
        z >= world_get_height(floor) + 1 + WALK_CLEARANCE_Z ||
        !world_is_standable(world, x, y, floor)
    )
    {
        return false;
    }

    Agent *near[AGENT_CAPACITY];
    const s32 near_count = actor_grid_find(
        &population->actor_grid,
        &population->agents,
        floor,
        (f32)(x - 1),
        (f32)(y - 1),
        (f32)(x + 2),
        (f32)(y + 2),
        near,
        AGENT_CAPACITY
    );

    for (s32 index = 0; index < near_count; ++index)
    {
        const Agent *other = near[index];
        const s32 actor_x = (s32)f32_floor(other->position.x);
        const s32 actor_y = (s32)f32_floor(other->position.y);

        if (
            other->condition != AGENT_CONDITION_ALIVE ||
            world_get_floor((s32)f32_floor(other->position.z)) != floor ||
            s32_max(actor_x - x, x - actor_x) + s32_max(actor_y - y, y - actor_y) != 1
        )
        {
            continue;
        }

        int has_exit = world_is_ladder(world, actor_x, actor_y, world_get_height(floor) + 1);

        for (s32 direction = 0; direction < DIRECTION_UP && !has_exit; ++direction)
        {
            const s32 next_x = actor_x + DIRECTION_NORMAL[direction][AXIS_X];
            const s32 next_y = actor_y + DIRECTION_NORMAL[direction][AXIS_Y];

            has_exit = (
                (next_x != x || next_y != y) && world_is_standable(world, next_x, next_y, floor)
            );
        }

        if (!has_exit)
        {
            return true;
        }
    }

    return false;
}

TaskStatus
construction_update_build(World *world,
                          Population *population,
                          Agent *agent)
{
    Task *task = &agent->task[0];
    Slice *slice = &population->structures.slice[task->x];
    const s32 slice_index = task->x;
    const NationType nation = agent->nation_type;

    if (task->phase == 0)
    {
        s32 stand_x;
        s32 stand_y;

        if (!construction_find_stand(world, population, agent, slice_index, &stand_x, &stand_y))
        {
            return TASK_STATUS_DONE;
        }

        task->phase = 1;

        task_push_front(
            agent,
            TASK_TYPE_WALK,
            stand_x,
            stand_y,
            slice->stand_floor,
            0
        );

        return TASK_STATUS_RUNNING;
    }

    const s32 x = slice->x;
    const s32 y = slice->y;
    const s32 z = slice->z_min + task->counter;

    if (slice->kind == SLICE_KIND_LADDER)
    {
        ladder_list_add_span(&world->ladder, x, y, z, z + 1, slice->ladder_direction);
    }
    else if (slice->kind == SLICE_KIND_OPENING)
    {
        world_edit_block(world, x, y, z, (BlockType)BLOCK_TYPE_NONE);
    }
    else
    {
        if (
            held_block_cell_is_occupied(&population->agents, &population->actor_grid, x, y, z) ||
            construction_block_would_box_in(world, population, x, y, z)
        )
        {
            if (task->counter == 0 && ++task->y > CONSTRUCTION_WAIT_MAX)
            {
                return TASK_STATUS_DONE;
            }

            task_push_front(
                agent,
                TASK_TYPE_PAUSE,
                0,
                0,
                ROOF_FLOOR_NUMBER,
                CONSTRUCTION_WAIT_STEPS
            );

            return TASK_STATUS_RUNNING;
        }

        const int is_insignia = slice->insignia_z == z;
        const int is_post = slice->is_post;
        const BlockType block_type =
            is_post ? population->nation_corner_post_block[nation] :
            is_insignia ? population->nation_insignia_block[nation] :
            task->counter == 0 ? slice->base_block :
            slice->block_type;

        world_edit_block(world, x, y, z, block_type);

        if (is_insignia || is_post)
        {
            slice->insignia_block = block_type;
        }
    }

    if (slice->kind != SLICE_KIND_OPENING)
    {
        construction_use_block(agent);
    }

    if (++task->counter >= slice->height)
    {
        construction_finish_slice(world, population, slice_index);

        return TASK_STATUS_DONE;
    }

    task_push_front(
        agent,
        TASK_TYPE_PAUSE,
        0,
        0,
        ROOF_FLOOR_NUMBER,
        CONSTRUCTION_SET_STEPS
    );

    return TASK_STATUS_RUNNING;
}
