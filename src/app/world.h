// ============================================================================
// File:    src/app/world.h
// Layer:   app
// Purpose: The world database (cells, areas, links, ladders and breaches, and the
//          indexes of them), the coordinate conversions between its key spaces, the queries
//          other systems run against it and the generation passes that fill it.
// ============================================================================

#ifndef APP_WORLD_H
#define APP_WORLD_H

#include "app/area.h"
#include "app/block.h"
#include "app/blueprint.h"
#include "app/clock.h"
#include "app/constants.h"
#include "app/direction.h"
#include "app/item.h"
#include "app/ladder.h"

#include "core/geometry.h"
#include "core/memory.h"
#include "core/random.h"
#include "core/types.h"

// Breaches in the walls of all the tower's floors.
#define BREACH_CAPACITY (TOWER_FLOOR_COUNT * BREACHES_PER_FLOOR)

// A gap broken through the outer wall of one of the tower's floors, where hoverbikes put raiders
// in. It is BREACH_WIDTH cells wide and open from the floor up to the beam under the floor above.
typedef struct Breach
{
    // Floor the breach is on.
    s32 floor_number;

    // [FK -> Direction] Way out through the breach: the side of the tower it is in.
    u8 direction;

    // Cell just inside the breach along X, where a raider steps in.
    s32 x;

    // Cell just inside the breach along Y.
    s32 y;
} Breach;

// What occupies one cell of the world. The faces a cell shows are not stored: they follow from its
// block type through the BLOCK_FACE_TYPE reference table. The cell at (x, y, z) is World.cell[x + y
// * WORLD_STRIDE_Y + z * WORLD_STRIDE_Z]; World.cell always has WORLD_VOLUME_IN_CELLS cells.
typedef struct Cell
{
    // [FK -> BLOCK_TYPE_NAME] Block occupying the cell; BLOCK_TYPE_NONE when empty.
    BlockType block_type;

    // [derived] Direction bits whose neighbouring cell is empty or outside the world.
    u8 direction_mask;
} Cell;

// The world database: every table and index that describes the static environment, plus the random
// stream that world generation draws from.
typedef struct World
{
    // The one block every table of the world takes its storage from.
    MemoryArena memory;

    // Random stream of world generation, seeded with WORLD_SEED.
    Random random;

    // The voxel grid, WORLD_VOLUME_IN_CELLS cells.
    Cell *cell;

    // Rectangular areas of each floor.
    AreaList area;

    // Doorway positions between adjacent areas.
    LinkList link;

    // Areas grouped by floor; valid once world_init returns.
    AreaFloorIndex area_floor_index;

    // Links grouped by area; valid once world_init returns.
    AreaLinkIndex area_link_index;

    // Scratch batch used while editing the area list; empty between passes.
    AreaChangeSet area_change_set;

    // Items lying in the world. Nothing puts any there at present.
    WorldItemList item;

    // The ladders of the vertical links.
    LadderList ladder;

    // The breaches in the outer walls of the tower's floors, BREACHES_PER_FLOOR to a floor, by
    // floor from the bottom. Filled by world_init and read-only after.
    Breach breach[BREACH_CAPACITY];

    // Number of breaches.
    s32 breach_count;

    // The time of day.
    Clock clock;

    // Non-zero for each sector whose blocks changed since the renderer last meshed it.
    u8 sector_dirty[WORLD_AREA_IN_SECTORS];
} World;

void world_init_tables(World *world);

void world_init(World *world);

void world_quit(World *world);

int world_cell_coordinate_is_valid(s32 x,
                                   s32 y,
                                   s32 z);

int world_sector_coordinate_is_valid(s32 x,
                                     s32 y);

s32 world_sector_coordinate_to_index(IVec2 sector_coordinate);

IVec2 world_sector_index_to_coordinate(s32 sector_index);

s32 world_cell_coordinate_to_index(s32 x,
                                   s32 y,
                                   s32 z);

IVec3 world_cell_index_to_coordinate(s32 cell_index);

IVec2 world_cell_coordinate_to_sector_coordinate(s32 x,
                                                 s32 y);

s32 world_cell_coordinate_to_sector_index(s32 x,
                                          s32 y);

IVec3 world_cell_coordinate_to_local_coordinate(s32 x,
                                                s32 y,
                                                s32 z);

s32 world_cell_coordinate_to_local_index(s32 x,
                                         s32 y,
                                         s32 z);

Vec3 world_cell_coordinate_to_position(s32 x,
                                       s32 y,
                                       s32 z);

IVec3 world_position_to_cell_coordinate(f32 x,
                                        f32 y,
                                        f32 z);

s32 world_get_floor(s32 z);

s32 world_get_height(s32 floor_number);

s32 world_get_content_level(s32 z);

s32 world_face_type_index_from_string(const char *face_type_string);

BlockType world_get_block_type(const World *world,
                               s32 x,
                               s32 y,
                               s32 z);

int world_is_solid(const World *world,
                   s32 x,
                   s32 y,
                   s32 z);

f32 world_cast_ray(const World *world,
                   Vec3 origin,
                   Vec3 direction,
                   f32 max_distance);

int world_is_clear(const World *world,
                   s32 x,
                   s32 y,
                   s32 z,
                   u8 direction_mask);

int world_is_on_tower(s32 x,
                      s32 y,
                      s32 floor_number);

int world_is_ladder(const World *world,
                    s32 x,
                    s32 y,
                    s32 z);

int world_is_on_crossing(const World *world,
                         s32 x,
                         s32 y,
                         s32 floor_number);

int world_is_standable(const World *world,
                       s32 x,
                       s32 y,
                       s32 floor_number);

int world_crossing_is_walkable(const World *world,
                               s32 x,
                               s32 y,
                               s32 axis,
                               s32 floor_number);

Area *world_find_area(const World *world,
                      s32 x,
                      s32 y,
                      s32 floor_number);

void world_add_vertical_link(World *world,
                             s32 x,
                             s32 y,
                             s32 lower_floor,
                             u8 direction);

void world_add_floor_above(World *world,
                           IBounds2 bounds,
                           s32 x,
                           s32 y,
                           s32 lower_floor,
                           u8 direction);

Area *world_carve_area(World *world,
                       IBounds2 bounds,
                       s32 floor_number,
                       AreaType area_type);

void world_add_door_link(World *world,
                         const Area *area_1,
                         const Area *area_2,
                         s32 x,
                         s32 y,
                         s32 axis);

void world_join_neighbors(World *world,
                          Area *area);

int world_join_areas(World *world,
                     const Area *area_1,
                     const Area *area_2);

IVec2 world_get_elevator_rim(s32 access);

s32 world_find_nearest_elevator_access(f32 x,
                                       f32 y);

int world_link_is_walkable(const World *world,
                           const Link *link);

void world_set_block(World *world,
                     s32 x,
                     s32 y,
                     s32 z,
                     BlockType block_type);

void world_edit_block(World *world,
                      s32 x,
                      s32 y,
                      s32 z,
                      BlockType block_type);

void world_set_shape(World *world,
                     StructureShape shape,
                     IVec3 origin,
                     IVec3 size,
                     BlockType block_type);

Border world_calculate_border(const Area *area_left,
                              const Area *area_right);

void world_add_link(World *world,
                    const Link *link);

void world_place_area(World *world,
                      const Area *area);

void world_place_content(World *world,
                         s32 floor_number);

void world_calculate_direction_masks(World *world);

#endif
